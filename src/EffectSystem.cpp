#include "naruto/EffectSystem.hpp"

#include "naruto/BattleEngine.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace naruto {

namespace {

std::string statusKey(const Effect& effect) {
	return effect.key.empty() ? effect.status : effect.key;
}

bool isSelfTarget(const std::string& target) {
	return target == "SELF" || target == "SOURCE" || target == "ALLY";
}

int percentOf(int value, int percent) {
	return static_cast<int>((static_cast<long long>(value) * percent) / 100);
}

} // namespace

EffectSystem::EffectSystem(BattleEngine& engine) : engine_(engine) {
	registerHandlers();
}

void EffectSystem::registerHandlers() {
	handlers_ = {
		{"DEAL_DAMAGE", &EffectSystem::handleDealDamage},
		{"DAMAGE_SELF", &EffectSystem::handleDamageSelf},
		{"LOSE_HP", &EffectSystem::handleLoseHp},
		{"SET_HP", &EffectSystem::handleSetHp},
		{"HEAL", &EffectSystem::handleHeal},
		{"HEAL_PERCENT", &EffectSystem::handleHealPercent},
		{"GAIN_BLOCK", &EffectSystem::handleGainBlock},
		{"GAIN_BLOCK_PERCENT", &EffectSystem::handleGainBlockPercent},
		{"GAIN_MAX_HP", &EffectSystem::handleGainMaxHp},
		{"GAIN_CHAKRA", &EffectSystem::handleGainChakra},
		{"GAIN_MAX_CHAKRA", &EffectSystem::handleGainMaxChakra},
		{"LOSE_CHAKRA", &EffectSystem::handleLoseChakra},
		{"DRAW", &EffectSystem::handleDraw},
		{"DISCARD", &EffectSystem::handleDiscard},
		{"ADD_STATUS", &EffectSystem::handleAddStatus},
		{"REMOVE_STATUS", &EffectSystem::handleRemoveStatus},
		{"REMOVE_NEGATIVE", &EffectSystem::handleRemoveNegative},
		{"CLEAR_CONTROL", &EffectSystem::handleClearControl},
		{"CONSUME_STATUS", &EffectSystem::handleConsumeStatus},
		{"AMPLIFY_STATUS", &EffectSystem::handleAmplifyStatus},
		{"DISPEL", &EffectSystem::handleDispel},
		{"LOSE_BLOCK", &EffectSystem::handleLoseBlock},
		{"SUMMON_CLONE", &EffectSystem::handleSummonClone},
		{"RAISE_CLONE_CAP", &EffectSystem::handleRaiseCloneCap},
		{"CONSUME_CLONES", &EffectSystem::handleConsumeClones},
		{"REMOVE_CLONES", &EffectSystem::handleRemoveClones},
		{"GAIN_NATURE", &EffectSystem::handleGainNature},
		{"GAIN_BIJUU", &EffectSystem::handleGainBijuu},
		{"ADD_BLINDNESS", &EffectSystem::handleAddBlindness},
		{"CLEAR_BLINDNESS", &EffectSystem::handleClearBlindness},
		{"ADD_LOST_EYE", &EffectSystem::handleAddLostEye},
		{"CLEAR_LOST_EYES", &EffectSystem::handleClearLostEyes},
		{"ENABLE_ETERNAL_MANGEKYO", &EffectSystem::handleEnableEternal},
		{"SET_IZANAGI", &EffectSystem::handleSetIzanagi},
		{"ADD_CARD", &EffectSystem::handleAddCard},
		{"RETURN_FROM_DISCARD", &EffectSystem::handleReturnFromDiscard},
		{"COPY_LAST_CARD", &EffectSystem::handleCopyLastCard},
		{"COPY_LAST_ENEMY_SKILL", &EffectSystem::handleCopyLastEnemySkill},
		{"SEARCH_DECK", &EffectSystem::handleSearchDeck},
		{"ADD_CURSE", &EffectSystem::handleAddCurse},
		{"ZERO_COST_NEXT", &EffectSystem::handleZeroCostNext},
		{"SET_FLAG", &EffectSystem::handleSetFlag},
		{"SUMMON", &EffectSystem::handleSummon},
		{"DETONATE_STATUS", &EffectSystem::handleDetonateStatus},
		{"NO_OP", &EffectSystem::handleNoOp},
	};
}

