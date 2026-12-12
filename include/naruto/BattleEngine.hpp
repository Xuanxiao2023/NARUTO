#pragma once

#include "naruto/Card.hpp"
#include "naruto/EffectSystem.hpp"
#include "naruto/Entity.hpp"
#include "naruto/SummonSystem.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace naruto {

class EnemyAI;
struct EnemyDefinition;

struct BattleSetup {
	std::string playerName = "Player";
	int playerMaxHp = 100;
	int playerHp = 0; // 0 means "start at playerMaxHp"
	int playerTaiAtk = 10;
	int playerNinAtk = 10;
	int playerStartingChakra = 3;
	int playerMaxChakra = 10;
	int playerLostEyes = 0;
	int playerSpeedBonus = 0;
	int retainChakraCap = 0;
	std::map<std::string, int> cardCostDeltas;

	std::string enemyName = "Enemy";
	std::string enemyId;
	int enemyMaxHp = 100;
	int enemyTaiAtk = 10;
	int enemyNinAtk = 10;

	// A simple deterministic enemy phase. Set to 0 to inspect a pure player
	// turn in tests; the production campaign layer supplies richer intents.
	int enemyAttackDamage = 0;
	int enemyAttackHits = 1;
	bool enemyAttackGuaranteed = false;
	bool enemyAttackIgnoresBlock = false;

	int openingHand = 5;
	int drawPerTurn = 5;
	int chakraPerTurn = 3;
	int handLimit = 10;
	int summonSlots = 1;
	bool summonMaster = false;

	std::vector<std::string> deck;
	std::vector<std::string> scrolls;
	std::uint32_t seed = 0x4E415255u;
};

struct HandCard {
	std::string cardId;
	int costOverride = -1;
	bool temporary = false;
	std::string instanceId;
	int costDelta = 0;
	bool exhaustOverride = false;
	std::string displayName;
};

struct DamageOptions {
	bool ignoreBlock = false;
	bool guaranteedHit = false;
	bool trueDamage = false;
	bool bypassClones = false;
	bool fromEnemy = false;
	bool triggerOnHit = true;
	// Obito/Kamui and similar boss rules can only be bypassed by space-time,
	// Hiraishin or explicitly unavoidable effects.
	bool ignoreIntangibility = false;
	const CardDefinition* card = nullptr;
	std::string source;
	std::string attackType = "NONE";
	bool ranged = false;
	bool ultimate = false;
	std::string skillId;
};

struct DamageResult {
	int requested = 0;
	int blocked = 0;
	int absorbedBySummon = 0;
	int absorbedByClone = 0;
	int hpLoss = 0;
	int clonesConsumed = 0;
	bool dodged = false;
	bool revived = false;
	bool lethal = false;
};

struct PlayResult {
	bool ok = false;
	std::string error;
	std::string cardId;
	std::string instanceId;
	int costPaid = 0;
	int damage = 0;
	bool victory = false;
};

struct EndTurnResult {
	bool ok = false;
	int cloneVolleyDamage = 0;
	int enemyDamage = 0;
	bool victory = false;
	bool defeat = false;
};

class BattleEngine {
public:
	explicit BattleEngine(CardDatabase database);
	BattleEngine(CardDatabase database, BattleSetup setup);
	virtual ~BattleEngine();

	void start(BattleSetup setup);
	void attachEnemy(std::shared_ptr<const EnemyDefinition> enemy);
	EnemyAI* enemyAI() { return enemyAI_.get(); }
	const EnemyAI* enemyAI() const { return enemyAI_.get(); }
	bool shouldReflectPlayerCard(const CardDefinition& card) const;
	void setCardCostPenalty(int penalty) { cardCostPenalty_ = std::max(0, penalty); }
	int cardCostPenalty() const { return cardCostPenalty_; }
	int retainChakraCap() const { return setup_.retainChakraCap; }
	int retainedChakra() const { return retainedChakra_; }
	void setGravitySpace(bool value) { gravitySpace_ = value; }
	bool gravitySpace() const { return gravitySpace_; }

	const CardDatabase& cardDatabase() const { return cards_; }
	CardDatabase& cardDatabase() { return cards_; }

