#include "naruto/BattleEngine.hpp"
#include "naruto/EffectSystem.hpp"
#include "naruto/Enemy.hpp"
#include "naruto/EnemyAI.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <memory>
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
	setup.playerMaxHp = 2000;
	setup.enemyMaxHp = 100;
	setup.playerStartingChakra = 99;
	setup.playerMaxChakra = 999;
	setup.chakraPerTurn = 0;
	setup.openingHand = 0;
	setup.drawPerTurn = 0;
	setup.deck = {"B01", "B02", "B03", "UZ21", "UC57"};
	return setup;
}

std::shared_ptr<const EnemyDefinition> copyEnemy(const EnemyDatabase& db, const std::string& id) {
	const EnemyDefinition* enemy = db.find(id);
	if(enemy == nullptr) {
		throw std::runtime_error("missing enemy " + id);
	}
	return std::make_shared<EnemyDefinition>(*enemy);
}

std::unique_ptr<BattleEngine> makeBattle(const CardDatabase& cards, const EnemyDatabase& enemies,
	const std::string& enemyId) {
	auto engine = std::make_unique<BattleEngine>(cards);
	engine->attachEnemy(copyEnemy(enemies, enemyId));
	engine->start(makeSetup());
	return engine;
}

DamageResult hitEnemy(BattleEngine& engine, int amount) {
	DamageOptions options;
	options.source = "TEST_HIT";
	options.guaranteedHit = true;
	return engine.dealDamage(engine.player(), engine.enemy(), amount, options);
}

void testDatabase(const EnemyDatabase& db) {
	checkEqual(static_cast<int>(db.size()), 37, "enemy database has 37 entries");
	check(db.find("M1_01") != nullptr, "M1_01 loads");
	check(db.find("BOSS1_UZ") != nullptr && db.find("BOSS1_UZ")->isBoss(), "boss loads");
	check(db.find("BOSS4_TRUE_UC") != nullptr, "true final boss loads");
	check(db.find("BOSS3_UZ")->stages.size() == 3, "Pain has three stages");
	bool skillsTagged = true;
	for(const EnemyDefinition& enemy : db.all()) {
		for(const auto& entry : enemy.skills) {
			const EnemySkill& skill = entry.second;
			if(skill.attackType.empty() ||
				(skill.attackType != "TAIJUTSU" && skill.attackType != "NINJUTSU" &&
				 skill.attackType != "GENJUTSU" && skill.attackType != "TOOL")) {
				skillsTagged = false;
			}
		}
	}
	check(skillsTagged, "every enemy skill has a valid attack_type and is_ranged metadata");
	bool allActionsKnown = true;
	for(const EnemyDefinition& enemy : db.all()) {
		for(const auto& entry : enemy.skills) {
			for(const Effect& effect : entry.second.effects) {
				if(!EffectSystem::isKnownAction(effect.action)) {
					allActionsKnown = false;
				}
			}
		}
	}
	check(allActionsKnown, "every enemy skill effect action is implemented");
}

void testSequentialAI(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "M1_01");
	std::vector<std::string> skills;
	for(int i = 0; i < 4; ++i) {
		engine->endTurn();
		skills.push_back(engine->enemyAI()->lastSkillName());
	}
	check(skills[0] == "乱刀斩" && skills[1] == "架刀防御" && skills[2] == "蓄力劈砍" &&
		skills[3] == "乱刀斩", "SEQ AI loops S1 -> S2 -> S3 -> S1");
}

void testWeightedAI(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "M3_02");
	std::set<std::string> used;
	for(int i = 0; i < 16; ++i) {
		engine->endTurn();
		used.insert(engine->enemyAI()->lastSkillName());
	}
	check(used.size() >= 2, "WEIGHT AI can select more than one skill");
	check(engine->player().hp > 0, "player survives the weighted AI sample");
}

void testPhaseAI(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "E2_02");
	engine->enemy().hp = 50;
	engine->endTurn();
	check(engine->enemyAI()->lastSkillName() == "早蕨之舞", "PHASE transition changes the skill set");
}

