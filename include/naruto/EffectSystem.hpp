#pragma once

#include "naruto/Card.hpp"
#include "naruto/Entity.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace naruto {

class BattleEngine;

struct EffectContext {
	Combatant& source;
	Combatant& target;
	const CardDefinition* card = nullptr;
	const Effect* effect = nullptr;
	bool upgraded = false;
	int effectIndex = 0;
};

// Declarative effect interpreter. Card JSON selects an action by string; this
// class dispatches it to a registered handler. There is deliberately no
// "if(card.id == ...)" anywhere in the execution path.
class EffectSystem {
public:
	explicit EffectSystem(BattleEngine& engine);

	void execute(const std::vector<Effect>& effects, Combatant& source, Combatant& target, const CardDefinition* card,
		bool upgraded = false);
	void executeOne(EffectContext& context, const Effect& effect);

	bool checkCondition(const Condition& condition, const Combatant& source, const Combatant& target,
		const CardDefinition* card = nullptr) const;
	bool checkConditions(const std::vector<Condition>& conditions, const Combatant& source, const Combatant& target,
		const CardDefinition* card = nullptr, bool requireAny = false) const;

	static bool isKnownAction(const std::string& action);
	static const std::vector<std::string>& knownActions();

private:
	using Handler = void (EffectSystem::*)(EffectContext&, const Effect&);

	BattleEngine& engine_;
	std::unordered_map<std::string, Handler> handlers_;

	void registerHandlers();
	Combatant& resolveTarget(const std::string& target, Combatant& source, Combatant& fallback);
	int scaledUnits(const Effect& effect, Combatant& source, Combatant& target);

	void handleDealDamage(EffectContext& context, const Effect& effect);
	void handleDamageSelf(EffectContext& context, const Effect& effect);
	void handleLoseHp(EffectContext& context, const Effect& effect);
	void handleSetHp(EffectContext& context, const Effect& effect);
	void handleHeal(EffectContext& context, const Effect& effect);
	void handleHealPercent(EffectContext& context, const Effect& effect);
	void handleGainBlock(EffectContext& context, const Effect& effect);
	void handleGainBlockPercent(EffectContext& context, const Effect& effect);
	void handleGainMaxHp(EffectContext& context, const Effect& effect);
	void handleGainChakra(EffectContext& context, const Effect& effect);
	void handleGainMaxChakra(EffectContext& context, const Effect& effect);
	void handleLoseChakra(EffectContext& context, const Effect& effect);
	void handleDraw(EffectContext& context, const Effect& effect);
	void handleDiscard(EffectContext& context, const Effect& effect);
	void handleAddStatus(EffectContext& context, const Effect& effect);
	void handleRemoveStatus(EffectContext& context, const Effect& effect);
	void handleRemoveNegative(EffectContext& context, const Effect& effect);
	void handleClearControl(EffectContext& context, const Effect& effect);
	void handleConsumeStatus(EffectContext& context, const Effect& effect);
	void handleAmplifyStatus(EffectContext& context, const Effect& effect);
	void handleDispel(EffectContext& context, const Effect& effect);
	void handleLoseBlock(EffectContext& context, const Effect& effect);
	void handleSummonClone(EffectContext& context, const Effect& effect);
	void handleRaiseCloneCap(EffectContext& context, const Effect& effect);
	void handleConsumeClones(EffectContext& context, const Effect& effect);
	void handleRemoveClones(EffectContext& context, const Effect& effect);
	void handleGainNature(EffectContext& context, const Effect& effect);
	void handleGainBijuu(EffectContext& context, const Effect& effect);
	void handleAddBlindness(EffectContext& context, const Effect& effect);
	void handleClearBlindness(EffectContext& context, const Effect& effect);
	void handleAddLostEye(EffectContext& context, const Effect& effect);
	void handleClearLostEyes(EffectContext& context, const Effect& effect);
	void handleEnableEternal(EffectContext& context, const Effect& effect);
	void handleSetIzanagi(EffectContext& context, const Effect& effect);
	void handleAddCard(EffectContext& context, const Effect& effect);
	void handleReturnFromDiscard(EffectContext& context, const Effect& effect);
	void handleCopyLastCard(EffectContext& context, const Effect& effect);
	void handleCopyLastEnemySkill(EffectContext& context, const Effect& effect);
	void handleSearchDeck(EffectContext& context, const Effect& effect);
	void handleAddCurse(EffectContext& context, const Effect& effect);
	void handleZeroCostNext(EffectContext& context, const Effect& effect);
	void handleSetFlag(EffectContext& context, const Effect& effect);
	void handleSummon(EffectContext& context, const Effect& effect);
	void handleDetonateStatus(EffectContext& context, const Effect& effect);
	void handleNoOp(EffectContext& context, const Effect& effect);
};

} // namespace naruto
