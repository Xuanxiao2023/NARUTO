#pragma once

#include "naruto/Card.hpp"

#include <string>
#include <vector>

namespace naruto {

struct ActiveSummon {
	std::string cardId;
	std::string name;
	int hp = 0;
	int maxHp = 0;
	int duration = 0;
	int intercept = 0;
	std::vector<Effect> onTurnEnd;

	bool alive() const { return hp > 0 || maxHp == 0; }
	bool durationOnly() const { return maxHp == 0; }
};

// Owns the independent summon slots (1 by default, 2 with the Summon Master
// talent). Effects are executed by BattleEngine so the summon system stays a
// pure state container and remains easy to test.
class SummonSystem {
public:
	explicit SummonSystem(int slotLimit = 1) : slotLimit_(slotLimit) {}

	int slotLimit() const { return slotLimit_; }
	void setSlotLimit(int limit) { slotLimit_ = limit; }
	void setDurationBonus(int bonus) { durationBonus_ = bonus; }
	int durationBonus() const { return durationBonus_; }
	int size() const { return static_cast<int>(active_.size()); }
	bool hasRoom() const { return size() < slotLimit_; }
	bool empty() const { return active_.empty(); }

	// Returns false when all slots are occupied.
	bool add(const CardDefinition& card);
	bool remove(const std::string& cardId);
	void clear() { active_.clear(); }

	const std::vector<ActiveSummon>& active() const { return active_; }
	std::vector<ActiveSummon>& active() { return active_; }

	// Intercepts incoming damage before block/clone mitigation. Returns the
	// amount absorbed and removes exhausted intercept summons.
	int absorbIncomingDamage(int amount);

	// Called once after all on-turn-end effects have resolved.
	void tickEndOfTurn();

private:
	int slotLimit_ = 1;
	int durationBonus_ = 0;
	std::vector<ActiveSummon> active_;
};

} // namespace naruto