	Combatant& player() { return player_; }
	const Combatant& player() const { return player_; }
	Combatant& enemy() { return enemy_; }
	const Combatant& enemy() const { return enemy_; }

	Phase phase() const { return phase_; }
	int turnNumber() const { return turnNumber_; }
	bool isPlayerTurn() const { return phase_ == Phase::PlayerTurn; }
	bool isBattleOver() const { return phase_ == Phase::Victory || phase_ == Phase::Defeat; }

	const std::vector<HandCard>& hand() const { return hand_; }
	const std::vector<HandCard>& drawPile() const { return drawPile_; }
	const std::vector<HandCard>& discardPile() const { return discardPile_; }
	const std::vector<HandCard>& exhaustPile() const { return exhaustPile_; }
	std::vector<std::string> handCardIds() const;
	int handCardCost(std::size_t index) const;
	bool isHandCardPlayable(std::size_t index) const;

	SummonSystem& summons() { return summons_; }
	const SummonSystem& summons() const { return summons_; }

	const std::vector<std::string>& scrollSlots() const { return scrollSlots_; }
	bool equipScroll(const std::string& cardId);
	int scrollCooldown(const std::string& cardId) const;
	bool useScroll(const std::string& cardId);

	bool addCardToHand(const std::string& cardId, int costOverride = -1, bool temporary = false,
		int costDelta = 0, bool exhaustOverride = false, const std::string& displayName = "");
	bool removeCardFromHand(const std::string& cardId, bool toDiscard = true);
	bool hasCardInHand(const std::string& cardId) const;

	int effectiveCost(const CardDefinition& card, const Combatant& target, int baseOverride = -1,
		int costDelta = 0) const;
	bool canPlay(const std::string& cardId, const std::string& target = "ENEMY") const;
	bool canPlayAt(std::size_t index, const std::string& target = "ENEMY") const;
	PlayResult playCard(const std::string& cardId, const std::string& target = "ENEMY", bool upgraded = false);
	PlayResult playCardAt(std::size_t index, const std::string& target = "ENEMY", bool upgraded = false);
	PlayResult playCardByInstance(const std::string& instanceId, const std::string& target = "ENEMY",
		bool upgraded = false);

	// Ends the player phase, resolves shadow-clone volley, summons, statuses,
	// the configured enemy attack, then starts the next player turn.
	EndTurnResult endTurn();

	// Direct, testable enemy strike. Applies block first, then one shadow clone
	// per still-unblocked hit (multi-hit attacks consume clones per hit).
	DamageResult enemyAttack(int amount, int hits = 1, bool guaranteed = false, bool ignoreBlock = false);

	DamageResult dealDamage(Combatant& source, Combatant& target, int amount, const DamageOptions& options = {});
	void heal(Combatant& target, int amount);
	void gainBlock(Combatant& target, int amount);
	void gainChakra(Combatant& target, int amount);
	bool addStatus(Combatant& target, const std::string& key, int stacks, int duration = 0, double value = 0.0,
		bool debuff = true, bool ignoreImmunity = false);
	bool removeStatus(Combatant& target, const std::string& key);
	bool consumeStatus(Combatant& target, const std::string& key, int maxStacks);
	bool dispel(Combatant& target, bool includeBlock);
	void enableEternalMangekyo(Combatant& target);
	void setIzanagi(Combatant& target, int turns);
	void addBlindness(Combatant& target, int stacks);
	void addLostEye(Combatant& target, int amount = 1);
	void clearLostEyes(Combatant& target);
	bool isEyeLockedCard(const CardDefinition& card) const;
	void beginEnemyAttackContext(const std::string& attackType, bool ranged, bool ultimate, const std::string& skillId);
	void endEnemyAttackContext();
	const std::string& enemyAttackType() const { return enemyAttackType_; }
	bool enemyAttackRanged() const { return enemyAttackRanged_; }
	bool enemyAttackUltimate() const { return enemyAttackUltimate_; }
	const std::string& enemyAttackSkillId() const { return enemyAttackSkillId_; }
	int attacksPlayedThisTurn() const { return attacksPlayedThisTurn_; }
	bool enemyAttackedLastTurn() const { return enemyAttackedLastTurn_; }
	const std::string& lastPlayedCardId() const { return lastPlayedCardId_; }
	const std::string& lastEnemySkillId() const { return lastEnemySkillId_; }

