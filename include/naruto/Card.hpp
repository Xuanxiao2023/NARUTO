#pragma once

#include "naruto/Json.hpp"
#include "naruto/Types.hpp"

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace naruto {

// A single declarative instruction. Every card in cards.json is only a list of
// these primitives; no card-specific branch exists in the C++ battle code.
struct Effect {
	std::string action;
	std::string target = "ENEMY";
	std::string key;
	std::string status;
	std::string cardId;
	std::string flag;

	int amount = 0;
	int hits = 1;
	int stacks = 0;
	int duration = 0;
	int perUnit = 0;
	int maxUnits = 0;
	int value = 0;
	int chakra = 0;
	int heal = 0;
	int costOverride = -1;
	double multiplier = 1.0;

	std::string scale = "NONE";
	std::string scaleKey;
	std::string hitsScale = "NONE";

	bool ignoreBlock = false;
	bool guaranteedHit = false;
	bool trueDamage = false;
	bool ignoreImmunity = false;
	bool consumeScale = false;
	bool bypassClones = false;
	bool debuff = true;
	bool exhaust = false;
	bool temporary = false;
	int costDelta = 0;

	std::vector<Condition> conditions;
};

struct SummonSpec {
	int duration = 0;
	int hp = 0;
	int intercept = 0;
	std::vector<Effect> onSummon;
	std::vector<Effect> onTurnEnd;
};

struct CardUpgrade {
	std::string name;
	std::vector<Effect> effects;
};

struct CardDefinition {
	std::string id;
	std::string name;
	std::string description;
	Clan clan = Clan::Base;
	int cost = 0;
	CardType type = CardType::Ninjutsu;
	Element element = Element::None;
	std::vector<std::string> tags;
	int unlockTier = 1;
	bool exhaust = false;
	int cooldown = 0;
	std::vector<Condition> requirements;
	bool requireAny = false;
	std::vector<CostRule> costRules;
	std::vector<Effect> effects;
	std::vector<Effect> onDraw;
	std::optional<SummonSpec> summon;
	std::optional<CardUpgrade> upgrade;

	bool hasTag(const std::string& tag) const;
	bool isTagged(const std::string& tag) const { return hasTag(tag); }
};

class CardDatabase {
public:
	void add(CardDefinition card);
	const CardDefinition* find(const std::string& id) const;
	const std::vector<CardDefinition>& all() const { return cards_; }
	std::size_t size() const { return cards_.size(); }
	bool empty() const { return cards_.empty(); }

	void loadFromJson(const Json& root);
	void loadFromFile(const std::string& path);
	void validate() const;

	static CardDefinition cardFromJson(const Json& value);
	static Effect effectFromJson(const Json& value);
	static Condition conditionFromJson(const Json& value);

private:
	std::vector<CardDefinition> cards_;
	std::unordered_map<std::string, std::size_t> index_;
};

} // namespace naruto
