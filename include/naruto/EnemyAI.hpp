#pragma once

#include "naruto/Enemy.hpp"

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace naruto {

class BattleEngine;
struct CardDefinition;
struct DamageOptions;

// Data-driven enemy brain. Supports SEQ loops, WEIGHT tables and HP-threshold
// PHASE transitions, plus the scripted boss mechanics used by Milestone 2.
class EnemyAI {
public:
	explicit EnemyAI(const EnemyDefinition& definition, std::uint32_t seed = 0x454E454D);

	void reset(BattleEngine& engine);

	void onPlayerTurnStart(BattleEngine& engine);
	void onPlayerTurnEnd(BattleEngine& engine);
	void takeTurn(BattleEngine& engine);
	void onEnemyTurnEnd(BattleEngine& engine);

	// Returns true if a scripted revive/stage transition consumed the lethal
	// hit. Called by BattleEngine::handleLethal.
	bool onLethal(BattleEngine& engine);

	// Applies ice mirrors, Obito intangibility, Pain's ninjutsu reduction and
	// similar target-side modifiers. Returns the damage that reaches the body.
	int modifyIncomingDamage(BattleEngine& engine, int damage, const DamageOptions& options);

	bool shouldReflect(const BattleEngine& engine, const CardDefinition& card) const;
	bool isIntangible(const BattleEngine& engine) const;
	bool hasNextStage() const;
	bool isReflecting() const { return reflectActive_; }

	const EnemyDefinition& definition() const { return *definition_; }
	const std::string& lastSkillName() const { return lastSkillName_; }
	const std::string& lastSkillDescription() const { return lastSkillDescription_; }
	std::string passiveName() const;
	std::string passiveDescription() const;
	std::string nextIntent(const BattleEngine& engine) const;
	std::string nextIntentDescription(const BattleEngine& engine) const;
	std::string activeSpace() const;
	const std::string& stageName() const;
	int stageIndex() const { return stageIndex_; }
	int turnCount() const { return turnCounter_; }
	int izanagiLeft() const { return izanagiLeft_; }
	int mirrorShield() const { return mirrorShield_; }
	int mirrorCount() const { return mirrorCount_; }
	EnemyMechanics activeMechanics() const;

private:
	const EnemyDefinition* definition_;
	std::mt19937 rng_;

	int turnCounter_ = 0;
	int sequenceIndex_ = 0;
	int stageIndex_ = -1;
	int phaseIndex_ = -1;
	int mirrorShield_ = 0;
	int mirrorCount_ = 0;
	int izanagiLeft_ = 0;
	int spaceIndex_ = -1;
	bool reflectActive_ = false;
	bool fatalSurvived_ = false;
	bool mirrorReinforced_ = false;
	std::string lastSkillId_;
	std::string lastSkillName_;
	std::string lastSkillDescription_;
	int lastSkillRepeats_ = 0;

	void updatePhase(BattleEngine& engine);
	void enterStage(BattleEngine& engine, int index);
	void refreshIceMirrors(BattleEngine& engine);
	void reinforceIceMirrors(BattleEngine& engine, int maxAdditional);
	void syncMirrorDodge(BattleEngine& engine);
	void applySpace(BattleEngine& engine, const std::string& space);
	const EnemySkill* chooseSkill(BattleEngine& engine);
	const EnemySkill* peekSkill() const;
	std::string currentMode() const;
	const std::vector<std::string>& currentSequence() const;
	const std::vector<EnemyWeight>& currentWeights() const;
};

} // namespace naruto
