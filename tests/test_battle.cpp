#include "naruto/BattleEngine.hpp"
#include "naruto/Card.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <vector>

using namespace naruto;

namespace {

int checks = 0;
int failures = 0;

void check(bool condition, const std::string& name) {
	++checks;
	if(condition) {
		std::cout << "[PASS] " << name << '\n';
	} else {
		++failures;
		std::cout << "[FAIL] " << name << '\n';
	}
}

void checkEqual(int actual, int expected, const std::string& name) {
	++checks;
	if(actual == expected) {
		std::cout << "[PASS] " << name << '\n';
	} else {
		++failures;
		std::cout << "[FAIL] " << name << " expected=" << expected << " actual=" << actual << '\n';
	}
}

BattleSetup makeSetup() {
	BattleSetup setup;
	setup.playerMaxHp = 100;
	setup.enemyMaxHp = 100;
	setup.playerStartingChakra = 99;
	setup.playerMaxChakra = 999;
	setup.chakraPerTurn = 0;
	setup.openingHand = 0;
	setup.drawPerTurn = 0;
	setup.enemyAttackDamage = 0;
	setup.deck = {"B01", "B02", "B03", "B04", "B05", "UZ01", "UZ02", "UZ52", "SM03", "SC03"};
	return setup;
}

void testDatabase(const CardDatabase& db) {
	checkEqual(static_cast<int>(db.size()), 232, "card database contains 232 cards");
	std::set<std::string> ids;
	bool allActionsKnown = true;
	int actionCount = 0;
	for(const CardDefinition& card : db.all()) {
		ids.insert(card.id);
		auto inspect = [&](const std::vector<Effect>& effects) {
			for(const Effect& effect : effects) {
				++actionCount;
				if(!EffectSystem::isKnownAction(effect.action)) {
					allActionsKnown = false;
					std::cerr << "unknown action " << effect.action << " in " << card.id << '\n';
				}
			}
		};
		inspect(card.effects);
		if(card.summon.has_value()) {
			inspect(card.summon->onSummon);
			inspect(card.summon->onTurnEnd);
		}
		if(card.upgrade.has_value()) {
			inspect(card.upgrade->effects);
		}
	}
	checkEqual(static_cast<int>(ids.size()), 232, "all card ids are unique");
	check(allActionsKnown, "every declarative effect action is registered");
	check(actionCount > 200, "card database has a substantial effect graph");
	check(db.find("B01") != nullptr && db.find("B01")->cost == 1, "B01 metadata loaded");
	check(db.find("UZ52") != nullptr && db.find("UZ52")->hasTag("HIRAISHIN"), "UZ52 Hiraishin tag loaded");
	check(db.find("UC57") != nullptr && db.find("UC57")->hasTag("REVIVE"), "UC57 Izanagi tag loaded");
	check(db.find("SM02") != nullptr && db.find("SM02")->summon.has_value(), "SM02 summon spec loaded");
	check(db.find("SC03") != nullptr && db.find("SC03")->type == CardType::Scroll, "SC03 scroll loaded");
}

void testShadowCloneVolley(CardDatabase db) {
	BattleEngine engine(std::move(db), makeSetup());
	engine.player().clones = 3;
	engine.player().taiAtk = 10;
	const int before = engine.enemy().hp;
	const EndTurnResult result = engine.endTurn();
	checkEqual(before - engine.enemy().hp, 24, "three clones each deal 3+floor(10/2)");
	checkEqual(result.cloneVolleyDamage, 24, "end-turn result reports clone volley");
	checkEqual(engine.player().clones, 3, "clone volley does not consume clones");
}

void testTaijutsuCombo(CardDatabase db) {
	BattleEngine engine(std::move(db), makeSetup());
	engine.player().clones = 3;
	engine.addCardToHand("B01");
	const int before = engine.enemy().hp;
	const PlayResult result = engine.playCard("B01");
	check(result.ok, "B01 can be played");
	checkEqual(result.costPaid, 1, "B01 costs 1");
	checkEqual(before - engine.enemy().hp, 12, "taijutsu card gains clones*2 bonus damage");
	checkEqual(engine.player().clones, 3, "taijutsu combo does not consume clones");
}

void testCloneDefense(CardDatabase db) {
	BattleEngine engine(std::move(db), makeSetup());
	engine.player().block = 4;
	engine.player().clones = 1;
	const int before = engine.player().hp;
	const DamageResult result = engine.enemyAttack(13);
	checkEqual(result.blocked, 4, "block absorbs damage before clone shield");
	checkEqual(result.absorbedByClone, 9, "one clone negates the remaining single hit");
	checkEqual(engine.player().clones, 0, "clone shield consumes one clone");
	checkEqual(engine.player().hp, before, "clone shield prevents all HP loss");

	engine.player().block = 0;
	engine.player().clones = 1;
	const DamageResult multi = engine.enemyAttack(5, 2);
	checkEqual(multi.clonesConsumed, 1, "multi-hit attack consumes one clone for its first hit");
	checkEqual(engine.player().hp, before - 5, "second hit reaches HP after clone is gone");
}

void testHiraishin(CardDatabase db) {
	BattleEngine engine(std::move(db), makeSetup());
	engine.enemy().block = 50;
	engine.addStatus(engine.enemy(), status::kHiraishinMark, 5);
	checkEqual(engine.enemy().statusStacks(status::kHiraishinMark), 3, "Hiraishin marks cap at 3");
	engine.addCardToHand("UZ52");
	const int before = engine.enemy().hp;
	const PlayResult result = engine.playCard("UZ52");
	check(result.ok, "UZ52 can be played while marked");
	checkEqual(result.damage, 26, "UZ52 deals 26 marked damage");
	checkEqual(before - engine.enemy().hp, 26, "UZ52 ignores 50 block");
	checkEqual(engine.enemy().block, 50, "block is untouched by Hiraishin damage");
	checkEqual(engine.enemy().statusStacks(status::kHiraishinMark), 2, "UZ52 consumes one mark");

	engine.addStatus(engine.enemy(), status::kHiraishinMark, 1);
	engine.addCardToHand("UZ51");
	const int cost = engine.effectiveCost(*engine.cardDatabase().find("UZ51"), engine.enemy());
	checkEqual(cost, 0, "UZ51 becomes free against a marked target");
	const PlayResult free = engine.playCard("UZ51");
	check(free.ok && free.costPaid == 0, "UZ51 is actually paid as 0 chakra");
}

void testBlindness(CardDatabase db) {
	BattleEngine engine(std::move(db), makeSetup());
	engine.addBlindness(engine.player(), 3);
	checkEqual(engine.player().blindnessStacks(), 3, "blindness stacks apply");
	checkEqual(engine.player().effectiveMaxHp(), 94, "each blindness stack reduces max HP by 2");
	checkEqual(engine.player().hp, 94, "current HP is clamped by effective max HP");
	check(std::abs(engine.player().accuracy() - 0.91) < 0.0001, "blindness reduces accuracy by 3% per stack");
	engine.enableEternalMangekyo(engine.player());
	checkEqual(engine.player().blindnessStacks(), 0, "Eternal Mangekyo clears blindness");
	engine.addBlindness(engine.player(), 20);
	checkEqual(engine.player().blindnessStacks(), 0, "Eternal Mangekyo grants permanent blindness immunity");
	checkEqual(engine.player().effectiveMaxHp(), 100, "blindness max-HP penalty is gone after Eternal Mangekyo");
}

void testIzanagi(CardDatabase db) {
	BattleEngine engine(std::move(db), makeSetup());
	engine.addCardToHand("UC57");
	engine.player().hp = 2;
	const PlayResult armed = engine.playCard("UC57");
	check(armed.ok, "Izanagi can be armed");
	check(engine.player().hasStatus(status::kIzanagi), "Izanagi status is present");
	const DamageResult lethal = engine.enemyAttack(1000);
	check(lethal.revived, "lethal damage is converted by Izanagi");
	checkEqual(engine.player().hp, 50, "Izanagi revives at 50% of max HP");
	checkEqual(engine.player().blindnessStacks(), 10, "Izanagi costs 10 permanent blindness stacks");
	checkEqual(engine.player().effectiveMaxHp(), 80, "Izanagi blindness reduces future max HP");
	check(!engine.player().hasStatus(status::kIzanagi), "Izanagi is consumed");
	check(engine.player().alive(), "player survives due to Izanagi");
}

void testB14PhantomEvasion(CardDatabase db) {
	BattleEngine engine(std::move(db), makeSetup());
	engine.addCardToHand("B14");
	const int handBefore = engine.handSize();
	const PlayResult played = engine.playCard("B14");
	check(played.ok, "B14 can be played");
	checkEqual(engine.player().clones, 0, "B14 creates no shadow-clone entity");
	check(engine.player().hasStatus(status::kPhantomEvasion), "B14 grants PHANTOM_EVASION");
	check(engine.player().hasStatus(status::kPhantomDraw), "PHANTOM_DRAW starts armed");
	engine.player().dodgeChance = 1.0;
	engine.player().chakra = 99;
	const DamageResult dodged = engine.enemyAttack(10);
	check(dodged.dodged, "phantom evasion can dodge an attack");
	checkEqual(engine.handSize(), handBefore, "B14 draws one card only after a successful dodge");
	check(engine.player().hasStatus(status::kPhantomDraw), "phantom draw persists through the turn");
}

void testLostEyeMechanics(CardDatabase db) {
	BattleSetup setup = makeSetup();
	setup.playerLostEyes = 1;
	BattleEngine oneEye(db, setup);
	check(std::abs(BuffSystem::hitChance(oneEye.player(), oneEye.enemy(), false) - 0.85) < 0.0001,
		"one missing eye reduces base accuracy by 15%");
	oneEye.addCardToHand("UC54");
	oneEye.addCardToHand("UC61");
	oneEye.addCardToHand("UC46");
	oneEye.addCardToHand("UC63");
	oneEye.addStatus(oneEye.player(), status::kMangekyo, 1, 0, 0.0, false);
	check(!oneEye.canPlay("UC54"), "one missing eye seals dual Kamui");
	check(!oneEye.canPlay("UC61"), "one missing eye seals double-eye resonance");
	check(oneEye.canPlay("UC46"), "fire ninjutsu remains playable with one eye");
	check(oneEye.canPlay("UC63"), "Susanoo remains playable with one eye");
	oneEye.addCardToHand("UC57");
	check(oneEye.playCard("UC57").ok, "Izanagi is playable with one intact eye");
	checkEqual(oneEye.player().lostEyes, 2, "Izanagi consumes the second eye");

	BattleSetup blindSetup = makeSetup();
	blindSetup.playerLostEyes = 2;
	BattleEngine blind(db, blindSetup);
	blind.addCardToHand("UC46");
	blind.addCardToHand("UC60");
	blind.addCardToHand("UC63");
	blind.addCardToHand("UC59");
	blind.addCardToHand("UC57");
	blind.addStatus(blind.player(), status::kMangekyo, 1, 0, 0.0, false);
	check(blind.canPlay("UC46"), "blindness still permits fire ninjutsu tagged cards");
	check(!blind.canPlay("UC60"), "blindness seals ordinary doujutsu");
	check(blind.canPlay("UC63"), "blindness does not seal Susanoo");
	check(!blind.canPlay("UC57"), "blindness blocks further Izanagi");
	check(blind.canPlay("UC59"), "eternal Mangekyo remains available as the cure");
	check(blind.playCard("UC59").ok, "eternal Mangekyo can be played while blind");
	checkEqual(blind.player().lostEyes, 0, "eternal Mangekyo restores both eyes");
}

void testIzanamiBypassesControlImmunity(CardDatabase db) {
	BattleEngine engine(db, makeSetup());
	engine.addCardToHand("UC58");
	engine.addStatus(engine.player(), status::kMangekyo, 1, 0, 0.0, false);
	engine.addStatus(engine.enemy(), status::kControlImmunity, 1, 0, 0.0, false);
	check(engine.playCard("UC58").ok, "Izanami can be played through control immunity");
	check(engine.enemy().hasStatus(status::kIzanami), "Izanami bypasses conventional genjutsu immunity");
	check(engine.enemy().hasStatus(status::kStun), "Izanami also applies forced stun");
	checkEqual(engine.player().lostEyes, 1, "Izanami consumes one eye");
}

void testUc79DelayedMeteor(CardDatabase db) {
	BattleEngine engine(std::move(db), makeSetup());
	engine.addCardToHand("UC79");
	check(engine.playCard("UC79").ok, "UC79 can be played");
	check(engine.enemy().hasStatus(status::kMeteor), "UC79 arms the delayed meteor");
	const int before = engine.enemy().hp;
	engine.endTurn();
	checkEqual(before - engine.enemy().hp, 45, "UC79 second meteor lands for 45");
	check(engine.enemy().hasStatus(status::kStun), "UC79 second meteor stuns the target");
}

void testSummonAndScroll(CardDatabase db) {
	BattleEngine engine(db, makeSetup());
	engine.addCardToHand("SM03");
	const PlayResult summon = engine.playCard("SM03");
	check(summon.ok, "SM03 can be summoned");
	checkEqual(engine.summonCount(), 1, "one summon occupies the independent summon slot");
	checkEqual(static_cast<int>(engine.player().statuses.value(status::kTaijutsuFlat)), 6,
		"SM03 on-summon Taijutsu buff is applied");

	const int before = engine.enemy().hp;
	engine.endTurn();
	checkEqual(before - engine.enemy().hp, 10, "summon on-turn-end attack resolves");
	checkEqual(engine.summonCount(), 1, "summon remains active while duration lasts");

	BattleSetup scrollSetup = makeSetup();
	scrollSetup.scrolls = {"SC03"};
	BattleEngine scrollEngine(std::move(db), scrollSetup);
	const int chakraBefore = scrollEngine.player().chakra;
	const int handBefore = scrollEngine.handSize();
	check(scrollEngine.useScroll("SC03"), "SC03 can be used from the scroll slot");
	checkEqual(scrollEngine.player().chakra, chakraBefore + 2, "SC03 restores 2 chakra with zero cost");
	checkEqual(scrollEngine.handSize(), handBefore + 1, "SC03 draws one card");
	checkEqual(scrollEngine.scrollCooldown("SC03"), 4, "SC03 enters a 4-turn cooldown");
	check(!scrollEngine.useScroll("SC03"), "scroll cannot be used again during cooldown");
}

void testRequirementsAndModes(CardDatabase db) {
	BattleEngine engine(std::move(db), makeSetup());
	engine.addCardToHand("UZ05");
	check(!engine.canPlay("UZ05"), "UZ05 requires at least three clones");
	engine.player().clones = 3;
	check(engine.canPlay("UZ05"), "UZ05 becomes playable with three clones");

	engine.player().clones = 0;
	engine.addCardToHand("UZ65");
	engine.player().natureEnergy = 50;
	check(engine.canPlay("UZ65"), "Sage Mode accepts 50 nature energy");
	const PlayResult sage = engine.playCard("UZ65");
	check(sage.ok && engine.player().hasStatus(status::kSageMode), "Sage Mode is entered");
	checkEqual(static_cast<int>(engine.player().statuses.value(status::kAllDamageFlat)), 8,
		"Sage Mode grants +8 all damage");
}

void testEveryCardExecutes(const CardDatabase& db) {
	int executed = 0;
	int skippedScrolls = 0;
	int failed = 0;
	for(const CardDefinition& card : db.all()) {
		if(card.type == CardType::Scroll) {
			++skippedScrolls;
			continue;
		}
		BattleSetup setup = makeSetup();
		setup.playerMaxHp = 2000;
		setup.enemyMaxHp = 10000;
		setup.playerStartingChakra = 999;
		BattleEngine engine(db, setup);
		engine.player().clones = 3;
		engine.player().natureEnergy = 100;
		engine.player().bijuuRage = 100;
		engine.addStatus(engine.player(), status::kSageMode, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), status::kKcm, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), status::kSixPaths, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), status::kMangekyo, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), status::kEternalMangekyo, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), status::kSusanoo, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), status::kFullSusanoo, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), status::kRinnegan, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), "SHARINGAN", 1, 0, 0.0, false);
		engine.addStatus(engine.player(), "CURSE", 1, 0, 0.0, false);
		engine.addStatus(engine.player(), status::kIntangible, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), status::kCloud, 1, 0, 0.0, false);
		engine.addStatus(engine.player(), "OPEN_GATE", 1, 0, 0.0, false);
		engine.addStatus(engine.enemy(), status::kHiraishinMark, 3, 0, 0.0, true);
		engine.addStatus(engine.enemy(), status::kBurn, 8, 0, 0.0, true);
		engine.addStatus(engine.enemy(), "CHARGE", 1, 0, 0.0, true);
		engine.addCardToHand(card.id);
		const PlayResult result = engine.playCard(card.id);
		if(!result.ok) {
			++failed;
			std::cerr << "card failed to execute: " << card.id << " (" << result.error << ")\n";
		} else {
			++executed;
		}
	}
	checkEqual(failed, 0, "every non-scroll card executes without an exception or rule failure");
	checkEqual(executed, 216, "all 216 non-scroll cards were executed");
	checkEqual(skippedScrolls, 16, "scroll cards are exercised through the separate scroll path");
}