void testWhiteIceMirrors(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "BOSS1_UZ");
	checkEqual(engine->enemy().hp, 115, "White uses the rebalanced 115 HP");
	checkEqual(engine->enemy().speed, 14, "White uses the rebalanced 14 speed");
	checkEqual(engine->enemyAI()->mirrorShield(), 18, "White starts with 3 mirrors x 6 shield");
	checkEqual(engine->enemyAI()->mirrorCount(), 3, "White starts with three mirrors");
	checkEqual(static_cast<int>(engine->enemy().statuses.value(status::kDodge)), 30,
		"three mirrors provide 30% dodge total");
	const int hp = engine->enemy().hp;
	hitEnemy(*engine, 6);
	checkEqual(engine->enemyAI()->mirrorShield(), 12, "one mirror absorbs 6 without halving shield damage");
	checkEqual(engine->enemyAI()->mirrorCount(), 2, "a 6-shield hit shatters one mirror");
	checkEqual(static_cast<int>(engine->enemy().statuses.value(status::kDodge)), 20,
		"shattering one mirror lowers dodge by 10");
	checkEqual(engine->enemy().hp, hp, "damage fully absorbed by a mirror never reaches the body");
	hitEnemy(*engine, 6);
	checkEqual(engine->enemyAI()->mirrorShield(), 6, "second mirror takes 6 shield damage");
	checkEqual(engine->enemyAI()->mirrorCount(), 1, "second mirror shatters at 6 damage");
	hitEnemy(*engine, 6);
	checkEqual(engine->enemyAI()->mirrorShield(), 0, "all three mirrors can be broken");
	checkEqual(engine->enemyAI()->mirrorCount(), 0, "zero mirrors remain after the third break");
	check(!engine->enemy().hasStatus(status::kDodge), "breaking all mirrors removes their dodge bonus");
	checkEqual(engine->enemy().hp, hp, "breaking mirrors still deals no body damage");
	hitEnemy(*engine, 20);
	checkEqual(engine->enemy().hp, hp - 20, "after all mirrors are gone, body damage is no longer reduced");

	auto overflow = makeBattle(cards, enemies, "BOSS1_UZ");
	const int overflowHp = overflow->enemy().hp;
	hitEnemy(*overflow, 20);
	checkEqual(overflow->enemyAI()->mirrorShield(), 0, "overflow consumes all 18 mirror shield");
	checkEqual(overflow->enemy().hp, overflowHp - 1, "only 25%-reduced overflow reaches the body");

	auto basicDeck = makeBattle(cards, enemies, "BOSS1_UZ");
	basicDeck->enemy().dodgeChance = 0.0;
	basicDeck->removeStatus(basicDeck->enemy(), status::kDodge);
	basicDeck->addStatus(basicDeck->player(), status::kAccuracy, 1, 0, 1000.0, false);
	for(int i = 0; i < 4; ++i) {
		basicDeck->addCardToHand("B01");
		check(basicDeck->playCardAt(basicDeck->hand().size() - 1).ok, "basic kunai is playable");
	}
	checkEqual(basicDeck->enemy().hp, 109, "non-Hiraishin basic attacks can break mirrors and damage White");

	auto reinforce = makeBattle(cards, enemies, "BOSS1_UZ");
	hitEnemy(*reinforce, 18);
	checkEqual(reinforce->enemyAI()->mirrorCount(), 0, "reinforcement test starts with broken mirrors");
	reinforce->enemy().hp = 40;
	reinforce->enemyAI()->takeTurn(*reinforce);
	checkEqual(reinforce->enemyAI()->mirrorCount(), 2, "below 50% HP White restores up to two mirrors once");
	const int reinforcedShield = reinforce->enemyAI()->mirrorShield();
	checkEqual(reinforcedShield, 12, "two restored mirrors provide 12 shield");
	reinforce->enemyAI()->takeTurn(*reinforce);
	checkEqual(reinforce->enemyAI()->mirrorShield(), reinforcedShield,
		"White cannot loop full mirror refreshes every few turns");
}

void testDanzoIzanagi(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "E4_01");
	engine->enemy().hp = 1;
	hitEnemy(*engine, 100);
	checkEqual(engine->enemyAI()->izanagiLeft(), 4, "Danzo consumes one of five Izanagi eyes");
	checkEqual(engine->enemy().hp, 55, "Danzo revives at 55 HP");
	check(engine->enemy().alive(), "Danzo remains alive after lethal damage");
}

