#include "naruto/Card.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <stdexcept>

namespace naruto {

namespace {

const Json* optional(const Json& object, const char* key) {
	return object.find(key);
}

std::string stringField(const Json& object, const char* key, const std::string& fallback = "") {
	const Json* value = optional(object, key);
	return value == nullptr || !value->isString() ? fallback : value->asString();
}

int intField(const Json& object, const char* key, int fallback = 0) {
	const Json* value = optional(object, key);
	return value == nullptr || !value->isNumber() ? fallback : static_cast<int>(value->asInt(fallback));
}

double doubleField(const Json& object, const char* key, double fallback = 0.0) {
	const Json* value = optional(object, key);
	return value == nullptr || !value->isNumber() ? fallback : value->asDouble(fallback);
}

bool boolField(const Json& object, const char* key, bool fallback = false) {
	const Json* value = optional(object, key);
	return value == nullptr || !value->isBool() ? fallback : value->asBool(fallback);
}

std::string normalizeTag(std::string value) {
	value = trim(value);
	for(char& c : value) {
		if(c == '-' || c == ' ') {
			c = '_';
		}
	}
	return toUpper(value);
}

std::vector<Condition> parseConditions(const Json& object, const char* key) {
	std::vector<Condition> conditions;
	const Json* list = optional(object, key);
	if(list == nullptr) {
		return conditions;
	}
	if(!list->isArray()) {
		throw std::runtime_error(std::string("field '") + key + "' must be an array");
	}
	for(const Json& item : list->asArray()) {
		conditions.push_back(CardDatabase::conditionFromJson(item));
	}
	return conditions;
}

std::vector<Effect> parseEffects(const Json& object, const char* key) {
	std::vector<Effect> effects;
	const Json* list = optional(object, key);
	if(list == nullptr) {
		return effects;
	}
	if(!list->isArray()) {
		throw std::runtime_error(std::string("field '") + key + "' must be an array");
	}
	for(const Json& item : list->asArray()) {
		effects.push_back(CardDatabase::effectFromJson(item));
	}
	return effects;
}

std::string requireString(const Json& object, const char* key) {
	const Json* value = optional(object, key);
	if(value == nullptr || !value->isString() || value->asString().empty()) {
		throw std::runtime_error(std::string("missing required string field '") + key + "'");
	}
	return value->asString();
}

Clan requireClan(const Json& object) {
	const std::string text = requireString(object, "clan");
	auto value = clanFromString(text);
	if(!value.has_value()) {
		throw std::runtime_error("unknown clan: " + text);
	}
	return *value;
}

CardType requireType(const Json& object) {
	const std::string text = requireString(object, "type");
	auto value = cardTypeFromString(text);
	if(!value.has_value()) {
		throw std::runtime_error("unknown card type: " + text);
	}
	return *value;
}

Element requireElement(const Json& object) {
	const std::string text = requireString(object, "element");
	auto value = elementFromString(text);
	if(!value.has_value()) {
		throw std::runtime_error("unknown element: " + text);
	}
	return *value;
}

} // namespace

bool CardDefinition::hasTag(const std::string& tag) const {
	const std::string wanted = normalizeTag(tag);
	return std::any_of(tags.begin(), tags.end(), [&](const std::string& item) {
		return item == wanted;
	});
}

Condition CardDatabase::conditionFromJson(const Json& value) {
	if(!value.isObject()) {
		throw std::runtime_error("condition must be an object");
	}
	Condition condition;
	condition.type = toUpper(stringField(value, "type"));
	if(condition.type.empty()) {
		condition.type = toUpper(stringField(value, "kind"));
	}
	if(condition.type.empty()) {
		throw std::runtime_error("condition is missing 'type'");
	}
	condition.key = stringField(value, "key");
	if(condition.key.empty()) {
		condition.key = stringField(value, "status");
	}
	condition.min = intField(value, "min", intField(value, "value", 0));
	condition.value = intField(value, "value", condition.min);
	condition.negate = boolField(value, "negate", false);
	return condition;
}

Effect CardDatabase::effectFromJson(const Json& value) {
	if(!value.isObject()) {
		throw std::runtime_error("effect must be an object");
	}
	Effect effect;
	effect.action = toUpper(stringField(value, "action"));
	if(effect.action.empty()) {
		throw std::runtime_error("effect is missing 'action'");
	}
	effect.target = toUpper(stringField(value, "target", "ENEMY"));
	effect.key = stringField(value, "key");
	effect.status = stringField(value, "status");
	effect.cardId = stringField(value, "card_id");
	effect.flag = stringField(value, "flag");

	effect.amount = intField(value, "amount", intField(value, "value", 0));
	effect.hits = std::max(0, intField(value, "hits", 1));
	effect.stacks = intField(value, "stacks", intField(value, "layers", 1));
	effect.duration = intField(value, "duration", intField(value, "turns", 0));
	effect.perUnit = intField(value, "per_unit", intField(value, "per", 0));
	effect.maxUnits = intField(value, "max_units", intField(value, "max", 0));
	effect.value = intField(value, "status_value", intField(value, "buff_value", 0));
	effect.chakra = intField(value, "chakra", 0);
	effect.heal = intField(value, "heal", 0);
	effect.costOverride = intField(value, "cost_override", -1);
	effect.multiplier = doubleField(value, "multiplier", 1.0);

	effect.scale = toUpper(stringField(value, "scale", "NONE"));
	effect.scaleKey = stringField(value, "scale_key");
	if(effect.scaleKey.empty()) {
		effect.scaleKey = effect.key.empty() ? effect.status : effect.key;
	}
	effect.hitsScale = toUpper(stringField(value, "hits_scale", "NONE"));

	effect.ignoreBlock = boolField(value, "ignore_block", false);
	effect.guaranteedHit = boolField(value, "guaranteed_hit", false);
	effect.trueDamage = boolField(value, "true_damage", false);
	effect.ignoreImmunity = boolField(value, "ignore_immunity", false);
	effect.consumeScale = boolField(value, "consume_scale", false);
	effect.bypassClones = boolField(value, "bypass_clones", false);
	effect.debuff = boolField(value, "debuff", true);
	effect.exhaust = boolField(value, "exhaust", false);
	effect.temporary = boolField(value, "temporary", false);
	effect.costDelta = intField(value, "cost_delta", 0);
	effect.conditions = parseConditions(value, "conditions");
	return effect;
}

CardDefinition CardDatabase::cardFromJson(const Json& value) {
	if(!value.isObject()) {
		throw std::runtime_error("card must be an object");
	}
	CardDefinition card;
	card.id = toUpper(requireString(value, "id"));
	card.name = requireString(value, "name");
	card.description = stringField(value, "description");
	card.clan = requireClan(value);
	card.cost = std::max(0, intField(value, "cost", 0));
	card.type = requireType(value);
	card.element = requireElement(value);
	card.unlockTier = std::clamp(intField(value, "unlock_tier", 1), 1, 4);
	card.exhaust = boolField(value, "exhaust", false);
	card.cooldown = std::max(0, intField(value, "cooldown", 0));
	card.requireAny = boolField(value, "require_any", false);
	card.requirements = parseConditions(value, "requirements");
	card.effects = parseEffects(value, "effects");
	card.onDraw = parseEffects(value, "on_draw");

	const Json* tags = optional(value, "tags");
	if(tags != nullptr) {
		if(!tags->isArray()) {
			throw std::runtime_error("card '" + card.id + "': tags must be an array");
		}
		for(const Json& tag : tags->asArray()) {
			if(tag.isString()) {
				card.tags.push_back(normalizeTag(tag.asString()));
			}
		}
	}

	const Json* rules = optional(value, "cost_rules");
	if(rules != nullptr) {
		if(!rules->isArray()) {
			throw std::runtime_error("card '" + card.id + "': cost_rules must be an array");
		}
		for(const Json& ruleValue : rules->asArray()) {
			if(!ruleValue.isObject()) {
				throw std::runtime_error("card '" + card.id + "': cost rule must be an object");
			}
			CostRule rule;
			rule.condition = conditionFromJson(ruleValue);
			rule.delta = intField(ruleValue, "delta", 0);
			rule.overrideCost = ruleValue.contains("override") || ruleValue.contains("override_cost");
			rule.overrideValue = intField(ruleValue, "override", intField(ruleValue, "override_cost", 0));
			rule.consumeClone = boolField(ruleValue, "consume_clone", false);
			rule.consumeStatus = stringField(ruleValue, "consume_status");
			rule.consumeStacks = intField(ruleValue, "consume_stacks", 1);
			card.costRules.push_back(std::move(rule));
		}
	}

	const Json* summon = optional(value, "summon");
	if(summon != nullptr) {
		if(!summon->isObject()) {
			throw std::runtime_error("card '" + card.id + "': summon must be an object");
		}
		SummonSpec spec;
		spec.duration = std::max(1, intField(*summon, "duration", 1));
		spec.hp = std::max(0, intField(*summon, "hp", 0));
		spec.intercept = std::max(0, intField(*summon, "intercept", 0));
		spec.onSummon = parseEffects(*summon, "on_summon");
		spec.onTurnEnd = parseEffects(*summon, "on_turn_end");
		card.summon = std::move(spec);
	}

	const Json* upgrade = optional(value, "upgrade");
	if(upgrade != nullptr) {
		if(!upgrade->isObject()) {
			throw std::runtime_error("card '" + card.id + "': upgrade must be an object");
		}
		CardUpgrade result;
		result.name = stringField(*upgrade, "name", card.name + "+");
		result.effects = parseEffects(*upgrade, "effects");
		if(result.effects.empty()) {
			result.effects = card.effects;
		}
		card.upgrade = std::move(result);
	}
	return card;
}

void CardDatabase::add(CardDefinition card) {
	if(card.id.empty()) {
		throw std::runtime_error("cannot add a card without an id");
	}
	if(index_.find(card.id) != index_.end()) {
		throw std::runtime_error("duplicate card id: " + card.id);
	}
	index_.emplace(card.id, cards_.size());
	cards_.push_back(std::move(card));
}

const CardDefinition* CardDatabase::find(const std::string& id) const {
	auto it = index_.find(toUpper(id));
	if(it == index_.end()) {
		return nullptr;
	}
	return &cards_[it->second];
}

void CardDatabase::loadFromJson(const Json& root) {
	const Json* list = &root;
	if(root.isObject()) {
		list = root.find("cards");
		if(list == nullptr) {
			throw std::runtime_error("cards.json object must contain a 'cards' array");
		}
	}
	if(!list->isArray()) {
		throw std::runtime_error("cards.json must be an array or an object with a 'cards' array");
	}
	for(const Json& value : list->asArray()) {
		add(cardFromJson(value));
	}
	validate();
}

void CardDatabase::loadFromFile(const std::string& path) {
	loadFromJson(Json::fromFile(path));
}

void CardDatabase::validate() const {
	if(cards_.empty()) {
		throw std::runtime_error("card database is empty");
	}
	std::set<std::string> ids;
	for(const CardDefinition& card : cards_) {
		if(card.id.empty() || card.name.empty()) {
			throw std::runtime_error("card id and name must not be empty");
		}
		if(!ids.insert(card.id).second) {
			throw std::runtime_error("duplicate card id: " + card.id);
		}
		if(card.cost < 0) {
			throw std::runtime_error("card '" + card.id + "': cost must be >= 0");
		}
		if(card.type == CardType::Summon && !card.summon.has_value()) {
			throw std::runtime_error("summon card '" + card.id + "' is missing a summon block");
		}
		if(card.effects.empty() && !card.summon.has_value()) {
			throw std::runtime_error("card '" + card.id + "' has no effects");
		}
	}
}

} // namespace naruto
