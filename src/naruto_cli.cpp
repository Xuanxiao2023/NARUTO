// One-line JSON stdin/stdout bridge for the Python campaign layer.
//
// The Python process never links C++ directly, avoiding MinGW/MSVC Python ABI
// mixing. Each request is a single JSON object on stdin; each response is a
// single JSON object on stdout. Diagnostics go to stderr only.

#include "naruto/BattleEngine.hpp"
#include "naruto/Enemy.hpp"
#include "naruto/EnemyAI.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace naruto;

namespace {

Json statusesJson(const Combatant& combatant) {
	Json result = Json::object();
	for(const auto& entry : combatant.statuses.all()) {
		Json status = Json::object();
		status.set("stacks", entry.second.stacks);
		status.set("duration", entry.second.duration);
		status.set("value", entry.second.value);
		status.set("debuff", entry.second.debuff);
		result.set(entry.first, std::move(status));
	}
	return result;
}

Json combatantJson(const Combatant& combatant) {
	Json result = Json::object();
	result.set("name", combatant.name);
	result.set("hp", combatant.hp);
	result.set("max_hp", combatant.effectiveMaxHp());
	result.set("base_max_hp", combatant.baseMaxHp);
	result.set("block", combatant.block);
	result.set("chakra", combatant.chakra);
	result.set("max_chakra", combatant.maxChakra);
	result.set("speed", combatant.speed);
	result.set("clones", combatant.clones);
	result.set("clone_cap", combatant.effectiveCloneCap());
	result.set("nature_energy", combatant.natureEnergy);
	result.set("bijuu_rage", combatant.bijuuRage);
	result.set("blindness", combatant.blindnessStacks());
	result.set("lost_eyes", combatant.lostEyes);
	result.set("dodge", combatant.dodgeChance);
	result.set("statuses", statusesJson(combatant));
	return result;
}

Json stateJson(const BattleEngine& engine) {
	Json state = Json::object();
	state.set("turn", engine.turnNumber());
	state.set("phase", toString(engine.phase()));
	state.set("victory", engine.phase() == Phase::Victory);
	state.set("lost_eyes", engine.player().lostEyes);
	state.set("defeat", engine.phase() == Phase::Defeat);
	state.set("player", combatantJson(engine.player()));
	state.set("enemy", combatantJson(engine.enemy()));
	state.set("hand_size", engine.handSize());
	state.set("draw_count", static_cast<int>(engine.drawPile().size()));
	state.set("discard_count", static_cast<int>(engine.discardPile().size()));
	state.set("exhaust_count", static_cast<int>(engine.exhaustPile().size()));
	state.set("card_cost_penalty", engine.cardCostPenalty());
	state.set("gravity_space", engine.gravitySpace());
	state.set("next_chakra", engine.flag("NEXT_CHAKRA"));
	state.set("retain_chakra_cap", engine.retainChakraCap());
	state.set("retained_chakra", engine.retainedChakra());
	state.set("pending_meteor", std::max(0, static_cast<int>(engine.enemy().statuses.value("METEOR"))));

	Json hand = Json::array();
	for(std::size_t index = 0; index < engine.hand().size(); ++index) {
		const HandCard& handCard = engine.hand()[index];
		const CardDefinition* card = engine.cardDatabase().find(handCard.cardId);
		if(card == nullptr) {
			continue;
		}
		Json entry = Json::object();
		entry.set("id", card->id);
		entry.set("instance_id", handCard.instanceId);
		entry.set("name", handCard.displayName.empty() ? card->name : handCard.displayName);
		entry.set("base_name", card->name);
		entry.set("cost", engine.handCardCost(index));
		entry.set("base_cost", card->cost);
		entry.set("cost_override", handCard.costOverride);
		entry.set("cost_delta", handCard.costDelta);
		entry.set("type", toString(card->type));
		entry.set("element", toString(card->element));
		entry.set("description", card->description);
		entry.set("exhaust", card->exhaust || handCard.exhaustOverride);
		entry.set("exhaust_override", handCard.exhaustOverride);
		entry.set("temporary", handCard.temporary);
		entry.set("playable", engine.canPlayAt(index));
		Json tags = Json::array();
		for(const std::string& tag : card->tags) {
			tags.push(std::string(tag));
		}
		entry.set("tags", std::move(tags));
		hand.push(std::move(entry));
	}
	state.set("hand", std::move(hand));

	Json scrolls = Json::array();
	for(const std::string& id : engine.scrollSlots()) {
		Json scroll = Json::object();
		scroll.set("id", id);
		scroll.set("cooldown", engine.scrollCooldown(id));
		scrolls.push(std::move(scroll));
	}
	state.set("scrolls", std::move(scrolls));

	Json summons = Json::array();
	for(const ActiveSummon& summon : engine.summons().active()) {
		Json entry = Json::object();
		entry.set("id", summon.cardId);
		entry.set("name", summon.name);
		entry.set("hp", summon.hp);
		entry.set("duration", summon.duration);
		entry.set("intercept", summon.intercept);
		summons.push(std::move(entry));
	}
	state.set("summons", std::move(summons));

	if(const EnemyAI* ai = engine.enemyAI()) {
		Json enemyAI = Json::object();
		enemyAI.set("id", ai->definition().id);
		enemyAI.set("kind", ai->definition().kind);
		enemyAI.set("stage", ai->stageName());
		enemyAI.set("stage_index", ai->stageIndex());
		enemyAI.set("izanagi_left", ai->izanagiLeft());
		enemyAI.set("mirror_shield", ai->mirrorShield());
		enemyAI.set("mirror_count", ai->mirrorCount());
		enemyAI.set("space", ai->activeSpace());
		enemyAI.set("reflecting", ai->isReflecting());
		enemyAI.set("intangible", ai->isIntangible(engine));
		enemyAI.set("last_skill", ai->lastSkillName());
		enemyAI.set("last_enemy_action", ai->lastSkillDescription());
		enemyAI.set("intent", ai->nextIntent(engine));
		enemyAI.set("intent_desc", ai->nextIntentDescription(engine));
		enemyAI.set("passive_name", ai->passiveName());
		enemyAI.set("passive_desc", ai->passiveDescription());
		enemyAI.set("turn", ai->turnCount());
		state.set("enemy_ai", std::move(enemyAI));
	}

	Json log = Json::array();
	const std::vector<std::string>& entries = engine.eventLog();
	const std::size_t start = entries.size() > 40 ? entries.size() - 40 : 0;
	for(std::size_t i = start; i < entries.size(); ++i) {
		log.push(entries[i]);
	}
	state.set("log", std::move(log));
	return state;
}

Json okResponse() {
	Json response = Json::object();
	response.set("ok", true);
	return response;
}

Json errorResponse(const std::string& error) {
	Json response = Json::object();
	response.set("ok", false);
	response.set("error", error);
	return response;
}

std::string stringField(const Json& request, const char* key, const std::string& fallback = "") {
	const Json* value = request.find(key);
	return value == nullptr || !value->isString() ? fallback : value->asString();
}

int intField(const Json& request, const char* key, int fallback = 0) {
	const Json* value = request.find(key);
	return value == nullptr || !value->isNumber() ? fallback : static_cast<int>(value->asInt(fallback));
}

bool boolField(const Json& request, const char* key, bool fallback = false) {
	const Json* value = request.find(key);
	return value == nullptr || !value->isBool() ? fallback : value->asBool(fallback);
}

std::vector<std::string> stringArray(const Json& request, const char* key) {
	std::vector<std::string> result;
	const Json* value = request.find(key);
	if(value == nullptr || !value->isArray()) {
		return result;
	}
	for(const Json& item : value->asArray()) {
		if(item.isString()) {
			result.push_back(item.asString());
		}
	}
	return result;
}

double doubleField(const Json& request, const char* key, double fallback = 1.0) {
	const Json* value = request.find(key);
	return value == nullptr || !value->isNumber() ? fallback : value->asDouble(fallback);
}

std::shared_ptr<const EnemyDefinition> scaledEnemy(const EnemyDefinition& source, double hpScale,
	double damageScale) {
	auto scaled = std::make_shared<EnemyDefinition>(source);
	scaled->hp = std::max(1, static_cast<int>(std::round(source.hp * hpScale)));
	for(EnemyStage& stage : scaled->stages) {
		stage.hp = std::max(1, static_cast<int>(std::round(stage.hp * hpScale)));
	}
	for(auto& skillEntry : scaled->skills) {
		for(Effect& effect : skillEntry.second.effects) {
			if(toUpper(effect.action) == "DEAL_DAMAGE") {
				effect.amount = std::max(1, static_cast<int>(std::round(effect.amount * damageScale)));
				if(effect.perUnit > 0) {
					effect.perUnit = std::max(1, static_cast<int>(std::round(effect.perUnit * damageScale)));
				}
			}
		}
	}
	return scaled;
}

Combatant& resolveCombatant(BattleEngine& engine, const std::string& target) {
	return toUpper(target) == "PLAYER" ? engine.player() : engine.enemy();
}

Json modifierResponse(BattleEngine& engine, const Json& request) {
	if(request.contains("summon_duration_bonus")) {
		engine.summons().setDurationBonus(intField(request, "summon_duration_bonus", 0));
	}
	if(request.contains("clone_cap_bonus")) {
		engine.player().cloneCapBonus += intField(request, "clone_cap_bonus", 0);
	}
	if(request.contains("max_hp_delta")) {
		engine.player().baseMaxHp = std::max(1, engine.player().baseMaxHp + intField(request, "max_hp_delta", 0));
		engine.player().clampHp();
	}
	if(request.contains("max_chakra_delta")) {
		engine.player().maxChakra = std::max(1, engine.player().maxChakra + intField(request, "max_chakra_delta", 0));
	}
	Json response = okResponse();
	response.set("state", stateJson(engine));
	return response;
}

Json handle(BattleEngine*& engine, const CardDatabase& cards, const EnemyDatabase& enemies, const Json& request,
	bool& quit) {
	const std::string command = toUpper(stringField(request, "cmd"));
	if(command == "PING") {
		Json response = okResponse();
		response.set("pong", true);
		return response;
	}
	if(command == "QUIT") {
		quit = true;
		return okResponse();
	}
	if(command == "START") {
		BattleSetup setup;
		setup.playerName = stringField(request, "player_name", "Naruto");
		setup.playerMaxHp = intField(request, "player_max_hp", 100);
		setup.playerHp = intField(request, "player_hp", 0);
		setup.playerTaiAtk = intField(request, "player_tai_atk", 10);
		setup.playerNinAtk = intField(request, "player_nin_atk", 10);
		setup.playerStartingChakra = intField(request, "player_starting_chakra", 3);
		setup.playerMaxChakra = intField(request, "player_max_chakra", 10);
		setup.playerLostEyes = intField(request, "player_lost_eyes", 0);
		setup.playerSpeedBonus = intField(request, "player_speed_bonus", 0);
		setup.retainChakraCap = std::max(0, intField(request, "retain_chakra_cap", 0));
		const Json* costDeltas = request.find("card_cost_deltas");
		if(costDeltas != nullptr && costDeltas->isObject()) {
			for(const auto& entry : costDeltas->asObject()) {
				setup.cardCostDeltas[toUpper(entry.first)] = static_cast<int>(entry.second.asInt(0));
			}
		}
		setup.enemyName = stringField(request, "enemy_name", "Enemy");
		setup.enemyMaxHp = intField(request, "enemy_max_hp", 100);
		setup.enemyAttackDamage = intField(request, "enemy_attack_damage", 0);
		setup.enemyAttackHits = intField(request, "enemy_attack_hits", 1);
		setup.openingHand = intField(request, "opening_hand", 5);
		setup.drawPerTurn = intField(request, "draw_per_turn", 5);
		setup.chakraPerTurn = intField(request, "chakra_per_turn", 3);
		setup.handLimit = intField(request, "hand_limit", 10);
		setup.summonSlots = intField(request, "summon_slots", 1);
		setup.summonMaster = boolField(request, "summon_master", false);
		setup.seed = static_cast<std::uint32_t>(intField(request, "seed", 0x4E415255));
		setup.deck = stringArray(request, "deck");
		setup.scrolls = stringArray(request, "scrolls");
		if(setup.deck.empty()) {
			setup.deck = {"B01", "B02", "B03", "B04", "B05"};
		}

		const std::string enemyId = stringField(request, "enemy_id");
		std::shared_ptr<const EnemyDefinition> enemyDefinition;
		if(!enemyId.empty()) {
			const EnemyDefinition* found = enemies.find(enemyId);
			if(found == nullptr) {
				return errorResponse("unknown enemy_id: " + enemyId);
			}
			const double hpScale = std::max(0.1, doubleField(request, "enemy_hp_scale", 1.0));
			const double damageScale = std::max(0.1, doubleField(request, "enemy_damage_scale", 1.0));
			enemyDefinition = scaledEnemy(*found, hpScale, damageScale);
			setup.enemyName = found->name;
		}

		delete engine;
		engine = new BattleEngine(cards);
		if(enemyDefinition) {
			engine->attachEnemy(std::move(enemyDefinition));
		}
		try {
			engine->start(setup);
		} catch(const std::exception& error) {
			delete engine;
			engine = nullptr;
			return errorResponse(error.what());
		}
		Json response = okResponse();
		response.set("state", stateJson(*engine));
		return response;
	}
	if(engine == nullptr) {
		return errorResponse("battle not started");
	}

	if(command == "STATE" || command == "GET_STATE") {
		Json response = okResponse();
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "PLAY" || command == "PLAY_CARD") {
		const std::string cardId = stringField(request, "card_id");
		const std::string target = stringField(request, "target", "ENEMY");
		PlayResult result;
		if(request.contains("hand_index")) {
			result = engine->playCardAt(static_cast<std::size_t>(std::max(0, intField(request, "hand_index", 0))),
				target, boolField(request, "upgraded", false));
		} else if(request.contains("instance_id")) {
			result = engine->playCardByInstance(stringField(request, "instance_id"), target,
				boolField(request, "upgraded", false));
		} else {
			result = engine->playCard(cardId, target, boolField(request, "upgraded", false));
		}
		Json response = result.ok ? okResponse() : errorResponse(result.error);
		response.set("card_id", result.cardId);
		response.set("instance_id", result.instanceId);
		response.set("cost_paid", result.costPaid);
		response.set("damage", result.damage);
		response.set("victory", result.victory);
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "END_TURN") {
		const EndTurnResult result = engine->endTurn();
		Json response = result.ok ? okResponse() : errorResponse("not in player turn");
		response.set("clone_volley_damage", result.cloneVolleyDamage);
		response.set("enemy_damage", result.enemyDamage);
		response.set("victory", result.victory);
		response.set("defeat", result.defeat);
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "ENEMY_ATTACK") {
		const DamageResult result = engine->enemyAttack(intField(request, "amount", 0),
			intField(request, "hits", 1), boolField(request, "guaranteed", false),
			boolField(request, "ignore_block", false));
		Json response = okResponse();
		response.set("hp_loss", result.hpLoss);
		response.set("blocked", result.blocked);
		response.set("clones_consumed", result.clonesConsumed);
		response.set("revived", result.revived);
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "ADD_CARD" || command == "ADD_CARD_TO_HAND") {
		const bool added = engine->addCardToHand(stringField(request, "card_id"),
			intField(request, "cost_override", -1), boolField(request, "temporary", false),
			intField(request, "cost_delta", 0), boolField(request, "exhaust", false),
			stringField(request, "display_name"));
		Json response = added ? okResponse() : errorResponse("card not added");
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "DRAW") {
		engine->drawCards(intField(request, "amount", 1));
		Json response = okResponse();
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "ADD_STATUS") {
		const bool added = engine->addStatus(resolveCombatant(*engine, stringField(request, "target", "PLAYER")),
			stringField(request, "key"), intField(request, "stacks", 1), intField(request, "duration", 0),
			static_cast<double>(intField(request, "value", 0)), boolField(request, "debuff", true));
		Json response = added ? okResponse() : errorResponse("status not applied");
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "REMOVE_STATUS") {
		engine->removeStatus(resolveCombatant(*engine, stringField(request, "target", "PLAYER")),
			stringField(request, "key"));
		Json response = okResponse();
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "GAIN_BLOCK") {
		engine->gainBlock(resolveCombatant(*engine, stringField(request, "target", "PLAYER")),
			intField(request, "amount", 0));
		Json response = okResponse();
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "GAIN_CHAKRA") {
		engine->gainChakra(engine->player(), intField(request, "amount", 0));
		Json response = okResponse();
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "USE_SCROLL") {
		const bool used = engine->useScroll(stringField(request, "card_id"));
		Json response = used ? okResponse() : errorResponse("scroll unavailable");
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "EQUIP_SCROLL") {
		const bool equipped = engine->equipScroll(stringField(request, "card_id"));
		Json response = equipped ? okResponse() : errorResponse("scroll not equipped");
		response.set("state", stateJson(*engine));
		return response;
	}
	if(command == "MODIFIER") {
		return modifierResponse(*engine, request);
	}
	if(command == "NEXT_CARD_FREE") {
		engine->setNextCardFree(boolField(request, "value", true));
		Json response = okResponse();
		response.set("state", stateJson(*engine));
		return response;
	}
	return errorResponse("unknown command: " + command);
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

	CardDatabase cards;
	EnemyDatabase enemies;
	try {
		cards.loadFromFile(cardsPath);
		if(!tokensPath.empty()) {
			std::ifstream tokensProbe(tokensPath);
			if(tokensProbe.good()) {
				cards.loadFromFile(tokensPath);
			}
		}
		enemies.loadFromFile(enemiesPath);
	} catch(const std::exception& error) {
		std::cerr << "naruto_cli: " << error.what() << '\n';
		return 2;
	}

	BattleEngine* engine = nullptr;
	bool quit = false;
	std::string line;
	while(!quit && std::getline(std::cin, line)) {
		if(line.empty()) {
			continue;
		}
		try {
			const Json request = Json::parse(line);
			Json response = handle(engine, cards, enemies, request, quit);
			std::cout << response.dump(0) << '\n' << std::flush;
		} catch(const std::exception& error) {
			std::cout << errorResponse(error.what()).dump(0) << '\n' << std::flush;
		}
	}
	delete engine;
	return 0;
}