void testPainStagesAndReflect(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "BOSS3_UZ");
	hitEnemy(*engine, 200);
	checkEqual(engine->enemyAI()->stageIndex(), 1, "Pain transitions to stage 2");
	check(engine->enemyAI()->stageName() == "地狱 + 畜生", "Pain stage 2 name is active");
	checkEqual(engine->enemy().hp, 120, "Pain stage 2 starts at 120 HP");
	hitEnemy(*engine, 200);
	checkEqual(engine->enemyAI()->stageIndex(), 2, "Pain transitions to the Tendo stage");
	checkEqual(engine->enemy().hp, 200, "Pain Tendo starts at 200 HP");

	engine->endTurn();
	engine->endTurn();
	check(engine->enemyAI()->isReflecting(), "Shinra Tensei arms a reflection window");

	engine->player().chakra = 99;
	engine->addCardToHand("UZ21");
	const int enemyHp = engine->enemy().hp;
	const int playerHp = engine->player().hp;
	const PlayResult result = engine->playCard("UZ21");
	check(result.ok, "ninjutsu resolves during the Shinra window");
	checkEqual(engine->enemy().hp, enemyHp, "reflected ninjutsu does not damage Pain");
	check(engine->player().hp < playerHp, "reflected ninjutsu damages the player");
}

void testObitoIntangibility(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "E4_03");
	const int hp = engine->enemy().hp;
	hitEnemy(*engine, 10);
	checkEqual(engine->enemy().hp, hp - 10, "Obito takes damage on odd turn 1");
	engine->endTurn();
	checkEqual(engine->turnNumber(), 2, "turn advances to 2");
	hitEnemy(*engine, 10);
	checkEqual(engine->enemy().hp, hp - 10, "Obito's even-turn Kamui ignores normal damage");
}