	int drawCards(int amount);
	int handSize() const { return static_cast<int>(hand_.size()); }
	void log(const std::string& message);
	const std::vector<std::string>& eventLog() const { return eventLog_; }
	void clearLog() { eventLog_.clear(); }

	// Hooks used by the declarative effect interpreter.
	bool summonFromCard(const CardDefinition& card);
	bool hasSummonWithTag(const std::string& tag) const;
	bool hasSummonWithClan(Clan clan) const;
	int summonCount() const { return summons_.size(); }
	bool returnFromDiscard(const std::string& cardIdOrTag, bool byTag = false);
	bool copyLastPlayedCard();
	bool copyLastEnemySkill();
	bool searchDeck(const std::string& tag, int count, int costDelta);
	int discardRandom(int amount, bool preferCurse = false);
	bool addCurseToDraw(const std::string& cardId, int count = 1);
	void setNextCardFree(bool value = true);
	void setFlag(const std::string& key, int value = 1);
	int flag(const std::string& key) const;
	bool isCardTypePlayedThisTurn(CardType type) const;
	bool isTagPlayedThisTurn(const std::string& tag) const;
	bool dodgedThisTurn() const { return dodgedThisTurn_; }
	bool handHasTag(const std::string& tag) const;
	bool handHasType(CardType type) const;

	friend class EffectSystem;

private:
	friend class EnemyAI;

	CardDatabase cards_;
	BattleSetup setup_;
	std::shared_ptr<const EnemyDefinition> enemyDefinition_;
	std::unique_ptr<EnemyAI> enemyAI_;
	int cardCostPenalty_ = 0;
	bool gravitySpace_ = false;
	Combatant player_;
	Combatant enemy_;
	Phase phase_ = Phase::NotStarted;
	int turnNumber_ = 0;
	std::mt19937 rng_;

	std::vector<HandCard> drawPile_;
	std::vector<HandCard> discardPile_;
	std::vector<HandCard> exhaustPile_;
	std::vector<HandCard> hand_;
	long long nextInstanceSerial_ = 1;

	SummonSystem summons_{1};
	std::vector<std::string> scrollSlots_;
	std::map<std::string, int> scrollCooldowns_;
	std::set<std::string> usedOnceScrolls_;

	EffectSystem effects_;

	std::vector<std::string> eventLog_;
	std::string lastPlayedCardId_;
	std::string currentCardId_;
	bool cardInProgress_ = false;
	bool nextCardFree_ = false;
	bool ultimateDiscountUsed_ = false;
	int nextTurnChakraBonus_ = 0;
	int retainedChakra_ = 0;

	std::set<std::string> playedTypesThisTurn_;
	std::set<std::string> playedTagsThisTurn_;
	bool dodgedThisTurn_ = false;
	bool enemyAttackedLastTurn_ = false;
	int cardsPlayedThisTurn_ = 0;
	int attacksPlayedThisTurn_ = 0;
	int damageDealtThisTurn_ = 0;
	std::string lastEnemySkillId_;
	std::string enemyAttackType_ = "NONE";
	bool enemyAttackRanged_ = false;
	bool enemyAttackUltimate_ = false;
	std::string enemyAttackSkillId_;

	std::map<std::string, int> flags_;

	void resetBattleState();
	void beginPlayerTurn();
	void applyTurnStartEffects(Combatant& target, bool playerTurn);
	void applyDamageOverTime(Combatant& target);
	void tickEnemyDamageOverTime();
	void tickScrollCooldowns();
	void discardHand();
	void shuffleDiscardIntoDraw();
	void validateDeck(const std::vector<std::string>& deck) const;
	HandCard makeInstance(const std::string& cardId, int costOverride = -1, bool temporary = false,
		int costDelta = 0, bool exhaustOverride = false, const std::string& displayName = "");
	void applyCostRuleConsumptions(const CardDefinition& card, Combatant& target);
	void resolveTaijutsuCombo(const CardDefinition& card, int clonesBefore);
	void finishCard(const CardDefinition& card, const HandCard& instance);
	void handleLethal(Combatant& target, DamageResult& result);
	int outgoingDamageBonus(const Combatant& source, const CardDefinition* card) const;
};

} // namespace naruto
