#include "naruto/Enemy.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace naruto {

namespace {

std::string stringField(const Json& object, const char* key, const std::string& fallback = "") {
	const Json* value = object.find(key);
	return value == nullptr || !value->isString() ? fallback : value->asString();
}

int intField(const Json& object, const char* key, int fallback = 0) {
	const Json* value = object.find(key);
	return value == nullptr || !value->isNumber() ? fallback : static_cast<int>(value->asInt(fallback));
}

double doubleField(const Json& object, const char* key, double fallback = 0.0) {
	const Json* value = object.find(key);
	return value == nullptr || !value->isNumber() ? fallback : value->asDouble(fallback);
}

bool boolField(const Json& object, const char* key, bool fallback = false) {
	const Json* value = object.find(key);
	return value == nullptr || !value->isBool() ? fallback : value->asBool(fallback);
}

std::vector<std::string> stringArray(const Json& object, const char* key) {
	std::vector<std::string> result;
	const Json* value = object.find(key);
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

std::string requireString(const Json& object, const char* key) {
	const Json* value = object.find(key);
	if(value == nullptr || !value->isString() || value->asString().empty()) {
		throw std::runtime_error(std::string("enemy is missing required string '") + key + "'");
	}
	return value->asString();
}

} // namespace

const EnemySkill* EnemyDefinition::findSkill(const std::string& skillId) const {
	const auto it = skills.find(toUpper(skillId));
	return it == skills.end() ? nullptr : &it->second;
}

std::vector<EnemyWeight> EnemyDatabase::weightsFromJson(const Json& value) {
	std::vector<EnemyWeight> result;
	if(!value.isArray()) {
		return result;
	}
	for(const Json& item : value.asArray()) {
		if(item.isString()) {
			result.push_back(EnemyWeight{item.asString(), 1});
			continue;
		}
		if(!item.isObject()) {
			continue;
		}
		EnemyWeight weight;
		weight.skillId = stringField(item, "skill", stringField(item, "id"));
		weight.weight = std::max(1, intField(item, "weight", 1));
		if(!weight.skillId.empty()) {
			result.push_back(std::move(weight));
		}
	}
	return result;
}

EnemyMechanics EnemyDatabase::mechanicsFromJson(const Json& value) {
	EnemyMechanics mechanics;
	if(!value.isObject()) {
		return mechanics;
	}
	mechanics.iceMirrorCount = std::max(0, intField(value, "ice_mirror_count", 0));
	mechanics.iceMirrorShield = std::max(0, intField(value, "ice_mirror_shield", 0));
	mechanics.iceMirrorDodge = std::max(0, intField(value, "ice_mirror_dodge", 0));
	mechanics.iceRefreshEvery = std::max(0, intField(value, "ice_refresh_every", 0));
	mechanics.izanagiCount = std::max(0, intField(value, "izanagi_count", 0));
	mechanics.izanagiHeal = std::max(1, intField(value, "izanagi_heal", 55));
	mechanics.evenTurnIntangible = boolField(value, "even_turn_intangible", false);
	mechanics.spaceRotationEvery = std::max(0, intField(value, "space_rotation_every", 0));
	mechanics.spaces = stringArray(value, "spaces");
	mechanics.lavaDamage = std::max(0, intField(value, "lava_damage", 10));
	mechanics.healPerTurn = std::max(0, intField(value, "heal_per_turn", 0));
	mechanics.immuneGenjutsu = boolField(value, "immune_genjutsu", false);
	mechanics.cleanseOnPhase = boolField(value, "cleanse_on_phase", false);
	mechanics.firstFatalSurvive = boolField(value, "first_fatal_survive", false);
	mechanics.physicalReduction = std::max(0, intField(value, "physical_reduction", 0));
	mechanics.damageReduction = std::max(0, intField(value, "damage_reduction", 0));
	mechanics.blockPerTurn = std::max(0, intField(value, "block_per_turn", 0));
	mechanics.selfDamagePerTurn = std::max(0, intField(value, "self_damage_per_turn", 0));
	return mechanics;
}

EnemySkill EnemyDatabase::skillFromJson(const std::string& id, const Json& value) {
	if(!value.isObject()) {
		throw std::runtime_error("enemy skill must be an object: " + id);
	}
	EnemySkill skill;
	skill.id = toUpper(id);
	skill.name = stringField(value, "name", skill.id);
	skill.intent = stringField(value, "intent", skill.name);
	skill.weight = std::max(1, intField(value, "weight", 1));
	skill.ultimate = boolField(value, "ultimate", false);
	skill.setReflect = boolField(value, "set_reflect", false);
	skill.cooldown = std::max(0, intField(value, "cooldown", 0));
	skill.attackType = toUpper(stringField(value, "attack_type", "NINJUTSU"));
	skill.ranged = boolField(value, "is_ranged", false);
	const Json* effects = value.find("effects");
	if(effects != nullptr) {
		if(!effects->isArray()) {
			throw std::runtime_error("enemy skill '" + id + "': effects must be an array");
		}
		for(const Json& effect : effects->asArray()) {
			skill.effects.push_back(CardDatabase::effectFromJson(effect));
		}
	}
	return skill;
}

EnemyDefinition EnemyDatabase::enemyFromJson(const Json& value) {
	if(!value.isObject()) {
		throw std::runtime_error("enemy must be an object");
	}
	EnemyDefinition enemy;
	enemy.id = toUpper(requireString(value, "id"));
	enemy.name = requireString(value, "name");
	enemy.act = stringField(value, "act", "1");
	enemy.route = toUpper(stringField(value, "route", "ANY"));
	enemy.kind = toUpper(stringField(value, "kind", "MINION"));
	enemy.description = stringField(value, "description");
	enemy.hp = std::max(1, intField(value, "hp", 1));
	enemy.speed = intField(value, "speed", 0);
	enemy.block = std::max(0, intField(value, "block", 0));
	enemy.dodge = std::max(0.0, doubleField(value, "dodge", 0.0));
	enemy.passives = stringArray(value, "passives");

	const Json* ai = value.find("ai");
	const Json* aiObject = ai != nullptr && ai->isObject() ? ai : &value;
	enemy.aiMode = toUpper(stringField(*aiObject, "mode", "SEQ"));
	enemy.sequence = stringArray(*aiObject, "sequence");
	const Json* weights = aiObject->find("weights");
	if(weights != nullptr) {
		enemy.weights = weightsFromJson(*weights);
	}

	const Json* mechanics = value.find("mechanics");
	if(mechanics != nullptr) {
		enemy.mechanics = mechanicsFromJson(*mechanics);
	}

	const Json* phases = value.find("phases");
	if(phases != nullptr) {
		if(!phases->isArray()) {
			throw std::runtime_error("enemy '" + enemy.id + "': phases must be an array");
		}
		for(const Json& phaseValue : phases->asArray()) {
			if(!phaseValue.isObject()) {
				continue;
			}
			EnemyPhase phase;
			phase.thresholdPercent = std::clamp(intField(phaseValue, "threshold", 0), 0, 100);
			phase.name = stringField(phaseValue, "name", "phase");
			phase.mode = toUpper(stringField(phaseValue, "mode"));
			phase.sequence = stringArray(phaseValue, "sequence");
			const Json* phaseWeights = phaseValue.find("weights");
			if(phaseWeights != nullptr) {
				phase.weights = weightsFromJson(*phaseWeights);
			}
			const Json* phaseMechanics = phaseValue.find("mechanics");
			if(phaseMechanics != nullptr) {
				phase.mechanics = mechanicsFromJson(*phaseMechanics);
				phase.hasMechanics = true;
			}
			enemy.phases.push_back(std::move(phase));
		}
	}

	const Json* stages = value.find("stages");
	if(stages != nullptr) {
		if(!stages->isArray()) {
			throw std::runtime_error("enemy '" + enemy.id + "': stages must be an array");
		}
		for(const Json& stageValue : stages->asArray()) {
			if(!stageValue.isObject()) {
				continue;
			}
			EnemyStage stage;
			stage.name = stringField(stageValue, "name", "stage");
			stage.hp = std::max(1, intField(stageValue, "hp", enemy.hp));
			stage.mode = toUpper(stringField(stageValue, "mode"));
			stage.sequence = stringArray(stageValue, "sequence");
			const Json* stageWeights = stageValue.find("weights");
			if(stageWeights != nullptr) {
				stage.weights = weightsFromJson(*stageWeights);
			}
			const Json* stageMechanics = stageValue.find("mechanics");
			if(stageMechanics != nullptr) {
				stage.mechanics = mechanicsFromJson(*stageMechanics);
				stage.hasMechanics = true;
			}
			enemy.stages.push_back(std::move(stage));
		}
	}

	const Json* skills = value.find("skills");
	if(skills == nullptr || !skills->isObject()) {
		throw std::runtime_error("enemy '" + enemy.id + "': skills object is required");
	}
	for(const auto& entry : skills->asObject()) {
		enemy.skills.emplace(toUpper(entry.first), skillFromJson(entry.first, entry.second));
	}
	return enemy;
}

void EnemyDatabase::add(EnemyDefinition enemy) {
	if(enemy.id.empty()) {
		throw std::runtime_error("cannot add enemy without id");
	}
	if(index_.find(enemy.id) != index_.end()) {
		throw std::runtime_error("duplicate enemy id: " + enemy.id);
	}
	index_.emplace(enemy.id, enemies_.size());
	enemies_.push_back(std::move(enemy));
}

const EnemyDefinition* EnemyDatabase::find(const std::string& id) const {
	const auto it = index_.find(toUpper(id));
	return it == index_.end() ? nullptr : &enemies_[it->second];
}

void EnemyDatabase::loadFromJson(const Json& root) {
	const Json* list = &root;
	if(root.isObject()) {
		list = root.find("enemies");
		if(list == nullptr) {
			throw std::runtime_error("enemies.json object must contain 'enemies'");
		}
	}
	if(!list->isArray()) {
		throw std::runtime_error("enemies.json must be an array or have an 'enemies' array");
	}
	for(const Json& value : list->asArray()) {
		add(enemyFromJson(value));
	}
	validate();
}

void EnemyDatabase::loadFromFile(const std::string& path) {
	loadFromJson(Json::fromFile(path));
}

void EnemyDatabase::validate() const {
	if(enemies_.empty()) {
		throw std::runtime_error("enemy database is empty");
	}
	std::set<std::string> ids;
	for(const EnemyDefinition& enemy : enemies_) {
		if(!ids.insert(enemy.id).second) {
			throw std::runtime_error("duplicate enemy id: " + enemy.id);
		}
		if(enemy.name.empty() || enemy.hp <= 0) {
			throw std::runtime_error("invalid enemy: " + enemy.id);
		}
		if(enemy.skills.empty()) {
			throw std::runtime_error("enemy has no skills: " + enemy.id);
		}
		auto validateSkillId = [&](const std::string& skillId) {
			if(enemy.skills.find(toUpper(skillId)) == enemy.skills.end()) {
				throw std::runtime_error("enemy '" + enemy.id + "' references unknown skill: " + skillId);
			}
		};
		for(const std::string& skillId : enemy.sequence) {
			validateSkillId(skillId);
		}
		for(const EnemyWeight& weight : enemy.weights) {
			validateSkillId(weight.skillId);
		}
		for(const EnemyPhase& phase : enemy.phases) {
			for(const std::string& skillId : phase.sequence) {
				validateSkillId(skillId);
			}
			for(const EnemyWeight& weight : phase.weights) {
				validateSkillId(weight.skillId);
			}
		}
		for(const EnemyStage& stage : enemy.stages) {
			for(const std::string& skillId : stage.sequence) {
				validateSkillId(skillId);
			}
			for(const EnemyWeight& weight : stage.weights) {
				validateSkillId(weight.skillId);
			}
		}
	}
}

} // namespace naruto