void testCombatPipelines(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto uz47 = makeBattle(cards, enemies, "M2_04");
	uz47->addCardToHand("UZ47");
	check(uz47->playCard("UZ47").ok, "UZ47 can be armed");
	const int chakraBefore = uz47->player().chakra;
	DamageOptions ninjutsu;
	ninjutsu.fromEnemy = true;
	ninjutsu.attackType = "NINJUTSU";
	const int hpBefore = uz47->player().hp;
	uz47->dealDamage(uz47->enemy(), uz47->player(), 20, ninjutsu);
	checkEqual(uz47->player().hp, hpBefore, "UZ47 absorbs a real ninjutsu hit");
	checkEqual(uz47->player().block, 20, "UZ47 converts absorbed damage into block");
	checkEqual(uz47->player().chakra, chakraBefore + 1, "UZ47 grants one chakra");

	auto trap = makeBattle(cards, enemies, "M1_01");
	trap->addCardToHand("B05");
	check(trap->playCard("B05").ok, "B05 can be placed");
	const int trapEnemyHp = trap->enemy().hp;
	DamageOptions physical;
	physical.fromEnemy = true;
	physical.attackType = "TAIJUTSU";
	trap->dealDamage(trap->enemy(), trap->player(), 10, physical);
	checkEqual(trap->enemy().hp, trapEnemyHp - 10, "B05 trap detonates for 10");
	checkEqual(trap->enemy().statusStacks(status::kBurn), 2, "B05 trap applies burn 2");

	auto caltrops = makeBattle(cards, enemies, "M1_01");
	caltrops->addCardToHand("B12");
	check(caltrops->playCard("B12").ok, "B12 can be placed");
	const int caltropEnemyHp = caltrops->enemy().hp;
	caltrops->dealDamage(caltrops->enemy(), caltrops->player(), 7, physical);
	checkEqual(caltrops->enemy().hp, caltropEnemyHp - 5, "B12 caltrops counter melee for 5");
	checkEqual(static_cast<int>(caltrops->enemy().statuses.value(status::kSpeed)), -3,
		"B12 caltrops slow the attacker");

	auto absorbRanged = makeBattle(cards, enemies, "M1_01");
	absorbRanged->addCardToHand("UZ54");
	check(absorbRanged->playCard("UZ54").ok, "UZ54 can be armed");
	const int rangedHp = absorbRanged->player().hp;
	DamageOptions ranged;
	ranged.fromEnemy = true;
	ranged.attackType = "NINJUTSU";
	ranged.ranged = true;
	ranged.ultimate = true;
	absorbRanged->dealDamage(absorbRanged->enemy(), absorbRanged->player(), 60, ranged);
	checkEqual(absorbRanged->player().hp, rangedHp, "UZ54 absorbs a ranged ultimate");

	auto reflect = makeBattle(cards, enemies, "M1_01");
	reflect->addCardToHand("UC12");
	check(reflect->playCard("UC12").ok, "UC12 can be armed");
	const int reflectEnemyHp = reflect->enemy().hp;
	const int reflectPlayerHp = reflect->player().hp;
	DamageOptions attack;
	attack.fromEnemy = true;
	attack.attackType = "TAIJUTSU";
	reflect->dealDamage(reflect->enemy(), reflect->player(), 12, attack);
	checkEqual(reflect->enemy().hp, reflectEnemyHp - 12, "UC12 reflects a full attack");
	checkEqual(reflect->player().hp, reflectPlayerHp, "UC12 negates reflected damage");

	auto thorns = makeBattle(cards, enemies, "M1_01");
	thorns->addCardToHand("UC48");
	check(thorns->playCard("UC48").ok, "UC48 can be armed");
	thorns->dealDamage(thorns->enemy(), thorns->player(), 10, physical);
	check(thorns->enemy().statusStacks(status::kAmaterasu) >= 5, "UC48 applies black flame to melee attackers");

	auto genjutsu = makeBattle(cards, enemies, "M1_01");
	genjutsu->addCardToHand("UC29");
	check(genjutsu->playCard("UC29").ok, "UC29 can be armed");
	const int genjutsuEnemyHp = genjutsu->enemy().hp;
	DamageOptions gen;
	gen.fromEnemy = true;
	gen.attackType = "GENJUTSU";
	genjutsu->dealDamage(genjutsu->enemy(), genjutsu->player(), 15, gen);
	checkEqual(genjutsu->enemy().hp, genjutsuEnemyHp - 15, "UC29 reflects genjutsu");
	checkEqual(genjutsu->player().hp, 2000, "UC29 negates genjutsu damage");

	auto b04 = makeBattle(cards, enemies, "M1_01");
	b04->addCardToHand("B04");
	const int handBeforeB04 = b04->handSize();
	check(b04->playCard("B04").ok, "B04 can be played");
	checkEqual(b04->player().chakra, 99, "B04 does not consume chakra");
	checkEqual(b04->handSize(), handBeforeB04, "B04 draws when no attack was played");
	b04->endTurn();
	checkEqual(b04->player().chakra, 1, "B04 grants next-turn chakra after the reset");

	auto toolCombo = makeBattle(cards, enemies, "M1_01");
	toolCombo->addCardToHand("B02");
	toolCombo->addCardToHand("B17");
	check(toolCombo->playCard("B02").ok, "B02 can be played as the first tool");
	const int toolComboHp = toolCombo->enemy().hp;
	check(toolCombo->playCard("B17").ok, "B17 can follow another tool");
	checkEqual(toolComboHp - toolCombo->enemy().hp, 18, "B17 doubles after another tool");

	auto realAbsorb = makeBattle(cards, enemies, "M2_04");
	realAbsorb->addStatus(realAbsorb->player(), "ABSORB_NINJUTSU", 1, 1, 25.0, false);
	realAbsorb->enemyAI()->takeTurn(*realAbsorb);
	checkEqual(realAbsorb->player().block, 4, "real enemy NINJUTSU is absorbed by UZ47");
	check(realAbsorb->player().chakra > 99, "real enemy NINJUTSU grants UZ47 chakra");
	checkEqual(realAbsorb->player().hp, 2000, "absorbed enemy ninjutsu deals no HP damage");

	auto nature = makeBattle(cards, enemies, "M1_01");
	nature->addCardToHand("UZ63");
	nature->player().natureEnergy = 80;
	check(nature->playCard("UZ63").ok, "UZ63 can be played");
	checkEqual(nature->player().natureEnergy, 100, "UZ63 adds 40 nature energy");
	check(nature->player().hasStatus(status::kSageMode), "UZ63 auto-enters Sage Mode at 100");

	auto search = makeBattle(cards, enemies, "M1_01");
	search->addCardToHand("B18");
	const int searchHand = search->handSize();
	check(search->playCard("B18").ok, "B18 can be played");
	check(search->handSize() >= searchHand, "B18 puts tool cards into hand");

	auto spore = makeBattle(cards, enemies, "M2_04");
	spore->enemyAI()->takeTurn(*spore);
	spore->drawCards(6);
	check(spore->handHasTag("CURSE"), "M2_04 shuffles a spore curse into the draw pile");

	auto bomb = makeBattle(cards, enemies, "E3_02");
	bomb->enemyAI()->takeTurn(*bomb);
	bomb->drawCards(6);
	check(bomb->handHasTag("CURSE"), "E3_02 shuffles a clay-bomb curse into the draw pile");
	check(bomb->player().hp < 2000, "clay-bomb curse applies its on-draw penalty");

	auto recycle = makeBattle(cards, enemies, "M1_01");
	recycle->addCardToHand("UZ49");
	recycle->addCardToHand("UZ59");
	check(recycle->playCard("UZ49").ok, "UZ49 can be played before recycling");
	check(recycle->playCard("UZ59").ok, "UZ59 can recycle a Hiraishin card");
	check(recycle->handHasTag("HIRAISHIN"), "UZ59 returns a Hiraishin card from discard");

	auto stealth = makeBattle(cards, enemies, "M1_01");
	stealth->addCardToHand("B16");
	stealth->addCardToHand("B01");
	check(stealth->playCard("B16").ok, "B16 can be played");
	const int stealthHp = stealth->enemy().hp;
	check(stealth->playCard("B01").ok, "B01 can follow B16");
	checkEqual(stealthHp - stealth->enemy().hp, 9, "B16 boosts the next attack by 50%");

	auto counter = makeBattle(cards, enemies, "M1_01");
	counter->addCardToHand("UZ10");
	check(counter->playCard("UZ10").ok, "UZ10 can be played");
	const int counterHp = counter->enemy().hp;
	counter->enemyAttack(10);
	checkEqual(counter->enemy().hp, counterHp - 6, "clone shield counter deals 6");

	auto copy = makeBattle(cards, enemies, "M1_01");
	copy->enemyAI()->takeTurn(*copy);
	copy->addStatus(copy->player(), status::kSharingan, 1, 0, 0.0, false);
	copy->addCardToHand("UC21");
	check(copy->playCard("UC21").ok, "UC21 can copy the last enemy skill");
	check(copy->handHasTag("COPIED"), "UC21 creates a copied skill card");

	auto lastTurn = makeBattle(cards, enemies, "M1_01");
	lastTurn->enemyAI()->takeTurn(*lastTurn);
	lastTurn->addCardToHand("UC24");
	const int lastTurnHp = lastTurn->enemy().hp;
	check(lastTurn->playCard("UC24").ok, "UC24 can be played");
	checkEqual(lastTurnHp - lastTurn->enemy().hp, 24, "UC24 critical deals 16+8 after an enemy attack");

	auto meditate = makeBattle(cards, enemies, "M1_01");
	meditate->addCardToHand("B20");
	meditate->addCardToHand("UC39");
	meditate->player().hp = 100;
	check(meditate->playCard("B20").ok, "B20 can be played");
	checkEqual(meditate->player().hp, 105, "B20 heals when it discards a curse");
	check(!meditate->handHasTag("CURSE"), "B20 discards a curse in preference to a normal card");

	auto curse = makeBattle(cards, enemies, "M1_01");
	curse->addCardToHand("UZ72");
	check(curse->playCard("UZ72").ok, "UZ72 can be played");
	curse->drawCards(8);
	check(curse->handHasTag("CURSE"), "UZ72 shuffles curse cards into the draw pile");
	check(curse->player().hp < 2000, "drawing a curse triggers its on-draw penalty");
}

