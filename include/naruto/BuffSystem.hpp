#pragma once

#include "naruto/Types.hpp"

#include <map>
#include <string>
#include <vector>

namespace naruto {

class Combatant;

struct StatusEffect {
	int stacks = 1;
	// 0 means "until removed" (permanent for the current battle).
	int duration = 0;
	double value = 0.0;
	bool debuff = true;
};

class StatusMap {
public:
	void add(const std::string& key, int stacks, int duration, double value = 0.0, bool debuff = true, int maxStacks = 999);
	bool has(const std::string& key) const;
	int stacks(const std::string& key) const;
	int duration(const std::string& key) const;
	double value(const std::string& key) const;
	double totalValue(const std::string& key) const;
	void setDuration(const std::string& key, int duration);
	void setValue(const std::string& key, double value);
	void remove(const std::string& key);
	bool removeStacks(const std::string& key, int stacks);
	// Returns the number of stacks actually removed.
	int consume(const std::string& key, int maxStacks);
	void tickDurations();
	// Tick only debuffs (true) or only buffs (false). Player buffs must survive
	// the enemy action that happens after the player's turn.
	void tickDurationsOf(bool debuff);
	void clear();
	void clearWhere(const std::vector<std::string>& keys);
	std::vector<std::string> keys() const;
	const std::map<std::string, StatusEffect>& all() const { return effects_; }
	bool empty() const { return effects_.empty(); }

private:
	std::map<std::string, StatusEffect> effects_;
};

class BuffSystem {
public:
	static bool isNegative(const std::string& key);
	static bool isControl(const std::string& key);
	static bool isBlindness(const std::string& key);
	static bool isCleanseableDebuff(const std::string& key, double value = 0.0);
	static int removeNegative(Combatant& target, int maxCount);

	static int blindnessStacks(const Combatant& target);
	static int maxHpPenalty(const Combatant& target);
	static int effectiveMaxHp(const Combatant& target);
	static void clampHp(Combatant& target);

	// Blindness is permanent until an Eternal Mangekyo Sharingan clears it.
	static void addBlindness(Combatant& target, int stacks);
	static void clearBlindness(Combatant& target);

	// Accuracy is the attacker's blind-adjusted chance before the defender's
	// dodge is subtracted. A guaranteed hit ignores both values.
	static double hitChance(const Combatant& attacker, const Combatant& defender, bool guaranteed);
	static void clearNegative(Combatant& target);
	static void clearControl(Combatant& target);
	static void tick(Combatant& target);
};

} // namespace naruto
