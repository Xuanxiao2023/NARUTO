#include "naruto/EnemyAI.hpp"

#include "naruto/BattleEngine.hpp"

#include <algorithm>
#include <numeric>

namespace naruto {

namespace {

const EnemySkill* firstSkill(const EnemyDefinition& definition) {
	return definition.skills.empty() ? nullptr : &definition.skills.begin()->second;
}

std::string describeEffect(const Effect& effect) {
	if(effect.action == "DEAL_DAMAGE") {
		std::string text = "造成 " + std::to_string(effect.amount);
		if(effect.hits > 1) {
			text += " x" + std::to_string(effect.hits);
		}
		text += " 点";
		if(effect.ignoreBlock) {
			text += "穿甲";
		}
		if(effect.trueDamage) {
			text += "真实";
		}
		return text + "伤害";
	}
	if(effect.action == "GAIN_BLOCK") {
		return "获得 " + std::to_string(effect.amount) + " 点护甲";
	}
	if(effect.action == "ADD_STATUS") {
		std::string text = "施加 [" + effect.key + "]";
		if(effect.stacks > 0) {
			text += " x" + std::to_string(effect.stacks);
		}
		if(effect.duration > 0) {
			text += "（" + std::to_string(effect.duration) + " 回合）";
		}
		return text;
	}
	if(effect.action == "HEAL") {
		return "回复 " + std::to_string(effect.amount) + " 点 HP";
	}
	if(effect.action == "LOSE_HP") {
		return "失去 " + std::to_string(effect.amount) + " 点 HP";
	}
	if(effect.action == "LOSE_CHAKRA") {
		return "扣除 " + std::to_string(effect.amount) + " 点查克拉";
	}
	if(effect.action == "DRAW") {
		return "抽 " + std::to_string(effect.amount) + " 张牌";
	}
	if(effect.action == "REMOVE_CLONES") {
		return "清除影分身";
	}
	return effect.action + (effect.amount != 0 ? " " + std::to_string(effect.amount) : "");
}

std::string describeSkill(const EnemySkill& skill) {
	std::string text = skill.name;
	if(!skill.effects.empty()) {
		text += "：";
		for(std::size_t i = 0; i < skill.effects.size(); ++i) {
			if(i > 0) {
				text += "；";
			}
			text += describeEffect(skill.effects[i]);
		}
	} else if(!skill.intent.empty()) {
		text += "：" + skill.intent;
	}
	return text;
}

} // namespace

EnemyAI::EnemyAI(const EnemyDefinition& definition, std::uint32_t seed)
	: definition_(&definition), rng_(seed) {}

void EnemyAI::reset(BattleEngine& engine) {
	turnCounter_ = 0;
	sequenceIndex_ = 0;
	stageIndex_ = definition_->stages.empty() ? -1 : 0;
	phaseIndex_ = -1;
	mirrorShield_ = 0;
	mirrorCount_ = 0;
	mirrorReinforced_ = false;
	izanagiLeft_ = activeMechanics().izanagiCount;
	spaceIndex_ = -1;
	reflectActive_ = false;
	fatalSurvived_ = false;
	lastSkillId_.clear();
	lastSkillName_.clear();
	lastSkillDescription_.clear();
	lastSkillRepeats_ = 0;

	Combatant& enemy = engine.enemy();
	enemy.name = definition_->name;
	enemy.baseMaxHp = stageIndex_ >= 0 ? definition_->stages[0].hp : definition_->hp;
	enemy.maxHpBonus = 0;
	enemy.hp = enemy.baseMaxHp;
	enemy.block = definition_->block;
	enemy.speed = definition_->speed;
	enemy.dodgeChance = definition_->dodge / 100.0;
	enemy.statuses.clear();

	const EnemyMechanics mechanics = activeMechanics();
	if(mechanics.iceMirrorCount > 0) {
		refreshIceMirrors(engine);
	}
	if(!mechanics.spaces.empty()) {
		spaceIndex_ = 0;
		applySpace(engine, mechanics.spaces[0]);
	}
	engine.log("ENEMY_READY " + definition_->id + " hp=" + std::to_string(enemy.hp) +
		(stageIndex_ >= 0 ? " stage=" + definition_->stages[0].name : ""));
}

EnemyMechanics EnemyAI::activeMechanics() const {
	if(stageIndex_ >= 0 && stageIndex_ < static_cast<int>(definition_->stages.size())) {
		const EnemyStage& stage = definition_->stages[stageIndex_];
		if(stage.hasMechanics) {
			return stage.mechanics;
		}
	}
	if(phaseIndex_ >= 0 && phaseIndex_ < static_cast<int>(definition_->phases.size())) {
		const EnemyPhase& phase = definition_->phases[phaseIndex_];
		if(phase.hasMechanics) {
			return phase.mechanics;
		}
	}
	return definition_->mechanics;
}

std::string EnemyAI::currentMode() const {
	if(stageIndex_ >= 0 && stageIndex_ < static_cast<int>(definition_->stages.size())) {
		const EnemyStage& stage = definition_->stages[stageIndex_];
		if(!stage.mode.empty()) {
			return stage.mode;
		}
	}
	if(phaseIndex_ >= 0 && phaseIndex_ < static_cast<int>(definition_->phases.size())) {
		const EnemyPhase& phase = definition_->phases[phaseIndex_];
		if(!phase.mode.empty()) {
			return phase.mode;
		}
	}
	return definition_->aiMode;
}

const std::vector<std::string>& EnemyAI::currentSequence() const {
	if(stageIndex_ >= 0 && stageIndex_ < static_cast<int>(definition_->stages.size()) &&
		!definition_->stages[stageIndex_].sequence.empty()) {
		return definition_->stages[stageIndex_].sequence;
	}
	if(phaseIndex_ >= 0 && phaseIndex_ < static_cast<int>(definition_->phases.size()) &&
		!definition_->phases[phaseIndex_].sequence.empty()) {
		return definition_->phases[phaseIndex_].sequence;
	}
	return definition_->sequence;
}

const std::vector<EnemyWeight>& EnemyAI::currentWeights() const {
	if(stageIndex_ >= 0 && stageIndex_ < static_cast<int>(definition_->stages.size()) &&
		!definition_->stages[stageIndex_].weights.empty()) {
		return definition_->stages[stageIndex_].weights;
	}
	if(phaseIndex_ >= 0 && phaseIndex_ < static_cast<int>(definition_->phases.size()) &&
		!definition_->phases[phaseIndex_].weights.empty()) {
		return definition_->phases[phaseIndex_].weights;
	}
	return definition_->weights;
}

void EnemyAI::updatePhase(BattleEngine& engine) {
	Combatant& enemy = engine.enemy();
	for(int i = phaseIndex_ + 1; i < static_cast<int>(definition_->phases.size()); ++i) {
		const EnemyPhase& phase = definition_->phases[i];
		if(enemy.hp * 100 > enemy.effectiveMaxHp() * phase.thresholdPercent) {
			continue;
		}
		phaseIndex_ = i;
		sequenceIndex_ = 0;
		if(phase.hasMechanics && phase.mechanics.cleanseOnPhase) {
			BuffSystem::clearNegative(enemy);
		}
		engine.log("ENEMY_PHASE " + definition_->id + " -> " + phase.name + " hp=" +
			std::to_string(enemy.hp));
		break;
	}
}

void EnemyAI::enterStage(BattleEngine& engine, int index) {
	if(index < 0 || index >= static_cast<int>(definition_->stages.size())) {
		return;
	}
	stageIndex_ = index;
	phaseIndex_ = -1;
	sequenceIndex_ = 0;
	reflectActive_ = false;
	Combatant& enemy = engine.enemy();
	const EnemyStage& stage = definition_->stages[index];
	enemy.baseMaxHp = stage.hp;
	enemy.maxHpBonus = 0;
	enemy.hp = stage.hp;
	enemy.block = 0;
	enemy.statuses.clear();
	BuffSystem::clearNegative(enemy);
	const EnemyMechanics mechanics = activeMechanics();
	if(mechanics.iceMirrorCount > 0) {
		refreshIceMirrors(engine);
	}
	if(!mechanics.spaces.empty()) {
		spaceIndex_ = 0;
		applySpace(engine, mechanics.spaces[0]);
	}
	engine.log("ENEMY_STAGE " + definition_->id + " -> " + stage.name + " hp=" + std::to_string(stage.hp));
}

void EnemyAI::syncMirrorDodge(BattleEngine& engine) {
	const EnemyMechanics mechanics = activeMechanics();
	engine.removeStatus(engine.enemy(), status::kDodge);
	if(mirrorCount_ > 0) {
		engine.addStatus(engine.enemy(), status::kDodge, 1, 0,
			static_cast<double>(mechanics.iceMirrorDodge * mirrorCount_), false);
	}
}

void EnemyAI::refreshIceMirrors(BattleEngine& engine) {
	const EnemyMechanics mechanics = activeMechanics();
	if(mechanics.iceMirrorCount <= 0) {
		return;
	}
	mirrorCount_ = mechanics.iceMirrorCount;
	mirrorShield_ = mirrorCount_ * mechanics.iceMirrorShield;
	syncMirrorDodge(engine);
	engine.log("ICE_MIRRORS refreshed count=" + std::to_string(mirrorCount_) + " shield=" +
		std::to_string(mirrorShield_));
}

void EnemyAI::reinforceIceMirrors(BattleEngine& engine, int maxAdditional) {
	const EnemyMechanics mechanics = activeMechanics();
	if(mechanics.iceMirrorCount <= 0 || maxAdditional <= 0) {
		return;
	}
	const int add = std::min(maxAdditional, mechanics.iceMirrorCount - mirrorCount_);
	if(add <= 0) {
		return;
	}
	mirrorCount_ += add;
	mirrorShield_ += add * mechanics.iceMirrorShield;
	syncMirrorDodge(engine);
	engine.log("ICE_MIRRORS reinforced added=" + std::to_string(add) + " count=" +
		std::to_string(mirrorCount_) + " shield=" + std::to_string(mirrorShield_));
}

void EnemyAI::applySpace(BattleEngine& engine, const std::string& space) {
	engine.setCardCostPenalty(0);
	engine.setGravitySpace(false);
	for(const char* key : {"LAVA_SPACE", "ICE_SPACE", "GRAVITY_SPACE"}) {
		engine.removeStatus(engine.player(), key);
	}
	if(space == "LAVA") {
		engine.addStatus(engine.player(), "LAVA_SPACE", 1, 0, 0.0, true);
	} else if(space == "ICE") {
		engine.setCardCostPenalty(1);
		engine.addStatus(engine.player(), "ICE_SPACE", 1, 0, 0.0, true);
	} else if(space == "GRAVITY") {
		engine.setGravitySpace(true);
		engine.player().dodgeChance = 0.0;
		engine.addStatus(engine.player(), "GRAVITY_SPACE", 1, 0, 0.0, true);
	}
	engine.log("SPACE_SWITCH " + definition_->id + " -> " + space);
}

void EnemyAI::onPlayerTurnStart(BattleEngine& engine) {
	const EnemyMechanics mechanics = activeMechanics();
	if(mechanics.evenTurnIntangible && isIntangible(engine)) {
		engine.log("KAMUI_INTANGIBLE active turn=" + std::to_string(engine.turnNumber()));
	}
	const std::string space = activeSpace();
	if(space == "GRAVITY") {
		engine.player().dodgeChance = 0.0;
	}
}

void EnemyAI::onPlayerTurnEnd(BattleEngine& engine) {
	(void)engine;
	reflectActive_ = false;
}

void EnemyAI::takeTurn(BattleEngine& engine) {
	++turnCounter_;
	engine.enemyAttackedLastTurn_ = true;
	const EnemyMechanics mechanics = activeMechanics();
	// A single mid-fight reinforcement: below 50% HP, restore at most two
	// mirrors. There is deliberately no recurring full refresh.
	if(mechanics.iceMirrorCount > 0 && !mirrorReinforced_ &&
		engine.enemy().hp * 2 < engine.enemy().effectiveMaxHp()) {
		mirrorReinforced_ = true;
		reinforceIceMirrors(engine, 2);
	}
	updatePhase(engine);

	// UC58's Izanami loop is a real skipped action, not just a label.
	if(engine.enemy().hasStatus(status::kIzanami)) {
		lastSkillId_ = "IZANAMI";
		lastSkillName_ = "伊邪那美·宿命循环";
		lastSkillDescription_ = "无法行动，自损 10 点真实伤害";
		engine.log("IZANAMI_LOOP enemy=" + definition_->id);
		DamageOptions options;
		options.source = "IZANAMI";
		options.guaranteedHit = true;
		options.trueDamage = true;
		engine.dealDamage(engine.enemy(), engine.enemy(), 10, options);
		return;
	}
	if(engine.enemy().hasStatus(status::kGenjutsuConfuse) ||
		engine.enemy().hasStatus(status::kConfuse)) {
		const EnemySkill* confusedSkill = chooseSkill(engine);
		int intended = definition_->speed + 6;
		if(confusedSkill != nullptr) {
			intended = 0;
			for(const Effect& effect : confusedSkill->effects) {
				if(toUpper(effect.action) == "DEAL_DAMAGE") {
					intended += std::max(1, effect.amount) * std::max(1, effect.hits);
				}
			}
			intended = std::max(1, intended);
		}
		const int backlash = std::max(1, intended / 2);
		lastSkillId_ = "CONFUSED";
		lastSkillName_ = "混乱反噬";
		lastSkillDescription_ = "攻击被幻术取消，反噬自身 " + std::to_string(backlash) + " 点";
		engine.log("ENEMY_CONFUSED_SELF_HIT enemy=" + definition_->id +
			" damage=" + std::to_string(backlash));
		DamageOptions options;
		options.guaranteedHit = true;
		options.ignoreBlock = true;
		options.trueDamage = true;
		options.bypassClones = true;
		options.source = "GENJUTSU_CONFUSE";
		engine.dealDamage(engine.enemy(), engine.enemy(), backlash, options);
		return;
	}
	if(engine.enemy().hasStatus(status::kStun)) {
		lastSkillId_ = "STUNNED";
		lastSkillName_ = "眩晕";
		lastSkillDescription_ = "本回合无法行动";
		engine.log("ENEMY_STUNNED enemy=" + definition_->id);
		return;
	}

	const EnemySkill* skill = chooseSkill(engine);
	if(skill == nullptr) {
		lastSkillName_ = "普通攻击";
		lastSkillDescription_ = "造成 " + std::to_string(definition_->speed + 6) + " 点伤害";
		engine.beginEnemyAttackContext("TAIJUTSU", false, false, "ENEMY_ATTACK");
		engine.enemyAttack(definition_->speed + 6, 1, false, false);
		engine.endEnemyAttackContext();
		return;
	}

	const std::string skillId = skill->id;
	if(skillId == lastSkillId_) {
		++lastSkillRepeats_;
	} else {
		lastSkillRepeats_ = 1;
		lastSkillId_ = skillId;
	}
	lastSkillName_ = skill->name;
	lastSkillDescription_ = describeSkill(*skill);
	if(skill->setReflect) {
		reflectActive_ = true;
	}
	engine.log("ENEMY_SKILL " + definition_->id + " " + skill->id + " / " + skill->name);
	engine.beginEnemyAttackContext(skill->attackType, skill->ranged, skill->ultimate, skill->id);
	engine.effects_.execute(skill->effects, engine.enemy_, engine.player_, nullptr, false);
	engine.endEnemyAttackContext();
}

void EnemyAI::onEnemyTurnEnd(BattleEngine& engine) {
	const EnemyMechanics mechanics = activeMechanics();
	if(mechanics.healPerTurn > 0 && engine.enemy().alive()) {
		engine.heal(engine.enemy(), mechanics.healPerTurn);
	}
	if(mechanics.blockPerTurn > 0 && engine.enemy().alive()) {
		engine.gainBlock(engine.enemy(), mechanics.blockPerTurn);
	}
	if(mechanics.selfDamagePerTurn > 0 && engine.enemy().alive()) {
		engine.dealDamage(engine.enemy(), engine.enemy(), mechanics.selfDamagePerTurn,
			DamageOptions{true, true, true, false, false, false, false, nullptr, "ENEMY_COST",
				"NONE", false, false, ""});
	}
	if(mechanics.spaceRotationEvery > 0 && !mechanics.spaces.empty() &&
		turnCounter_ > 0 && turnCounter_ % mechanics.spaceRotationEvery == 0) {
		spaceIndex_ = (spaceIndex_ + 1) % static_cast<int>(mechanics.spaces.size());
		applySpace(engine, mechanics.spaces[spaceIndex_]);
	}

	if(activeSpace() == "LAVA" && engine.enemy().alive() && engine.player().alive()) {
		DamageOptions options;
		options.trueDamage = true;
		options.ignoreBlock = true;
		options.bypassClones = true;
		options.source = "LAVA_SPACE";
		engine.dealDamage(engine.enemy(), engine.player(), mechanics.lavaDamage, options);
		if(engine.player().alive()) {
			engine.dealDamage(engine.enemy(), engine.enemy(), mechanics.lavaDamage, options);
		}
	}
	updatePhase(engine);
}

const EnemySkill* EnemyAI::chooseSkill(BattleEngine& engine) {
	(void)engine;
	const std::string mode = currentMode();
	const std::vector<EnemyWeight>& weights = currentWeights();
	const std::vector<std::string>& sequence = currentSequence();

	if(mode == "WEIGHT" || (!weights.empty() && sequence.empty())) {
		std::vector<const EnemyWeight*> candidates;
		std::vector<int> values;
		for(const EnemyWeight& weight : weights) {
			const EnemySkill* skill = definition_->findSkill(weight.skillId);
			if(skill == nullptr) {
				continue;
			}
			if(skill->ultimate && lastSkillId_ == skill->id && lastSkillRepeats_ >= 2) {
				continue;
			}
			candidates.push_back(&weight);
			values.push_back(std::max(1, weight.weight));
		}
		if(candidates.empty()) {
			return firstSkill(*definition_);
		}
		std::discrete_distribution<int> pick(values.begin(), values.end());
		return definition_->findSkill(candidates[static_cast<std::size_t>(pick(rng_))]->skillId);
	}

	if(!sequence.empty()) {
		for(std::size_t attempt = 0; attempt < sequence.size(); ++attempt) {
			const std::string& id = sequence[sequenceIndex_ % sequence.size()];
			++sequenceIndex_;
			if(const EnemySkill* skill = definition_->findSkill(id)) {
				return skill;
			}
		}
	}
	return firstSkill(*definition_);
}

bool EnemyAI::onLethal(BattleEngine& engine) {
	const EnemyMechanics mechanics = activeMechanics();
	if(mechanics.firstFatalSurvive && !fatalSurvived_) {
		fatalSurvived_ = true;
		engine.enemy().hp = 1;
		engine.enemy().block += 25;
		engine.log("ENEMY_FATAL_SURVIVE " + definition_->id);
		return true;
	}
	if(izanagiLeft_ > 0) {
		--izanagiLeft_;
		engine.enemy().hp = mechanics.izanagiHeal;
		engine.enemy().block = 0;
		BuffSystem::clearNegative(engine.enemy());
		engine.log("ENEMY_IZANAGI " + definition_->id + " remaining=" + std::to_string(izanagiLeft_) +
			" hp=" + std::to_string(mechanics.izanagiHeal));
		return true;
	}
	if(stageIndex_ >= 0 && stageIndex_ + 1 < static_cast<int>(definition_->stages.size())) {
		enterStage(engine, stageIndex_ + 1);
		return true;
	}
	return false;
}

int EnemyAI::modifyIncomingDamage(BattleEngine& engine, int damage, const DamageOptions& options) {
	const EnemyMechanics mechanics = activeMechanics();
	if(isIntangible(engine) && !options.ignoreIntangibility) {
		engine.log("KAMUI_INTANGIBLE ignored=" + std::to_string(damage));
		return 0;
	}
	if(mechanics.immuneGenjutsu && options.card != nullptr && options.card->type == CardType::Genjutsu) {
		engine.log("GENJUTSU_IMMUNE " + definition_->id);
		return 0;
	}
	if(mechanics.physicalReduction > 0 && options.card != nullptr &&
		(options.card->type == CardType::Taijutsu || options.card->type == CardType::Tool)) {
		damage = std::max(0, damage * (100 - mechanics.physicalReduction) / 100);
	}
	if(mechanics.damageReduction > 0) {
		damage = std::max(0, damage * (100 - mechanics.damageReduction) / 100);
	}

	if(mirrorShield_ > 0) {
		const int perMirror = std::max(1, mechanics.iceMirrorShield);
		const int absorbed = std::min(mirrorShield_, damage);
		mirrorShield_ -= absorbed;
		damage -= absorbed;
		const int newCount = mirrorShield_ == 0 ? 0 : (mirrorShield_ + perMirror - 1) / perMirror;
		if(newCount != mirrorCount_) {
			mirrorCount_ = newCount;
			syncMirrorDodge(engine);
			engine.log("ICE_MIRRORS shattered count=" + std::to_string(mirrorCount_) +
				" shield=" + std::to_string(mirrorShield_));
		}
		if(mirrorShield_ == 0) {
			engine.log("ICE_MIRRORS broken");
			if(damage > 0) {
				damage = damage * 75 / 100;
				engine.log("ICE_MIRRORS body_damage_reduced_25");
			}
		} else if(damage > 0) {
			// Only overflow after the mirror shield has been fully consumed is
			// reduced; damage absorbed by a mirror is never halved.
			damage = damage * 75 / 100;
			engine.log("ICE_MIRRORS body_damage_reduced_25");
		}
	}

	if(stageIndex_ == 0 && options.card != nullptr && options.card->type == CardType::Ninjutsu) {
		damage = damage * 60 / 100;
	}
	return std::max(0, damage);
}

bool EnemyAI::shouldReflect(const BattleEngine& engine, const CardDefinition& card) const {
	(void)engine;
	if(!reflectActive_) {
		return false;
	}
	return card.type == CardType::Ninjutsu || card.type == CardType::Tool;
}

bool EnemyAI::isIntangible(const BattleEngine& engine) const {
	return activeMechanics().evenTurnIntangible && engine.turnNumber() % 2 == 0;
}

bool EnemyAI::hasNextStage() const {
	return stageIndex_ >= 0 && stageIndex_ + 1 < static_cast<int>(definition_->stages.size());
}

std::string EnemyAI::activeSpace() const {
	const EnemyMechanics mechanics = activeMechanics();
	if(spaceIndex_ < 0 || spaceIndex_ >= static_cast<int>(mechanics.spaces.size())) {
		return {};
	}
	return mechanics.spaces[spaceIndex_];
}

const std::string& EnemyAI::stageName() const {
	static const std::string empty;
	if(stageIndex_ >= 0 && stageIndex_ < static_cast<int>(definition_->stages.size())) {
		return definition_->stages[stageIndex_].name;
	}
	return empty;
}

const EnemySkill* EnemyAI::peekSkill() const {
	const std::string mode = currentMode();
	const std::vector<EnemyWeight>& weights = currentWeights();
	const std::vector<std::string>& sequence = currentSequence();
	if((mode == "WEIGHT" || (!weights.empty() && sequence.empty())) && !weights.empty()) {
		return definition_->findSkill(weights.front().skillId);
	}
	if(!sequence.empty()) {
		return definition_->findSkill(sequence[sequenceIndex_ % sequence.size()]);
	}
	return firstSkill(*definition_);
}

std::string EnemyAI::nextIntent(const BattleEngine& engine) const {
	(void)engine;
	const EnemySkill* skill = peekSkill();
	return skill == nullptr ? std::string() : skill->intent;
}

std::string EnemyAI::nextIntentDescription(const BattleEngine& engine) const {
	(void)engine;
	const EnemySkill* skill = peekSkill();
	return skill == nullptr ? std::string() : describeSkill(*skill);
}

std::string EnemyAI::passiveName() const {
	return definition_->passives.empty() ? "无" : definition_->passives.front();
}

std::string EnemyAI::passiveDescription() const {
	if(definition_->passives.empty()) {
		return "无";
	}
	std::string text;
	for(std::size_t i = 0; i < definition_->passives.size(); ++i) {
		if(i > 0) {
			text += " / ";
		}
		text += definition_->passives[i];
	}
	return text;
}

} // namespace naruto