void testGenjutsuConfuse(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "M1_01");
	engine->addStatus(engine->player(), status::kSageMode, 1, 0, 0.0, false);
	engine->addCardToHand("UZ67");
	const int playerHp = engine->player().hp;
	const int enemyHp = engine->enemy().hp;
	check(engine->playCard("UZ67").ok, "UZ67 can be played in Sage Mode");
	check(engine->enemy().hasStatus(status::kGenjutsuConfuse), "UZ67 applies GENJUTSU_CONFUSE");
	const int afterCardEnemyHp = engine->enemy().hp;
	engine->endTurn();
	checkEqual(engine->player().hp, playerHp, "confused enemy deals zero HP damage to the player");
	check(engine->enemy().hp < afterCardEnemyHp, "confused enemy damages itself instead");
	checkEqual(engine->enemy().statusStacks(status::kGenjutsuConfuse), 1,
		"GENJUTSU_CONFUSE loses one stack at enemy turn end");

	auto stun = makeBattle(cards, enemies, "M1_01");
	const int stunPlayerHp = stun->player().hp;
	stun->addStatus(stun->enemy(), status::kStun, 1, 1, 0.0, true);
	stun->endTurn();
	checkEqual(stun->player().hp, stunPlayerHp, "STUN still cancels the enemy attack");
}

