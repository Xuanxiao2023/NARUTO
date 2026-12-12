#pragma once

#include "naruto/Card.hpp"
#include "naruto/Json.hpp"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace naruto {

struct EnemySkill {
	std::string id;
	std::string name;
	std::string intent;
	std::vector<Effect> effects;
	int weight = 1;
	bool ultimate = false;
	bool setReflect = false;
	int cooldown = 0;
	std::string attackType = "NINJUTSU";
	bool ranged = false;
};

struct EnemyWeight {
	std::string skillId;
	int weight = 1;
};

struct EnemyMechanics {
	int iceMirrorCount = 0;
	int iceMirrorShield = 0;
	int iceMirrorDodge = 0;
	int iceRefreshEvery = 0;

	int izanagiCount = 0;
	int izanagiHeal = 55;

	bool evenTurnIntangible = false;

	int spaceRotationEvery = 0;
	std::vector<std::string> spaces;
	int lavaDamage = 10;

	int healPerTurn = 0;
	bool immuneGenjutsu = false;
	bool cleanseOnPhase = false;
	bool firstFatalSurvive = false;
	int physicalReduction = 0;
	int damageReduction = 0;
	int blockPerTurn = 0;
	int selfDamagePerTurn = 0;
};

struct EnemyPhase {
	int thresholdPercent = 0;
	std::string name;
	std::string mode;
	std::vector<std::string> sequence;
	std::vector<EnemyWeight> weights;
	EnemyMechanics mechanics;
	bool hasMechanics = false;
	bool mechanicsApplied = false;
};

struct EnemyStage {
	std::string name;
	int hp = 0;
	std::string mode;
	std::vector<std::string> sequence;
	std::vector<EnemyWeight> weights;
	EnemyMechanics mechanics;
	bool hasMechanics = false;
};

struct EnemyDefinition {
	std::string id;
	std::string name;
	std::string act;
	std::string route = "ANY";
	std::string kind = "MINION";
	std::string description;

	int hp = 1;
	int speed = 0;
	int block = 0;
	double dodge = 0.0;
	std::vector<std::string> passives;

	std::string aiMode = "SEQ";
	std::vector<std::string> sequence;
	std::vector<EnemyWeight> weights;
	EnemyMechanics mechanics;
	std::vector<EnemyPhase> phases;
	std::vector<EnemyStage> stages;
	std::map<std::string, EnemySkill> skills;

	const EnemySkill* findSkill(const std::string& skillId) const;
	bool isBoss() const { return kind == "BOSS"; }
};

class EnemyDatabase {
public:
	void loadFromJson(const Json& root);
	void loadFromFile(const std::string& path);
	void add(EnemyDefinition enemy);
	const EnemyDefinition* find(const std::string& id) const;
	const std::vector<EnemyDefinition>& all() const { return enemies_; }
	std::size_t size() const { return enemies_.size(); }
	void validate() const;

	static EnemyDefinition enemyFromJson(const Json& value);
	static EnemySkill skillFromJson(const std::string& id, const Json& value);
	static EnemyMechanics mechanicsFromJson(const Json& value);
	static std::vector<EnemyWeight> weightsFromJson(const Json& value);

private:
	std::vector<EnemyDefinition> enemies_;
	std::map<std::string, std::size_t> index_;
};

} // namespace naruto