const std::vector<std::string>& EffectSystem::knownActions() {
	static const std::vector<std::string> actions = [] {
		std::vector<std::string> result;
		for(const char* action : {"DEAL_DAMAGE", "DAMAGE_SELF", "LOSE_HP", "SET_HP", "HEAL", "HEAL_PERCENT",
				"GAIN_BLOCK", "GAIN_BLOCK_PERCENT", "GAIN_MAX_HP", "GAIN_CHAKRA", "GAIN_MAX_CHAKRA",
				"LOSE_CHAKRA", "DRAW", "DISCARD", "ADD_STATUS", "REMOVE_STATUS", "REMOVE_NEGATIVE",
				"CLEAR_CONTROL", "CONSUME_STATUS", "AMPLIFY_STATUS", "DISPEL", "LOSE_BLOCK", "SUMMON_CLONE",
				"RAISE_CLONE_CAP", "CONSUME_CLONES", "REMOVE_CLONES", "GAIN_NATURE", "GAIN_BIJUU",
				"ADD_BLINDNESS", "CLEAR_BLINDNESS", "ADD_LOST_EYE", "CLEAR_LOST_EYES",
				"ENABLE_ETERNAL_MANGEKYO", "SET_IZANAGI", "ADD_CARD",
				"RETURN_FROM_DISCARD", "COPY_LAST_CARD", "COPY_LAST_ENEMY_SKILL", "SEARCH_DECK",
				"ADD_CURSE", "ZERO_COST_NEXT", "SET_FLAG", "SUMMON", "DETONATE_STATUS", "NO_OP"}) {
			result.emplace_back(action);
		}
		return result;
	}();
	return actions;
}

bool EffectSystem::isKnownAction(const std::string& action) {
	const std::vector<std::string>& actions = knownActions();
	return std::find(actions.begin(), actions.end(), toUpper(action)) != actions.end();
}

Combatant& EffectSystem::resolveTarget(const std::string& target, Combatant& source, Combatant& fallback) {
	if(isSelfTarget(target)) {
		return source;
	}
	if(target == "PLAYER") {
		return engine_.player();
	}
	if(target == "ENEMY" || target == "TARGET" || target == "OPPONENT" || target.empty()) {
		return engine_.enemy();
	}
	return &fallback == &source ? engine_.enemy() : fallback;
}

int EffectSystem::scaledUnits(const Effect& effect, Combatant& source, Combatant& target) {
	int units = 0;
	const std::string scale = toUpper(effect.scale);
	if(scale == "CLONES") {
		units = source.clones;
	} else if(scale == "TARGET_STATUS" || scale == "STATUS" || scale == "TARGET_STATUS_STACKS") {
		units = target.statuses.stacks(effect.scaleKey);
	} else if(scale == "SELF_STATUS") {
		units = source.statuses.stacks(effect.scaleKey);
	} else if(scale == "MISSING_HP") {
		units = std::max(0, source.effectiveMaxHp() - source.hp);
	} else if(scale == "CURRENT_HP") {
		units = source.hp;
	} else if(scale == "TARGET_CURRENT_HP") {
		units = target.hp;
	} else if(scale == "HAND_SIZE") {
		units = engine_.handSize();
	} else if(scale == "SUMMON_COUNT") {
		units = engine_.summonCount();
	} else if(scale == "BLINDNESS") {
		units = source.blindnessStacks();
	} else if(scale == "TARGET_MISSING_HP") {
		units = std::max(0, target.effectiveMaxHp() - target.hp);
	} else if(scale == "NONE" || scale.empty()) {
		units = 1;
	}

	const double factor = effect.multiplier == 0.0 ? 1.0 : effect.multiplier;
	units = static_cast<int>(std::floor(static_cast<double>(units) * factor));
	if(effect.maxUnits > 0) {
		units = std::min(units, effect.maxUnits);
	}
	units = std::max(0, units);

	if(effect.consumeScale && units > 0) {
		if(scale == "CLONES") {
			source.removeClones(units);
		} else if(scale == "TARGET_STATUS" || scale == "STATUS" || scale == "TARGET_STATUS_STACKS") {
			target.statuses.consume(effect.scaleKey, units);
		} else if(scale == "SELF_STATUS") {
			source.statuses.consume(effect.scaleKey, units);
		}
	}
	return units;
}