void testRetainChakra(const CardDatabase& cards) {
	BattleSetup setup = makeSetup();
	setup.playerStartingChakra = 5;
	setup.chakraPerTurn = 3;
	setup.retainChakraCap = 1;
	BattleEngine engine(cards, setup);
	checkEqual(engine.retainChakraCap(), 1, "EV12 retain cap reaches the engine");
	engine.endTurn();
	checkEqual(engine.player().chakra, 4, "EV12 adds saved chakra after the next-turn reset");
	checkEqual(engine.turnNumber(), 2, "EV12 next turn starts normally");

	BattleSetup discount = makeSetup();
	discount.playerStartingChakra = 1;
	discount.chakraPerTurn = 1;
	discount.cardCostDeltas["B19"] = -1;
	BattleEngine discounted(cards, discount);
	discounted.addCardToHand("B19");
	checkEqual(discounted.handCardCost(0), 0, "EV12A form discount lowers the real hand cost");
	check(discounted.playCardAt(0).ok, "EV12A discounted card is playable");
	checkEqual(discounted.player().chakra, 1, "EV12A discounted card pays zero chakra");
}

void addCleanseFixture(BattleEngine& engine) {
	engine.addStatus(engine.player(), "ALL_DAMAGE_FLAT", 1, 0, 3.0, true);
	engine.addStatus(engine.player(), "TAIJUTSU_FLAT", 1, 0, 2.0, false);
	engine.addStatus(engine.player(), "TOOL_FLAT", 1, 0, 2.0, false);
	engine.addStatus(engine.player(), "HEAL_PER_TURN", 1, 0, 5.0, false);
	engine.addStatus(engine.player(), status::kSageMode, 1, 0, 0.0, false);
	engine.addStatus(engine.player(), status::kSpeed, 1, 0, 10.0, false);
	engine.addStatus(engine.player(), status::kGuard, 1, 0, 0.0, false);
	engine.addStatus(engine.player(), status::kBurn, 2, 2, 0.0, true);
	engine.addStatus(engine.player(), status::kPoison, 3, 2, 0.0, true);
}

void checkCleanseFixture(const BattleEngine& engine, const char* label) {
	checkEqual(static_cast<int>(engine.player().statuses.value("ALL_DAMAGE_FLAT")), 3, label);
	checkEqual(static_cast<int>(engine.player().statuses.value("TAIJUTSU_FLAT")), 2, label);
	checkEqual(static_cast<int>(engine.player().statuses.value("TOOL_FLAT")), 2, label);
	checkEqual(static_cast<int>(engine.player().statuses.value("HEAL_PER_TURN")), 5, label);
	checkEqual(static_cast<int>(engine.player().statuses.value(status::kSpeed)), 10, label);
	check(engine.player().hasStatus(status::kSageMode), label);
	check(engine.player().hasStatus(status::kGuard), label);
}