void testEveryScrollExecutes(const CardDatabase& db) {
	int executed = 0;
	int failed = 0;
	for(const CardDefinition& card : db.all()) {
		if(card.type != CardType::Scroll) {
			continue;
		}
		BattleSetup setup = makeSetup();
		setup.enemyMaxHp = 10000;
		setup.scrolls = {card.id};
		BattleEngine engine(db, setup);
		engine.enemy().block = 30;
		if(engine.useScroll(card.id)) {
			++executed;
		} else {
			++failed;
			std::cerr << "scroll failed to execute: " << card.id << '\n';
		}
	}
	checkEqual(failed, 0, "every scroll executes from the secret-scroll slot");
	checkEqual(executed, 16, "all 16 scroll cards were executed");
}

} // namespace

int main(int argc, char** argv) {
	std::string cardsPath = "data/cards.json";
	for(int i = 1; i < argc; ++i) {
		const std::string arg = argv[i];
		if(arg == "--cards" && i + 1 < argc) {
			cardsPath = argv[++i];
		}
	}
	try {
		CardDatabase db;
		db.loadFromFile(cardsPath);
		testDatabase(db);
		testShadowCloneVolley(db);
		testTaijutsuCombo(db);
		testCloneDefense(db);
		testHiraishin(db);
		testBlindness(db);
		testIzanagi(db);
		testB14PhantomEvasion(db);
		testLostEyeMechanics(db);
		testIzanamiBypassesControlImmunity(db);
		testUc79DelayedMeteor(db);
		testSummonAndScroll(db);
		testRequirementsAndModes(db);
		testEveryCardExecutes(db);
		testEveryScrollExecutes(db);
	} catch(const std::exception& error) {
		std::cerr << "FATAL: " << error.what() << '\n';
		return 2;
	}
	std::cout << "\n" << (checks - failures) << "/" << checks << " checks passed\n";
	return failures == 0 ? 0 : 1;
}