void EffectSystem::execute(const std::vector<Effect>& effects, Combatant& source, Combatant& target,
	const CardDefinition* card, bool upgraded) {
	for(std::size_t i = 0; i < effects.size(); ++i) {
		const Effect& effect = effects[i];
		Combatant& effectiveTarget = resolveTarget(effect.target, source, target);
		if(!checkConditions(effect.conditions, source, effectiveTarget, card)) {
			continue;
		}
		EffectContext context{source, target, card, &effect, upgraded, static_cast<int>(i)};
		executeOne(context, effect);
	}
}

void EffectSystem::executeOne(EffectContext& context, const Effect& effect) {
	auto it = handlers_.find(toUpper(effect.action));
	if(it == handlers_.end()) {
		throw std::runtime_error("unknown effect action: " + effect.action);
	}
	(this->*(it->second))(context, effect);
}

bool EffectSystem::checkConditions(const std::vector<Condition>& conditions, const Combatant& source,
	const Combatant& target, const CardDefinition* card, bool requireAny) const {
	if(conditions.empty()) {
		return true;
	}
	if(requireAny) {
		return std::any_of(conditions.begin(), conditions.end(), [&](const Condition& condition) {
			return checkCondition(condition, source, target, card);
		});
	}
	return std::all_of(conditions.begin(), conditions.end(), [&](const Condition& condition) {
		return checkCondition(condition, source, target, card);
	});
}