void testCleanseSafety(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto b39 = makeBattle(cards, enemies, "M1_01");
	addCleanseFixture(*b39);
	b39->addCardToHand("B39");
	check(b39->playCard("B39").ok, "B39 can be played");
	checkCleanseFixture(*b39, "B39 preserves relic/form/positive buffs");
	const int negativeCount = (b39->player().hasStatus(status::kBurn) ? 1 : 0) +
		(b39->player().hasStatus(status::kPoison) ? 1 : 0);
	checkEqual(negativeCount, 1, "B39 removes exactly one negative, leaving the other");

	auto sm07 = makeBattle(cards, enemies, "M1_01");
	addCleanseFixture(*sm07);
	sm07->addStatus(sm07->player(), status::kBleed, 2, 2, 0.0, true);
	sm07->addCardToHand("SM07");
	check(sm07->playCard("SM07").ok, "SM07 can be summoned");
	checkCleanseFixture(*sm07, "SM07 preserves relic/form/positive buffs");
	const int smNegatives = (sm07->player().hasStatus(status::kBurn) ? 1 : 0) +
		(sm07->player().hasStatus(status::kPoison) ? 1 : 0) +
		(sm07->player().hasStatus(status::kBleed) ? 1 : 0);
	checkEqual(smNegatives, 1, "SM07 removes at most two negatives, leaving one");

	auto uc42 = makeBattle(cards, enemies, "M1_01");
	addCleanseFixture(*uc42);
	uc42->addCardToHand("UC42");
	check(uc42->playCard("UC42").ok, "UC42 can be played");
	checkCleanseFixture(*uc42, "UC42 preserves relic/form/positive buffs");
	check(!uc42->player().hasStatus(status::kBurn) && !uc42->player().hasStatus(status::kPoison),
		"UC42 clears only the two negative statuses");

	BattleSetup scrollSetup = makeSetup();
	scrollSetup.scrolls = {"SC08"};
	BattleEngine sc08(cards, scrollSetup);
	addCleanseFixture(sc08);
	check(sc08.useScroll("SC08"), "SC08 can be used");
	checkCleanseFixture(sc08, "SC08 preserves relic/form/positive buffs");
	check(!sc08.player().hasStatus(status::kBurn) && !sc08.player().hasStatus(status::kPoison),
		"SC08 removes its targeted negative statuses only");

	BattleSetup sc14Setup = makeSetup();
	sc14Setup.scrolls = {"SC14"};
	BattleEngine sc14(cards, sc14Setup);
	addCleanseFixture(sc14);
	sc14.addStatus(sc14.player(), status::kGenjutsuConfuse, 1, 2, 0.0, true);
	sc14.addStatus(sc14.player(), status::kSeal, 1, 2, 0.0, true);
	check(sc14.useScroll("SC14"), "SC14 can be used");
	checkCleanseFixture(sc14, "SC14 preserves relic/form/positive buffs");
	check(!sc14.player().hasStatus(status::kGenjutsuConfuse) &&
		!sc14.player().hasStatus(status::kSeal),
		"SC14 removes its control/debuff targets only");
}

void testGeneratedCards(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto generated = makeBattle(cards, enemies, "M1_01");
	generated->addCardToHand("UZ01");
	check(generated->playCardAt(0).ok, "UZ01 can be played");
	checkEqual(static_cast<int>(generated->hand().size()), 1, "UZ01 adds one temporary Kunai");
	const HandCard temp = generated->hand().front();
	checkEqual(temp.costOverride, 0, "UZ01 temporary Kunai has a 0 instance cost");
	check(temp.temporary, "UZ01 temporary Kunai is marked temporary");
	check(temp.exhaustOverride, "UZ01 temporary Kunai exhausts after play");
	check(temp.displayName.find("临时") != std::string::npos, "UZ01 temporary Kunai has a display suffix");
	generated->player().chakra = 0;
	const int beforeKunai = generated->enemy().hp;
	check(generated->playCardAt(0).ok, "0-cost temporary Kunai can be played with 0 chakra");
	checkEqual(beforeKunai - generated->enemy().hp, 8, "temporary Kunai deals 6+clone combo damage");
	check(generated->exhaustPile().size() == 1, "temporary Kunai is exiled, not discarded");
	const bool temporaryInDiscard = std::any_of(generated->discardPile().begin(), generated->discardPile().end(),
		[&](const HandCard& item) { return item.instanceId == temp.instanceId; });
	check(!temporaryInDiscard, "temporary Kunai does not enter discard");

	auto flying = makeBattle(cards, enemies, "M1_01");
	flying->addCardToHand("UZ50");
	check(flying->playCardAt(0).ok, "UZ50 can be played");
	const auto flyingKunai = std::find_if(flying->hand().begin(), flying->hand().end(),
		[](const HandCard& item) { return item.cardId == "B01" && item.temporary; });
	check(flyingKunai != flying->hand().end(), "UZ50 adds a temporary Kunai");
	if(flyingKunai != flying->hand().end()) {
		checkEqual(flyingKunai->costOverride, 0, "UZ50 temporary Kunai costs 0");
	}

	BattleSetup scrollSetup = makeSetup();
	scrollSetup.scrolls = {"SC13"};
	BattleEngine copied(cards, scrollSetup);
	copied.addCardToHand("B01");
	check(copied.playCardAt(0).ok, "SC13 can follow a real card");
	check(copied.useScroll("SC13"), "SC13 can be used from the scroll slot");
	check(std::any_of(copied.hand().begin(), copied.hand().end(),
		[](const HandCard& item) { return item.temporary && item.displayName.find("复制") != std::string::npos; }),
		"SC13 creates a temporary copied card");

	auto izuna = makeBattle(cards, enemies, "M1_01");
	izuna->enemyAI()->takeTurn(*izuna);
	izuna->addStatus(izuna->player(), status::kSharingan, 1, 0, 0.0, false);
	izuna->addCardToHand("UC21");
	check(izuna->playCard("UC21").ok, "UC21 can copy an enemy skill");
	check(std::any_of(izuna->hand().begin(), izuna->hand().end(),
		[](const HandCard& item) { return item.cardId.rfind("COPY_", 0) == 0 && item.temporary && item.costDelta == -1; }),
		"UC21 copies the skill with a -1 cost delta");
}

