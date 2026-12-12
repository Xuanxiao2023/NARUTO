#pragma once

#include "naruto/BuffSystem.hpp"

#include <string>

namespace naruto {

struct Combatant {
	std::string name;
	bool playerControlled = false;

	int baseMaxHp = 100;
	int maxHpBonus = 0;
	int hp = 100;
	int block = 0;

	int chakra = 0;
	int maxChakra = 10;

	int speed = 0;
	int taiAtk = 10;
	int ninAtk = 10;

	int clones = 0;
	int cloneCap = 5;
	int cloneCapBonus = 0;

	int natureEnergy = 0; // 0..100 sage energy
	int bijuuRage = 0;    // 0..100 tailed-beast rage
	int lostEyes = 0;     // cross-battle Uchiha eye loss (0..2)
	bool eternalMangekyo = false;

	double dodgeChance = 0.0;
	double critChance = 0.0;

	StatusMap statuses;

	bool alive() const { return hp > 0; }
	int effectiveMaxHp() const { return BuffSystem::effectiveMaxHp(*this); }
	int effectiveCloneCap() const;
	int blindnessStacks() const { return BuffSystem::blindnessStacks(*this); }
	double accuracy() const;

	bool hasStatus(const std::string& key) const { return statuses.has(key); }
	int statusStacks(const std::string& key) const { return statuses.stacks(key); }

	void clampHp() { BuffSystem::clampHp(*this); }
	void clearClones();
	int addClones(int amount);
	int removeClones(int amount);
	void raiseCloneCap(int amount);

	void addNatureEnergy(int amount);
	void addBijuuRage(int amount);
};

} // namespace naruto