bool EffectSystem::checkCondition(const Condition& condition, const Combatant& source, const Combatant& target,
	const CardDefinition* card) const {
	const std::string type = toUpper(condition.type);
	const std::string& key = condition.key;
	bool result = false;

	if(type == "ALWAYS" || type == "TRUE") {
		result = true;
	} else if(type == "TARGET_HAS_STATUS" || type == "TARGET_HAS_BUFF" || type == "HAS_TARGET_STATUS") {
		result = target.statuses.stacks(key) >= std::max(1, condition.min);
	} else if(type == "SELF_HAS_STATUS" || type == "SELF_HAS_BUFF") {
		result = source.statuses.stacks(key) >= std::max(1, condition.min);
	} else if(type == "TARGET_STATUS_AT_LEAST" || type == "TARGET_STATUS_STACKS_AT_LEAST") {
		result = target.statuses.stacks(key) >= condition.min;
	} else if(type == "SELF_STATUS_AT_LEAST" || type == "SELF_STATUS_STACKS_AT_LEAST") {
		result = source.statuses.stacks(key) >= condition.min;
	} else if(type == "CLONES_AT_LEAST" || type == "HAS_CLONES") {
		result = source.clones >= std::max(1, condition.min);
	} else if(type == "LOST_EYES_LESS_THAN") {
		result = source.lostEyes < std::max(1, condition.min);
	} else if(type == "LOST_EYES_AT_MOST") {
		result = source.lostEyes <= condition.min;
	} else if(type == "SAGE_MODE" || type == "KCM_MODE" || type == "KCM" || type == "SIX_PATHS_MODE" ||
			  type == "SIX_PATHS" || type == "ETERNAL_MANGEKYO" || type == "MANGEKYO" ||
			  type == "SUSANOO" || type == "FULL_SUSANOO" || type == "RINNEGAN") {
		const char* statusName = type == "SAGE_MODE" ? status::kSageMode
			: type == "KCM_MODE" || type == "KCM"     ? status::kKcm
			: type == "SIX_PATHS_MODE" || type == "SIX_PATHS" ? status::kSixPaths
			: type == "ETERNAL_MANGEKYO"               ? status::kEternalMangekyo
			: type == "MANGEKYO"                       ? status::kMangekyo
			: type == "SUSANOO"                        ? status::kSusanoo
			: type == "FULL_SUSANOO"                   ? status::kFullSusanoo
													   : status::kRinnegan;
		result = source.hasStatus(statusName);
	} else if(type == "SELF_HP_BELOW_PERCENT") {
		result = source.hp * 100 <= source.effectiveMaxHp() * std::max(1, condition.min);
	} else if(type == "NATURE_AT_LEAST" || type == "SAGE_ENERGY_AT_LEAST") {
		result = source.natureEnergy >= condition.min;
	} else if(type == "BIJUU_AT_LEAST" || type == "BIJUU_RAGE_AT_LEAST") {
		result = source.bijuuRage >= condition.min;
	} else if(type == "DODGED_THIS_TURN") {
		result = engine_.dodgedThisTurn();
	} else if(type == "TARGET_HP_BELOW_PERCENT") {
		result = target.hp * 100 <= target.effectiveMaxHp() * std::max(1, condition.min);
	} else if(type == "PLAYED_TYPE_THIS_TURN") {
		const auto playedType = cardTypeFromString(key);
		result = playedType.has_value() && engine_.isCardTypePlayedThisTurn(*playedType);
	} else if(type == "PLAYED_TAG_THIS_TURN") {
		result = engine_.isTagPlayedThisTurn(key);
	} else if(type == "TURN_AT_LEAST") {
		result = engine_.turnNumber() >= condition.min;
	} else if(type == "TARGET_STUNNED_OR_ROOTED" || type == "TARGET_CONTROLLED") {
		result = target.hasStatus(status::kStun) || target.hasStatus(status::kRoot) ||
			target.hasStatus(status::kSeal) || target.hasStatus(status::kConfuse) ||
			target.hasStatus(status::kGenjutsuConfuse);
	} else if(type == "CARD_HAS_TAG") {
		result = card != nullptr && card->hasTag(key);
	} else if(type == "CARD_TYPE") {
		result = card != nullptr && toString(card->type) == toUpper(key);
	} else if(type == "SUMMON_ACTIVE_TAG") {
		result = engine_.hasSummonWithTag(key);
	} else if(type == "SUMMON_ACTIVE_CLAN") {
		const auto clan = clanFromString(key);
		result = clan.has_value() && engine_.hasSummonWithClan(*clan);
	} else if(type == "HAND_HAS_TAG") {
		result = engine_.handHasTag(key);
	} else if(type == "HAND_HAS_TYPE") {
		const auto wantedType = cardTypeFromString(key);
		result = wantedType.has_value() && engine_.handHasType(*wantedType);
	} else if(type == "TARGET_BURN_OR_AMATERASU") {
		result = target.hasStatus(status::kBurn) || target.hasStatus(status::kAmaterasu);
	} else if(type == "FIELD_HAS_STATUS") {
		result = target.hasStatus(key) || source.hasStatus(key);
	} else if(type == "SELF_HP_BELOW_HALF_OR_OPEN_GATE") {
		result = source.hp * 2 < source.effectiveMaxHp() || source.hasStatus("OPEN_GATE");
	} else if(type == "ATTACKS_PLAYED_THIS_TURN") {
		result = engine_.attacksPlayedThisTurn() >= condition.min;
	} else if(type == "TOOLS_PLAYED_THIS_TURN") {
		result = engine_.isCardTypePlayedThisTurn(CardType::Tool);
	} else if(type == "ENEMY_ATTACKED_LAST_TURN") {
		result = engine_.enemyAttackedLastTurn();
	} else if(type == "LAST_ENEMY_SKILL") {
		result = !key.empty() && toUpper(engine_.lastEnemySkillId()) == toUpper(key);
	} else if(type == "LAST_PLAYED_CARD_ID") {
		result = !key.empty() && toUpper(engine_.lastPlayedCardId()) == toUpper(key);
	} else if(type == "FLAG") {
		result = engine_.flag(key) >= std::max(1, condition.min);
	} else if(type == "DISCARDED_CURSE") {
		result = engine_.flag("DISCARDED_CURSE") > 0;
	} else {
		throw std::runtime_error("unknown effect condition: " + condition.type);
	}

	if(condition.negate) {
		result = !result;
	}
	return result;
}