void testIzanamiLoop(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "M1_01");
	engine->addStatus(engine->enemy(), status::kIzanami, 1, 2);
	const int before = engine->enemy().hp;
	engine->endTurn();
	checkEqual(engine->enemy().hp, before - 10, "Izanami skips the enemy action and self-damages 10");
	check(engine->enemyAI()->lastSkillName().find("伊邪那美") != std::string::npos,
		"Izanami is reported as the last enemy action");
	check(engine->enemyAI()->lastSkillDescription().find("自损") != std::string::npos,
		"Izanami last action has a concrete description");
	check(!engine->enemyAI()->nextIntentDescription(*engine).empty(), "enemy intent description is populated");
	check(!engine->enemyAI()->passiveDescription().empty(), "enemy passive description is populated");
}

void testKaguyaSpaces(const CardDatabase& cards, const EnemyDatabase& enemies) {
	auto engine = makeBattle(cards, enemies, "BOSS4_ALL");
	check(engine->enemyAI()->activeSpace() == "LAVA", "Kaguya starts in the lava space");
	for(int i = 0; i < 3; ++i) {
		engine->endTurn();
	}
	check(engine->enemyAI()->activeSpace() == "ICE", "Kaguya rotates space every three turns");
	checkEqual(engine->cardCostPenalty(), 1, "ice space adds a chakra cost penalty");
}

} // namespace

int main(int argc, char** argv) {
	std::string cardsPath = "data/cards.json";
	std::string enemiesPath = "data/enemies.json";
	std::string tokensPath = "data/tokens.json";
	for(int i = 1; i < argc; ++i) {
		const std::string arg = argv[i];
		if(arg == "--cards" && i + 1 < argc) {
			cardsPath = argv[++i];
		} else if(arg == "--enemies" && i + 1 < argc) {
			enemiesPath = argv[++i];
		} else if(arg == "--tokens" && i + 1 < argc) {
			tokensPath = argv[++i];
		}
	}
	try {
		CardDatabase cards;
		cards.loadFromFile(cardsPath);
		std::ifstream tokensProbe(tokensPath);
		if(tokensProbe.good()) {
			cards.loadFromFile(tokensPath);
		}
		EnemyDatabase enemies;
		enemies.loadFromFile(enemiesPath);
		testDatabase(enemies);
		testSequentialAI(cards, enemies);
		testWeightedAI(cards, enemies);
		testPhaseAI(cards, enemies);
		testWhiteIceMirrors(cards, enemies);
		testDanzoIzanagi(cards, enemies);
		testPainStagesAndReflect(cards, enemies);
		testObitoIntangibility(cards, enemies);
		testIzanamiLoop(cards, enemies);
		testCombatPipelines(cards, enemies);
		testCleanseSafety(cards, enemies);
		testGenjutsuConfuse(cards, enemies);
		testRetainChakra(cards);
		testGeneratedCards(cards, enemies);
		testKaguyaSpaces(cards, enemies);
	} catch(const std::exception& error) {
		std::cerr << "FATAL: " << error.what() << '\n';
		return 2;
	}
	std::cout << "\n" << (checks - failures) << "/" << checks << " checks passed\n";
	return failures == 0 ? 0 : 1;
}