void EffectSystem::handleDealDamage(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	if(!target.alive()) {
		return;
	}
	int units = scaledUnits(effect, context.source, target);
	int damage = effect.amount + effect.perUnit * units;

	int hits = std::max(1, effect.hits);
	if(toUpper(effect.hitsScale) == "CLONES") {
		hits = std::max(1, effect.hits + context.source.clones);
	} else if(toUpper(effect.hitsScale) == "TARGET_STATUS") {
		hits = std::max(1, effect.hits + target.statuses.stacks(effect.scaleKey));
	}

	damage += engine_.outgoingDamageBonus(context.source, context.card);
	if(context.source.hasStatus("NEXT_ATTACK_MULT")) {
		damage = percentOf(damage, 100 + static_cast<int>(context.source.statuses.value("NEXT_ATTACK_MULT")));
		context.source.statuses.remove("NEXT_ATTACK_MULT");
	}
	if(context.source.hasStatus(status::kWeaken) || context.source.hasStatus(status::kFear)) {
		damage = percentOf(damage, 65);
	}
	if(target.hasStatus(status::kVulnerable)) {
		damage = percentOf(damage, 135);
	}
	if(context.card != nullptr && target.hasStatus("BIND") &&
		context.card->element == Element::Fire) {
		damage *= 2;
	}
	if(context.card != nullptr && engine_.gravitySpace() &&
		(context.card->type == CardType::Taijutsu || context.card->type == CardType::Tool)) {
		damage = std::max(1, damage / 2);
	}
	if(context.card != nullptr && target.hasStatus(status::kParalyze) &&
		context.source.statuses.value("PARALYZE_DAMAGE") > 0) {
		damage = percentOf(damage, 100 + static_cast<int>(context.source.statuses.value("PARALYZE_DAMAGE")));
	}
	if(damage <= 0) {
		return;
	}

	DamageOptions options;
	options.ignoreBlock = effect.ignoreBlock;
	options.guaranteedHit = effect.guaranteedHit;
	options.trueDamage = effect.trueDamage;
	options.bypassClones = effect.bypassClones;
	options.card = context.card;
	options.source = context.card != nullptr ? context.card->id : "EFFECT";
	if(context.source.hasStatus("NEXT_RASENGAN_BREAK") && context.card != nullptr &&
		context.card->name.find("螺旋丸") != std::string::npos) {
		options.ignoreBlock = true;
		options.trueDamage = false;
		context.source.statuses.remove("NEXT_RASENGAN_BREAK");
	}
	if(&context.source == &engine_.enemy()) {
		options.attackType = engine_.enemyAttackType();
		options.ranged = engine_.enemyAttackRanged();
		options.ultimate = engine_.enemyAttackUltimate();
		options.skillId = engine_.enemyAttackSkillId();
		options.source = "ENEMY_SKILL";
	}
	if(options.trueDamage) {
		options.ignoreBlock = true;
	}
	if(context.card != nullptr && (context.card->hasTag("HIRAISHIN") ||
		context.card->element == Element::SpaceTime || options.trueDamage)) {
		options.ignoreIntangibility = true;
	}
	const bool reflected = context.card != nullptr && engine_.shouldReflectPlayerCard(*context.card);
	// A Hiraishin card attacking a marked target is guaranteed to hit and cuts
	// through the target's block. This is the single engine-level rule shared
	// by every [HIRAISHIN] card instead of being duplicated per card.
	if(context.card != nullptr && context.card->hasTag("HIRAISHIN") &&
		target.hasStatus(status::kHiraishinMark)) {
		options.guaranteedHit = true;
		options.ignoreBlock = true;
	}

	for(int hit = 0; hit < hits; ++hit) {
		Combatant& hitTarget = reflected ? engine_.player() : target;
		if(!hitTarget.alive()) {
			break;
		}
		if(reflected) {
			options.ignoreBlock = true;
		}
		engine_.dealDamage(context.source, hitTarget, damage, options);
	}
	if(reflected) {
		engine_.log("SHINRA_REFLECT " + std::to_string(damage) + " damage returned to player");
	}
}

void EffectSystem::handleDamageSelf(EffectContext& context, const Effect& effect) {
	DamageOptions options;
	options.trueDamage = true;
	options.ignoreBlock = true;
	options.bypassClones = true;
	options.source = "SELF_DAMAGE";
	engine_.dealDamage(context.source, context.source, effect.amount, options);
}

void EffectSystem::handleLoseHp(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	target.hp = std::max(0, target.hp - effect.amount);
	DamageResult result;
	engine_.handleLethal(target, result);
}

void EffectSystem::handleSetHp(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	target.hp = std::clamp(effect.amount, 0, target.effectiveMaxHp());
}

void EffectSystem::handleHeal(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	const int amount = effect.amount + (effect.perUnit != 0 ? effect.perUnit * scaledUnits(effect, context.source, target) : 0);
	engine_.heal(target, amount);
}

void EffectSystem::handleHealPercent(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	engine_.heal(target, percentOf(target.effectiveMaxHp(), effect.amount));
}

void EffectSystem::handleGainBlock(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	const int amount = effect.amount + (effect.perUnit != 0 ? effect.perUnit * scaledUnits(effect, context.source, target) : 0);
	engine_.gainBlock(target, amount);
}

void EffectSystem::handleGainBlockPercent(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	engine_.gainBlock(target, percentOf(target.effectiveMaxHp(), effect.amount));
}

void EffectSystem::handleGainMaxHp(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	if(effect.amount <= 0) {
		return;
	}
	target.baseMaxHp += effect.amount;
	engine_.heal(target, effect.amount);
	engine_.log("MAX_HP " + target.name + " +" + std::to_string(effect.amount) + " total=" +
		std::to_string(target.effectiveMaxHp()));
}

void EffectSystem::handleGainChakra(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	engine_.gainChakra(target, effect.amount);
}

void EffectSystem::handleGainMaxChakra(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	target.maxChakra += effect.amount;
}

void EffectSystem::handleLoseChakra(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	target.chakra = std::max(0, target.chakra - effect.amount);
}

void EffectSystem::handleDraw(EffectContext& context, const Effect& effect) {
	(void)context;
	engine_.drawCards(effect.amount);
}

void EffectSystem::handleDiscard(EffectContext& context, const Effect& effect) {
	(void)context;
	engine_.discardRandom(effect.amount, toUpper(effect.flag) == "PREFER_CURSE");
}

void EffectSystem::handleAddStatus(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	const std::string key = statusKey(effect);
	if(key.empty()) {
		return;
	}
	int stacks = std::max(1, effect.stacks);
	if((key == status::kBurn || key == status::kAmaterasu) && &target != &context.source) {
		stacks += static_cast<int>(context.source.statuses.value("BURN_BONUS"));
	}
	const bool debuff = effect.debuff || BuffSystem::isNegative(key);
	if(debuff && &target == &engine_.player() && &context.source == &engine_.enemy() &&
		target.hasStatus("GUARD")) {
		target.statuses.remove("GUARD");
		engine_.log("GUARD_IMMUNE " + target.name + " status=" + key);
		return;
	}
	engine_.addStatus(target, key, stacks, effect.duration, static_cast<double>(effect.value), debuff,
		effect.ignoreImmunity);
	if(key == "FROST" || key == "FROSTBITE") {
		engine_.addStatus(target, status::kSpeed, 1, effect.duration, -4.0, true);
	}
}

void EffectSystem::handleRemoveStatus(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	const std::string key = statusKey(effect);
	if(!key.empty()) {
		engine_.removeStatus(target, key);
	}
}

void EffectSystem::handleRemoveNegative(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	if(effect.amount > 0) {
		const int removed = BuffSystem::removeNegative(target, effect.amount);
		engine_.log("CLEANSE " + target.name + " removed=" + std::to_string(removed));
	} else {
		BuffSystem::clearNegative(target);
	}
}

void EffectSystem::handleClearControl(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	BuffSystem::clearControl(target);
}

void EffectSystem::handleConsumeStatus(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	const std::string key = statusKey(effect);
	const int maxStacks = effect.maxUnits > 0 ? effect.maxUnits : std::max(1, effect.stacks);
	engine_.consumeStatus(target, key, maxStacks);
}

void EffectSystem::handleAmplifyStatus(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	const std::string key = statusKey(effect);
	const int current = target.statuses.stacks(key);
	if(current <= 0 || effect.amount == 0) {
		return;
	}
	const int extra = std::max(1, current * effect.amount / 100);
	const int duration = target.statuses.duration(key);
	target.statuses.add(key, extra, duration, 0.0, true);
	engine_.log("STATUS_AMPLIFY " + target.name + " " + key + " +" + std::to_string(extra));
}

void EffectSystem::handleDispel(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	engine_.dispel(target, effect.amount > 0);
}

void EffectSystem::handleLoseBlock(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	target.block = std::max(0, target.block - std::max(0, effect.amount));
}

void EffectSystem::handleSummonClone(EffectContext& context, const Effect& effect) {
	context.source.addClones(std::max(1, effect.amount));
}

void EffectSystem::handleRaiseCloneCap(EffectContext& context, const Effect& effect) {
	context.source.raiseCloneCap(std::max(1, effect.amount));
}

void EffectSystem::handleConsumeClones(EffectContext& context, const Effect& effect) {
	const int requested = effect.amount <= 0 ? context.source.clones : effect.amount;
	const int removed = context.source.removeClones(requested);
	if(removed <= 0) {
		return;
	}
	const int chakra = effect.chakra != 0 ? effect.chakra : effect.value;
	if(chakra > 0) {
		engine_.gainChakra(context.source, chakra * removed);
	}
	if(effect.heal > 0) {
		engine_.heal(context.source, effect.heal * removed);
	}
}

void EffectSystem::handleRemoveClones(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	const int removed = target.removeClones(effect.amount <= 0 ? target.clones : effect.amount);
	engine_.log("CLONES_REMOVED " + target.name + " " + std::to_string(removed));
}

void EffectSystem::handleGainNature(EffectContext& context, const Effect& effect) {
	context.source.addNatureEnergy(effect.amount);
	if(context.source.natureEnergy >= 100) {
		engine_.addStatus(context.source, status::kSageMode, 1, 0, 0.0, false);
	}
}

void EffectSystem::handleGainBijuu(EffectContext& context, const Effect& effect) {
	context.source.addBijuuRage(effect.amount);
}

void EffectSystem::handleAddBlindness(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	engine_.addBlindness(target, std::max(1, effect.amount));
}

void EffectSystem::handleClearBlindness(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	BuffSystem::clearBlindness(target);
}

void EffectSystem::handleAddLostEye(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	engine_.addLostEye(target, std::max(1, effect.amount));
}

void EffectSystem::handleClearLostEyes(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	engine_.clearLostEyes(target);
}

void EffectSystem::handleEnableEternal(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	(void)effect;
	engine_.enableEternalMangekyo(target);
}

void EffectSystem::handleSetIzanagi(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	engine_.setIzanagi(target, std::max(1, effect.duration));
}

void EffectSystem::handleAddCard(EffectContext& context, const Effect& effect) {
	(void)context;
	if(!effect.cardId.empty()) {
		engine_.addCardToHand(effect.cardId, effect.costOverride, effect.temporary,
			effect.costDelta, effect.exhaust);
	}
}

void EffectSystem::handleReturnFromDiscard(EffectContext& context, const Effect& effect) {
	(void)context;
	const std::string key = effect.cardId.empty() ? effect.key : effect.cardId;
	engine_.returnFromDiscard(key, toUpper(effect.flag) == "TAG");
}

void EffectSystem::handleCopyLastCard(EffectContext& context, const Effect& effect) {
	(void)context;
	(void)effect;
	engine_.copyLastPlayedCard();
}

void EffectSystem::handleCopyLastEnemySkill(EffectContext& context, const Effect& effect) {
	(void)context;
	(void)effect;
	engine_.copyLastEnemySkill();
}

void EffectSystem::handleSearchDeck(EffectContext& context, const Effect& effect) {
	(void)context;
	const std::string tag = effect.key.empty() ? effect.status : effect.key;
	engine_.searchDeck(tag, std::max(1, effect.amount), effect.value);
}

void EffectSystem::handleAddCurse(EffectContext& context, const Effect& effect) {
	(void)context;
	engine_.addCurseToDraw(effect.cardId, std::max(1, effect.amount));
}

void EffectSystem::handleZeroCostNext(EffectContext& context, const Effect& effect) {
	(void)context;
	(void)effect;
	engine_.setNextCardFree(true);
}

void EffectSystem::handleSetFlag(EffectContext& context, const Effect& effect) {
	(void)context;
	if(!effect.flag.empty()) {
		engine_.setFlag(effect.flag, effect.amount);
	}
}

void EffectSystem::handleSummon(EffectContext& context, const Effect& effect) {
	(void)context;
	const CardDefinition* card = engine_.cardDatabase().find(effect.cardId);
	if(card != nullptr) {
		engine_.summonFromCard(*card);
	}
}

void EffectSystem::handleDetonateStatus(EffectContext& context, const Effect& effect) {
	Combatant& target = resolveTarget(effect.target, context.source, context.target);
	const std::string key = statusKey(effect);
	const int available = target.statuses.stacks(key);
	if(available <= 0) {
		return;
	}
	const int maxStacks = effect.maxUnits > 0 ? effect.maxUnits : available;
	const int consumed = target.statuses.consume(key, maxStacks);
	if(consumed <= 0) {
		return;
	}
	const int damage = effect.amount + effect.perUnit * consumed;
	DamageOptions options;
	options.source = "DETONATE_" + key;
	options.ignoreBlock = effect.ignoreBlock;
	options.trueDamage = effect.trueDamage;
	engine_.dealDamage(context.source, target, damage, options);
}

void EffectSystem::handleNoOp(EffectContext& context, const Effect& effect) {
	(void)context;
	(void)effect;
}

} // namespace naruto
