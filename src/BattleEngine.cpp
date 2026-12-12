#include "naruto/BattleEngine.hpp"

#include "naruto/EnemyAI.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace naruto {

namespace {

void mergeDamage(DamageResult& total, const DamageResult& part) {
	total.requested += part.requested;
	total.blocked += part.blocked;
	total.absorbedBySummon += part.absorbedBySummon;
	total.absorbedByClone += part.absorbedByClone;
	total.hpLoss += part.hpLoss;
	total.clonesConsumed += part.clonesConsumed;
	total.dodged = total.dodged || part.dodged;
	total.revived = total.revived || part.revived;
	total.lethal = total.lethal || part.lethal;
}

bool isSelfTargetName(const std::string& target) {
	return target == "SELF" || target == "SOURCE" || target == "PLAYER";
}

} // namespace

BattleEngine::BattleEngine(CardDatabase database) : cards_(std::move(database)), effects_(*this) {}

BattleEngine::~BattleEngine() = default;

BattleEngine::BattleEngine(CardDatabase database, BattleSetup setup)
	: cards_(std::move(database)), setup_(std::move(setup)), effects_(*this) {
	start(setup_);
}

void BattleEngine::resetBattleState() {
	phase_ = Phase::NotStarted;
	turnNumber_ = 0;
	drawPile_.clear();
	discardPile_.clear();
	exhaustPile_.clear();
	hand_.clear();
	nextInstanceSerial_ = 1;
	scrollSlots_.clear();
	scrollCooldowns_.clear();
	usedOnceScrolls_.clear();
	eventLog_.clear();
	lastPlayedCardId_.clear();
	currentCardId_.clear();
	cardInProgress_ = false;
	enemyAI_.reset();
	cardCostPenalty_ = 0;
	gravitySpace_ = false;
	nextCardFree_ = false;
	ultimateDiscountUsed_ = false;
	nextTurnChakraBonus_ = 0;
	retainedChakra_ = 0;
	dodgedThisTurn_ = false;
	playedTypesThisTurn_.clear();
	playedTagsThisTurn_.clear();
	cardsPlayedThisTurn_ = 0;
	attacksPlayedThisTurn_ = 0;
	damageDealtThisTurn_ = 0;
	enemyAttackedLastTurn_ = false;
	lastEnemySkillId_.clear();
	enemyAttackType_ = "NONE";
	enemyAttackRanged_ = false;
	enemyAttackUltimate_ = false;
	enemyAttackSkillId_.clear();
	flags_.clear();
}

HandCard BattleEngine::makeInstance(const std::string& cardId, int costOverride, bool temporary,
	int costDelta, bool exhaustOverride, const std::string& displayName) {
	const CardDefinition* card = cards_.find(cardId);
	HandCard instance;
	instance.cardId = card != nullptr ? card->id : toUpper(cardId);
	instance.instanceId = "I" + std::to_string(nextInstanceSerial_++);
	instance.costOverride = costOverride;
	instance.costDelta = costDelta;
	instance.temporary = temporary;
	instance.exhaustOverride = exhaustOverride;
	if(!displayName.empty()) {
		instance.displayName = displayName;
	} else if(card != nullptr) {
		instance.displayName = temporary ? card->name + "(临时)" : card->name;
	}
	return instance;
}

void BattleEngine::start(BattleSetup setup) {
	resetBattleState();
	setup_ = std::move(setup);
	if(setup_.deck.empty()) {
		throw std::runtime_error("battle deck must not be empty");
	}
	validateDeck(setup_.deck);

	player_ = Combatant{};
	player_.name = setup_.playerName;
	player_.playerControlled = true;
	player_.baseMaxHp = std::max(1, setup_.playerMaxHp);
	player_.hp = setup_.playerHp > 0 ? std::clamp(setup_.playerHp, 1, player_.baseMaxHp) : player_.baseMaxHp;
	player_.maxChakra = std::max(1, setup_.playerMaxChakra);
	player_.chakra = std::clamp(setup_.playerStartingChakra, 0, player_.maxChakra);
	player_.taiAtk = std::max(0, setup_.playerTaiAtk);
	player_.ninAtk = std::max(0, setup_.playerNinAtk);
	player_.lostEyes = std::clamp(setup_.playerLostEyes, 0, 2);
	player_.speed += setup_.playerSpeedBonus;
	player_.cloneCap = 5;
	player_.cloneCapBonus = 0;

	enemy_ = Combatant{};
	enemy_.name = setup_.enemyName;
	enemy_.playerControlled = false;
	enemy_.baseMaxHp = std::max(1, setup_.enemyMaxHp);
	enemy_.hp = enemy_.baseMaxHp;
	enemy_.taiAtk = std::max(0, setup_.enemyTaiAtk);
	enemy_.ninAtk = std::max(0, setup_.enemyNinAtk);

	if(enemyDefinition_) {
		enemy_.name = enemyDefinition_->name;
		enemy_.baseMaxHp = enemyDefinition_->stages.empty() ? enemyDefinition_->hp
			: enemyDefinition_->stages.front().hp;
		enemy_.hp = enemy_.baseMaxHp;
		enemy_.block = enemyDefinition_->block;
		enemy_.speed = enemyDefinition_->speed;
		enemy_.dodgeChance = enemyDefinition_->dodge / 100.0;
	}
	enemyAI_ = enemyDefinition_ ? std::make_unique<EnemyAI>(*enemyDefinition_, setup_.seed) : nullptr;

	summons_ = SummonSystem(setup_.summonMaster ? 2 : std::max(1, setup_.summonSlots));
	drawPile_.clear();
	for(const std::string& cardId : setup_.deck) {
		drawPile_.push_back(makeInstance(cardId));
	}
	std::mt19937 shuffleRng(setup_.seed);
	std::shuffle(drawPile_.begin(), drawPile_.end(), shuffleRng);
	rng_.seed(setup_.seed + 0x9E3779B9u);

	turnNumber_ = 1;
	phase_ = Phase::PlayerTurn;
	if(enemyAI_) {
		enemyAI_->reset(*this);
	}
	for(const std::string& scrollId : setup_.scrolls) {
		if(!equipScroll(scrollId)) {
			throw std::runtime_error("invalid or duplicate scroll in setup: " + scrollId);
		}
	}
	drawCards(setup_.openingHand);
	log("BATTLE_START player=" + player_.name + " enemy=" + enemy_.name + " turn=1");
}

void BattleEngine::attachEnemy(std::shared_ptr<const EnemyDefinition> enemy) {
	enemyDefinition_ = std::move(enemy);
	if(phase_ != Phase::NotStarted && enemyDefinition_) {
		enemy_.name = enemyDefinition_->name;
		enemy_.baseMaxHp = enemyDefinition_->stages.empty() ? enemyDefinition_->hp
			: enemyDefinition_->stages.front().hp;
		enemy_.hp = enemy_.baseMaxHp;
		enemy_.block = enemyDefinition_->block;
		enemy_.speed = enemyDefinition_->speed;
		enemy_.dodgeChance = enemyDefinition_->dodge / 100.0;
		enemyAI_ = std::make_unique<EnemyAI>(*enemyDefinition_, setup_.seed);
		enemyAI_->reset(*this);
	}
}

bool BattleEngine::shouldReflectPlayerCard(const CardDefinition& card) const {
	return enemyAI_ != nullptr && enemyAI_->shouldReflect(*this, card);
}

void BattleEngine::validateDeck(const std::vector<std::string>& deck) const {
	for(const std::string& id : deck) {
		if(cards_.find(id) == nullptr) {
			throw std::runtime_error("deck contains unknown card: " + id);
		}
	}
}

void BattleEngine::log(const std::string& message) {
	eventLog_.push_back(message);
	if(eventLog_.size() > 4000) {
		eventLog_.erase(eventLog_.begin(), eventLog_.begin() + 1000);
	}
}

void BattleEngine::shuffleDiscardIntoDraw() {
	if(discardPile_.empty()) {
		return;
	}
	drawPile_.insert(drawPile_.end(), discardPile_.begin(), discardPile_.end());
	discardPile_.clear();
	std::shuffle(drawPile_.begin(), drawPile_.end(), rng_);
	log("DECK_RESHUFFLED count=" + std::to_string(drawPile_.size()));
}

int BattleEngine::drawCards(int amount) {
	int drawn = 0;
	for(int i = 0; i < amount; ++i) {
		if(static_cast<int>(hand_.size()) >= setup_.handLimit) {
			log("HAND_FULL discarded_draw");
			break;
		}
		if(drawPile_.empty()) {
			shuffleDiscardIntoDraw();
		}
		if(drawPile_.empty()) {
			break;
		}
		HandCard drawnInstance = drawPile_.back();
		drawPile_.pop_back();
		hand_.push_back(std::move(drawnInstance));
		const CardDefinition* drawnCard = cards_.find(hand_.back().cardId);
		if(drawnCard != nullptr && !drawnCard->onDraw.empty()) {
			log("ON_DRAW " + hand_.back().cardId);
			effects_.execute(drawnCard->onDraw, player_, enemy_, drawnCard);
		}
		++drawn;
	}
	return drawn;
}

int BattleEngine::discardRandom(int amount, bool preferCurse) {
	int discarded = 0;
	setFlag("DISCARDED_CURSE", 0);
	for(int i = 0; i < amount && !hand_.empty(); ++i) {
		std::size_t index = hand_.size();
		if(preferCurse) {
			for(std::size_t j = 0; j < hand_.size(); ++j) {
				const CardDefinition* candidate = cards_.find(hand_[j].cardId);
				if(candidate != nullptr && (candidate->hasTag("CURSE") || candidate->hasTag("NEGATIVE"))) {
					index = j;
					break;
				}
			}
		}
		if(index == hand_.size()) {
			std::uniform_int_distribution<std::size_t> pick(0, hand_.size() - 1);
			index = pick(rng_);
		}
		const CardDefinition* discardedCard = cards_.find(hand_[index].cardId);
		if(discardedCard != nullptr && (discardedCard->hasTag("CURSE") || discardedCard->hasTag("NEGATIVE"))) {
			setFlag("DISCARDED_CURSE", 1);
		}
		discardPile_.push_back(hand_[index]);
		hand_.erase(hand_.begin() + static_cast<std::ptrdiff_t>(index));
		++discarded;
	}
	return discarded;
}

void BattleEngine::discardHand() {
	for(const HandCard& card : hand_) {
		if(!card.temporary) {
			discardPile_.push_back(card);
		}
	}
	hand_.clear();
}

std::vector<std::string> BattleEngine::handCardIds() const {
	std::vector<std::string> result;
	result.reserve(hand_.size());
	for(const HandCard& card : hand_) {
		result.push_back(card.cardId);
	}
	return result;
}

bool BattleEngine::addCardToHand(const std::string& cardId, int costOverride, bool temporary,
	int costDelta, bool exhaustOverride, const std::string& displayName) {
	const CardDefinition* card = cards_.find(cardId);
	if(card == nullptr || static_cast<int>(hand_.size()) >= setup_.handLimit) {
		return false;
	}
	const int override = temporary && costOverride < 0 ? 0 : costOverride;
	HandCard instance = makeInstance(card->id, override, temporary, costDelta, exhaustOverride, displayName);
	hand_.push_back(std::move(instance));
	log("CARD_ADDED " + card->id + " cost=" +
		std::to_string(hand_.back().costOverride >= 0 ? hand_.back().costOverride : card->cost));
	return true;
}

bool BattleEngine::removeCardFromHand(const std::string& cardId, bool toDiscard) {
	const std::string wanted = toUpper(cardId);
	for(auto it = hand_.begin(); it != hand_.end(); ++it) {
		if(it->cardId == wanted) {
			if(toDiscard) {
				discardPile_.push_back(*it);
			}
			hand_.erase(it);
			return true;
		}
	}
	return false;
}

bool BattleEngine::hasCardInHand(const std::string& cardId) const {
	const std::string wanted = toUpper(cardId);
	return std::any_of(hand_.begin(), hand_.end(), [&](const HandCard& card) {
		return card.cardId == wanted;
	});
}

bool BattleEngine::handHasTag(const std::string& tag) const {
	const std::string wanted = toUpper(tag);
	for(const HandCard& handCard : hand_) {
		const CardDefinition* card = cards_.find(handCard.cardId);
		if(card != nullptr && card->hasTag(wanted)) {
			return true;
		}
	}
	return false;
}

bool BattleEngine::handHasType(CardType type) const {
	for(const HandCard& handCard : hand_) {
		const CardDefinition* card = cards_.find(handCard.cardId);
		if(card != nullptr && card->type == type) {
			return true;
		}
	}
	return false;
}

bool BattleEngine::isCardTypePlayedThisTurn(CardType type) const {
	return playedTypesThisTurn_.find(toString(type)) != playedTypesThisTurn_.end();
}

bool BattleEngine::isTagPlayedThisTurn(const std::string& tag) const {
	return playedTagsThisTurn_.find(toUpper(tag)) != playedTagsThisTurn_.end();
}

int BattleEngine::effectiveCost(const CardDefinition& card, const Combatant& target, int baseOverride,
	int costDelta) const {
	int cost = baseOverride >= 0 ? baseOverride : card.cost;
	cost += costDelta;
	const auto cardDelta = setup_.cardCostDeltas.find(toUpper(card.id));
	if(cardDelta != setup_.cardCostDeltas.end()) {
		cost += cardDelta->second;
	}
	if(&target == &player_) {
		cost += static_cast<int>(target.statuses.totalValue("CARD_COST_UP"));
	}
	for(const CostRule& rule : card.costRules) {
		if(!effects_.checkCondition(rule.condition, player_, target, &card)) {
			continue;
		}
		if(rule.overrideCost) {
			cost = rule.overrideValue;
		} else {
			cost += rule.delta;
		}
	}
	if(nextCardFree_) {
		cost = 0;
	} else {
		cost += cardCostPenalty_;
	}
	if(!ultimateDiscountUsed_ && card.cost >= 3 && player_.statuses.value("ULTIMATE_DISCOUNT") > 0) {
		cost = std::max(0, cost - 1);
	}
	if(card.hasTag("HIRAISHIN") && player_.statuses.value("HIRAISHIN_FREE") > 0) {
		cost = 0;
	}
	return std::max(0, cost);
}

bool BattleEngine::canPlay(const std::string& cardId, const std::string& target) const {
	const std::string wanted = toUpper(cardId);
	for(std::size_t i = 0; i < hand_.size(); ++i) {
		if(hand_[i].cardId == wanted) {
			return canPlayAt(i, target);
		}
	}
	return false;
}

bool BattleEngine::canPlayAt(std::size_t index, const std::string& target) const {
	if(phase_ != Phase::PlayerTurn || index >= hand_.size()) {
		return false;
	}
	const HandCard& entry = hand_[index];
	const CardDefinition* card = cards_.find(entry.cardId);
	if(card == nullptr || card->type == CardType::Scroll) {
		return false;
	}
	if(card->type == CardType::Summon && !summons_.hasRoom()) {
		return false;
	}
	if(isEyeLockedCard(*card)) {
		return false;
	}
	const Combatant& chosenTarget = isSelfTargetName(target) ? player_ : enemy_;
	if(!effects_.checkConditions(card->requirements, player_, chosenTarget, card, card->requireAny)) {
		return false;
	}
	const int cost = effectiveCost(*card, chosenTarget, entry.costOverride, entry.costDelta);
	return cost <= player_.chakra;
}

int BattleEngine::handCardCost(std::size_t index) const {
	if(index >= hand_.size()) {
		return 0;
	}
	const HandCard& entry = hand_[index];
	const CardDefinition* card = cards_.find(entry.cardId);
	if(card == nullptr) {
		return 0;
	}
	return effectiveCost(*card, enemy_, entry.costOverride, entry.costDelta);
}

bool BattleEngine::isHandCardPlayable(std::size_t index) const {
	return canPlayAt(index, "ENEMY");
}

void BattleEngine::applyCostRuleConsumptions(const CardDefinition& card, Combatant& target) {
	for(const CostRule& rule : card.costRules) {
		if(!effects_.checkCondition(rule.condition, player_, target, &card)) {
			continue;
		}
		if(rule.consumeClone && player_.clones > 0) {
			player_.removeClones(1);
			log("COST_CONSUME_CLONE remaining=" + std::to_string(player_.clones));
		}
		if(!rule.consumeStatus.empty()) {
			const int consumed = target.statuses.consume(rule.consumeStatus, std::max(1, rule.consumeStacks));
			if(consumed > 0) {
				log("COST_CONSUME_STATUS " + rule.consumeStatus + " x" + std::to_string(consumed));
			}
		}
	}
}

void BattleEngine::finishCard(const CardDefinition& card, const HandCard& instance) {
	const bool exhaust = card.exhaust || instance.exhaustOverride || instance.temporary;
	HandCard placed = instance;
	if(exhaust && placed.displayName.empty()) {
		placed.displayName = card.name;
	}
	if(exhaust) {
		exhaustPile_.push_back(placed);
		log("CARD_EXHAUSTED " + card.id);
	} else {
		discardPile_.push_back(placed);
	}
}

PlayResult BattleEngine::playCard(const std::string& cardId, const std::string& target, bool upgraded) {
	const std::string wanted = toUpper(cardId);
	for(std::size_t i = 0; i < hand_.size(); ++i) {
		if(hand_[i].cardId == wanted) {
			return playCardAt(i, target, upgraded);
		}
	}
	PlayResult result;
	result.cardId = wanted;
	result.error = "card not in hand";
	return result;
}

PlayResult BattleEngine::playCardByInstance(const std::string& instanceId, const std::string& target,
	bool upgraded) {
	for(std::size_t i = 0; i < hand_.size(); ++i) {
		if(hand_[i].instanceId == instanceId) {
			return playCardAt(i, target, upgraded);
		}
	}
	PlayResult result;
	result.instanceId = instanceId;
	result.error = "instance not in hand";
	return result;
}

PlayResult BattleEngine::playCardAt(std::size_t index, const std::string& target, bool upgraded) {
	PlayResult result;
	if(phase_ != Phase::PlayerTurn) {
		result.error = "not in player turn";
		return result;
	}
	if(index >= hand_.size()) {
		result.error = "card index out of range";
		return result;
	}
	const HandCard entry = hand_[index];
	result.cardId = entry.cardId;
	result.instanceId = entry.instanceId;
	const CardDefinition* card = cards_.find(entry.cardId);
	if(card == nullptr) {
		result.error = "unknown card";
		return result;
	}
	if(card->type == CardType::Scroll) {
		result.error = "scrolls are used from the scroll slot, not the hand";
		return result;
	}
	if(card->type == CardType::Summon && !summons_.hasRoom()) {
		result.error = "all summon slots are occupied";
		return result;
	}
	if(isEyeLockedCard(*card)) {
		result.error = "blinded: this doujutsu card is sealed";
		return result;
	}

	Combatant& targetRef = isSelfTargetName(target) ? player_ : enemy_;
	if(!effects_.checkConditions(card->requirements, player_, targetRef, card, card->requireAny)) {
		result.error = "card requirements are not met";
		return result;
	}

	const bool usedFreeCard = nextCardFree_;
	const int cost = effectiveCost(*card, targetRef, entry.costOverride, entry.costDelta);
	if(cost > player_.chakra) {
		result.error = "not enough chakra";
		return result;
	}

	hand_.erase(hand_.begin() + static_cast<std::ptrdiff_t>(index));
	player_.chakra -= cost;
	result.costPaid = cost;
	if(usedFreeCard) {
		nextCardFree_ = false;
	}
	if(card->hasTag("HIRAISHIN") && player_.statuses.value("HIRAISHIN_FREE") > 0) {
		player_.statuses.remove("HIRAISHIN_FREE");
	}
	if(!ultimateDiscountUsed_ && card->cost >= 3 && player_.statuses.value("ULTIMATE_DISCOUNT") > 0) {
		ultimateDiscountUsed_ = true;
	}

	currentCardId_ = card->id;
	cardInProgress_ = true;
	const std::vector<Effect>& activeEffects =
		upgraded && card->upgrade.has_value() ? card->upgrade->effects : card->effects;
	for(const Effect& effect : activeEffects) {
		if(toUpper(effect.action) == "DEAL_DAMAGE") {
			++attacksPlayedThisTurn_;
			break;
		}
	}
	applyCostRuleConsumptions(*card, targetRef);
	const int clonesBefore = player_.clones;
	const int enemyHpBefore = enemy_.hp;
	log("CARD_PLAY " + card->id + " cost=" + std::to_string(cost) + (upgraded ? " upgraded" : ""));

	if(card->type == CardType::Summon && card->summon.has_value()) {
		if(!card->effects.empty()) {
			effects_.execute(card->effects, player_, enemy_, card, upgraded);
		}
		summonFromCard(*card);
	} else {
		const std::vector<Effect>& effects =
			upgraded && card->upgrade.has_value() ? card->upgrade->effects : card->effects;
		effects_.execute(effects, player_, enemy_, card, upgraded);
	}

	if(card->hasTag("SEAL") && player_.statuses.value("SEAL_HEAL") > 0) {
		heal(player_, static_cast<int>(player_.statuses.value("SEAL_HEAL")));
	}
	resolveTaijutsuCombo(*card, clonesBefore);
	finishCard(*card, entry);
	result.damage = std::max(0, enemyHpBefore - enemy_.hp);

	playedTypesThisTurn_.insert(toString(card->type));
	for(const std::string& tag : card->tags) {
		playedTagsThisTurn_.insert(tag);
	}
	++cardsPlayedThisTurn_;
	damageDealtThisTurn_ += result.damage;
	lastPlayedCardId_ = card->id;
	currentCardId_.clear();
	cardInProgress_ = false;

	if(enemy_.hp <= 0) {
		phase_ = Phase::Victory;
		log("VICTORY");
	} else if(player_.hp <= 0) {
		phase_ = Phase::Defeat;
		log("DEFEAT");
	}
	result.ok = true;
	result.victory = phase_ == Phase::Victory;
	return result;
}

void BattleEngine::resolveTaijutsuCombo(const CardDefinition& card, int clonesBefore) {
	if(card.type != CardType::Taijutsu || clonesBefore <= 0 || !enemy_.alive()) {
		return;
	}
	const int comboDamage = clonesBefore * 2 + outgoingDamageBonus(player_, &card);
	if(comboDamage <= 0) {
		return;
	}
	DamageOptions options;
	options.source = "SHADOW_CLONE_COMBO";
	options.guaranteedHit = false;
	const int before = enemy_.hp;
	dealDamage(player_, enemy_, comboDamage, options);
	log("SHADOW_CLONE_COMBO clones=" + std::to_string(clonesBefore) + " damage=" +
		std::to_string(std::max(0, before - enemy_.hp)));
}

int BattleEngine::outgoingDamageBonus(const Combatant& source, const CardDefinition* card) const {
	int bonus = static_cast<int>(source.statuses.totalValue(status::kAllDamageFlat));
	if(card != nullptr) {
		if(card->element == Element::Lightning) {
			bonus += static_cast<int>(source.statuses.totalValue("LIGHTNING_BOOST"));
			bonus += static_cast<int>(source.statuses.totalValue("LIGHTNING_ENCHANT"));
		}
		switch(card->type) {
		case CardType::Taijutsu:
			bonus += static_cast<int>(source.statuses.totalValue(status::kTaijutsuFlat));
			break;
		case CardType::Ninjutsu:
			bonus += static_cast<int>(source.statuses.totalValue(status::kNinjutsuFlat));
			break;
		case CardType::Tool:
			bonus += static_cast<int>(source.statuses.totalValue("TOOL_FLAT"));
			break;
		default:
			break;
		}
	}
	if(source.hp * 2 < source.effectiveMaxHp()) {
		bonus += static_cast<int>(source.statuses.totalValue("LOW_HP_DAMAGE"));
	}
	return bonus;
}

void BattleEngine::heal(Combatant& target, int amount) {
	if(amount <= 0 || !target.alive()) {
		return;
	}
	const int before = target.hp;
	target.hp = std::min(target.effectiveMaxHp(), target.hp + amount);
	log("HEAL " + target.name + " " + std::to_string(target.hp - before));
}

void BattleEngine::gainBlock(Combatant& target, int amount) {
	if(amount <= 0) {
		return;
	}
	target.block += amount;
	log("BLOCK " + target.name + " +" + std::to_string(amount) + " total=" + std::to_string(target.block));
}

void BattleEngine::gainChakra(Combatant& target, int amount) {
	if(amount == 0) {
		return;
	}
	target.chakra = std::clamp(target.chakra + amount, 0, target.maxChakra);
	log("CHAKRA " + target.name + " " + std::to_string(target.chakra));
}

bool BattleEngine::addStatus(Combatant& target, const std::string& key, int stacks, int duration, double value,
	bool debuff, bool ignoreImmunity) {
	if(key.empty() || stacks <= 0) {
		return false;
	}
	const std::string wanted = toUpper(key);
	if(wanted == status::kBlindness) {
		addBlindness(target, stacks);
		return true;
	}
	if(wanted == status::kEternalMangekyo) {
		enableEternalMangekyo(target);
		return true;
	}
	if(!ignoreImmunity && BuffSystem::isControl(wanted) &&
		(target.hasStatus("CONTROL_IMMUNITY") || target.hasStatus("SUPER_ARMOR") ||
		 target.hasStatus("SPELL_IMMUNITY"))) {
		log("CONTROL_IMMUNE " + target.name + " " + wanted);
		return false;
	}
	const int maxStacks = wanted == status::kHiraishinMark ? 3 : 999;
	const bool isDebuff = debuff || BuffSystem::isNegative(wanted);
	target.statuses.add(wanted, stacks, duration, value, isDebuff, maxStacks);
	if(wanted == status::kHiraishinMark) {
		target.statuses.setDuration(wanted, 0);
	}
	target.clampHp();
	log("STATUS " + target.name + " " + wanted + " x" + std::to_string(target.statuses.stacks(wanted)) +
		(duration > 0 ? " turns=" + std::to_string(duration) : ""));
	return true;
}

bool BattleEngine::removeStatus(Combatant& target, const std::string& key) {
	if(!target.statuses.has(key)) {
		return false;
	}
	target.statuses.remove(toUpper(key));
	target.clampHp();
	log("STATUS_REMOVE " + target.name + " " + toUpper(key));
	return true;
}

bool BattleEngine::consumeStatus(Combatant& target, const std::string& key, int maxStacks) {
	const int consumed = target.statuses.consume(toUpper(key), maxStacks);
	if(consumed > 0) {
		log("STATUS_CONSUME " + target.name + " " + toUpper(key) + " x" + std::to_string(consumed));
	}
	return consumed > 0;
}

bool BattleEngine::dispel(Combatant& target, bool includeBlock) {
	int removed = 0;
	for(const std::string& key : target.statuses.keys()) {
		auto it = target.statuses.all().find(key);
		if(it != target.statuses.all().end() && !it->second.debuff && key != status::kBlindness) {
			target.statuses.remove(key);
			++removed;
		}
	}
	if(includeBlock) {
		target.block = 0;
	}
	log("DISPEL " + target.name + " statuses=" + std::to_string(removed));
	return removed > 0;
}

void BattleEngine::enableEternalMangekyo(Combatant& target) {
	target.eternalMangekyo = true;
	target.statuses.remove(status::kBlindness);
	target.statuses.add(status::kEternalMangekyo, 1, 0, 0.0, false);
	target.clampHp();
	log("ETERNAL_MANGEKYO " + target.name + " blindness cleared and immune");
}

void BattleEngine::setIzanagi(Combatant& target, int turns) {
	target.statuses.add(status::kIzanagi, 1, std::max(1, turns), 0.0, false);
	log("IZANAGI_ARMED " + target.name + " turns=" + std::to_string(turns));
}

void BattleEngine::addBlindness(Combatant& target, int stacks) {
	if(stacks <= 0 || target.eternalMangekyo) {
		log("BLINDNESS_IMMUNE " + target.name);
		return;
	}
	BuffSystem::addBlindness(target, stacks);
	log("BLINDNESS " + target.name + " x" + std::to_string(target.statuses.stacks(status::kBlindness)));
}

void BattleEngine::beginEnemyAttackContext(const std::string& attackType, bool ranged, bool ultimate,
	const std::string& skillId) {
	enemyAttackType_ = toUpper(attackType.empty() ? "NINJUTSU" : attackType);
	enemyAttackRanged_ = ranged;
	enemyAttackUltimate_ = ultimate;
	enemyAttackSkillId_ = skillId;
	lastEnemySkillId_ = skillId;
}

void BattleEngine::endEnemyAttackContext() {
	enemyAttackType_ = "NONE";
	enemyAttackRanged_ = false;
	enemyAttackUltimate_ = false;
	enemyAttackSkillId_.clear();
}

void BattleEngine::addLostEye(Combatant& target, int amount) {
	if(amount <= 0) {
		return;
	}
	target.lostEyes = std::clamp(target.lostEyes + amount, 0, 2);
	log("LOST_EYES " + target.name + " " + std::to_string(target.lostEyes) + "/2");
}

void BattleEngine::clearLostEyes(Combatant& target) {
	target.lostEyes = 0;
	log("LOST_EYES_CLEARED " + target.name);
}

bool BattleEngine::isEyeLockedCard(const CardDefinition& card) const {
	if(player_.lostEyes < 2) {
		return false;
	}
	// The eternal Mangekyo itself and Rinnegan awakening are the canonical
	// recovery paths; they must remain playable while blind.
	if(card.id == "UC59" || card.id == "UC73") {
		return false;
	}
	if(card.hasTag("SUSANOO") || card.hasTag("RINNEGAN") || card.hasTag("TAIJUTSU") ||
		card.hasTag("FIRE") || card.hasTag("LIGHTNING")) {
		return false;
	}
	return card.hasTag("DOUJUTSU") || card.hasTag("SHARINGAN") || card.hasTag("MANGEKYO");
}

void BattleEngine::handleLethal(Combatant& target, DamageResult& result) {
	if(target.hp > 0) {
		return;
	}
	if(&target != &player_ && enemyAI_ && enemyAI_->onLethal(*this)) {
		result.revived = true;
		result.lethal = false;
		return;
	}
	if(target.hasStatus("CHEAT_DEATH")) {
		target.statuses.remove("CHEAT_DEATH");
		target.hp = 1;
		target.block += 15;
		result.revived = true;
		result.lethal = false;
		log("CHEAT_DEATH " + target.name + " hp=1 block=15");
		return;
	}
	if(target.hasStatus(status::kIzanagi)) {
		target.statuses.remove(status::kIzanagi);
		BuffSystem::clearNegative(target);
		target.hp = std::max(1, target.effectiveMaxHp() / 2);
		target.block = 0;
		addBlindness(target, 10);
		result.revived = true;
		result.lethal = false;
		log("IZANAGI_REVIVE " + target.name + " hp=" + std::to_string(target.hp));
		return;
	}
	result.lethal = true;
	if(&target == &player_) {
		phase_ = Phase::Defeat;
		log("DEFEAT");
	} else {
		phase_ = Phase::Victory;
		log("VICTORY");
	}
}

DamageResult BattleEngine::dealDamage(Combatant& source, Combatant& target, int amount,
	const DamageOptions& options) {
	DamageResult result;
	result.requested = amount;
	if(amount <= 0 || !target.alive()) {
		return result;
	}

	bool fromEnemy = options.fromEnemy;
	if(&target == &player_ && &source != &player_) {
		fromEnemy = true;
	}

	const double chance = BuffSystem::hitChance(source, target, options.guaranteedHit);
	if(!options.guaranteedHit && chance < 1.0) {
		std::uniform_real_distribution<double> roll(0.0, 1.0);
		if(roll(rng_) >= chance) {
			result.dodged = true;
			if(&target == &player_) {
				dodgedThisTurn_ = true;
				if(target.statuses.has(status::kPhantomDraw)) {
					drawCards(1);
					log("PHANTOM_DODGE_DRAW " + target.name);
				}
				const int counter = static_cast<int>(target.statuses.value("DODGE_COUNTER"));
				if(counter > 0 && &source != &target) {
					DamageOptions counterOptions;
					counterOptions.guaranteedHit = true;
					counterOptions.ignoreBlock = true;
					counterOptions.source = "DODGE_COUNTER";
					dealDamage(target, source, counter, counterOptions);
				}
			}
			log("DODGE " + target.name + " attack=" + options.source);
			return result;
		}
	}

	int damage = std::max(0, amount);
	if(damage <= 0) {
		return result;
	}
	const std::string attackType = options.attackType.empty() ? "NONE" : toUpper(options.attackType);

	// Enemy-action interception and trap pipeline. These are real pre-damage
	// hooks, not display-only statuses.
	if(&target == &player_ && fromEnemy) {
		if(attackType == "NINJUTSU" && target.hasStatus("ABSORB_NINJUTSU")) {
			target.statuses.remove("ABSORB_NINJUTSU");
			const int converted = std::min(25, damage);
			target.block += converted;
			gainChakra(target, 1);
			result.blocked += damage;
			log("ABSORB_NINJUTSU absorbed=" + std::to_string(damage) + " block=" + std::to_string(converted));
			return result;
		}
		if(options.ranged && options.ultimate && target.hasStatus("ABSORB_RANGED_ULT")) {
			target.statuses.remove("ABSORB_RANGED_ULT");
			result.blocked += damage;
			log("ABSORB_RANGED_ULT absorbed=" + std::to_string(damage));
			return result;
		}
		if(target.hasStatus("TRAP_EXPLOSIVE")) {
			const int trapDamage = static_cast<int>(target.statuses.value("TRAP_EXPLOSIVE"));
			target.statuses.removeStacks("TRAP_EXPLOSIVE", 1);
			DamageOptions trap;
			trap.guaranteedHit = true;
			trap.ignoreBlock = true;
			trap.source = "TRAP_EXPLOSIVE";
			dealDamage(player_, enemy_, trapDamage, trap);
			addStatus(enemy_, status::kBurn, 2, 0, 0.0, true);
			log("TRAP_EXPLOSIVE triggered damage=" + std::to_string(trapDamage));
		}
		if(attackType == "TAIJUTSU" && !options.ranged && target.hasStatus("TRAP_CALTROPS")) {
			const int trapDamage = static_cast<int>(target.statuses.value("TRAP_CALTROPS"));
			DamageOptions trap;
			trap.guaranteedHit = true;
			trap.ignoreBlock = true;
			trap.source = "TRAP_CALTROPS";
			dealDamage(player_, enemy_, trapDamage, trap);
			addStatus(enemy_, status::kSpeed, 1, 2, -3.0, true);
			log("TRAP_CALTROPS triggered damage=" + std::to_string(trapDamage));
		}
		if(attackType == "TAIJUTSU" && !options.ranged && target.hasStatus("THORNS_BURN")) {
			addStatus(enemy_, status::kAmaterasu, 5, 0, 0.0, true);
			log("THORNS_BURN applied amaterasu=5");
		}
		if(attackType == "GENJUTSU" && target.hasStatus("REFLECT_GENJUTSU")) {
			const int reflect = static_cast<int>(target.statuses.value("REFLECT_GENJUTSU"));
			target.statuses.remove("REFLECT_GENJUTSU");
			DamageOptions reflected;
			reflected.guaranteedHit = true;
			reflected.ignoreBlock = true;
			reflected.trueDamage = true;
			reflected.source = "REFLECT_GENJUTSU";
			dealDamage(player_, enemy_, std::max(1, damage * std::max(1, reflect) / 100), reflected);
			result.blocked += damage;
			log("REFLECT_GENJUTSU reflected=" + std::to_string(reflect) + "%");
			return result;
		}
		if(target.hasStatus("REFLECT_ATTACK")) {
			const int reflect = static_cast<int>(target.statuses.value("REFLECT_ATTACK"));
			target.statuses.remove("REFLECT_ATTACK");
			DamageOptions reflected;
			reflected.guaranteedHit = true;
			reflected.ignoreBlock = true;
			reflected.source = "REFLECT_ATTACK";
			dealDamage(player_, enemy_, std::max(1, damage * std::max(1, reflect) / 100), reflected);
			result.blocked += damage;
			log("REFLECT_ATTACK reflected=" + std::to_string(reflect) + "%");
			return result;
		}
		if(target.hasStatus("REFLECT_PERCENT")) {
			const int reflect = static_cast<int>(target.statuses.value("REFLECT_PERCENT"));
			DamageOptions reflected;
			reflected.guaranteedHit = true;
			reflected.ignoreBlock = true;
			reflected.source = "REFLECT_PERCENT";
			dealDamage(player_, enemy_, std::max(1, damage * std::max(1, reflect) / 100), reflected);
			log("REFLECT_PERCENT reflected=" + std::to_string(reflect) + "%");
		}
	}

	if(target.hasStatus(status::kIntangible) && !options.trueDamage) {
		result.blocked = damage;
		log("INTANGIBLE " + target.name + " ignored=" + std::to_string(damage));
		return result;
	}

	if(&target != &player_ && enemyAI_) {
		const int before = damage;
		damage = enemyAI_->modifyIncomingDamage(*this, damage, options);
		if(damage <= 0) {
			result.blocked += before;
			return result;
		}
	}

	const int takenPercent = static_cast<int>(target.statuses.totalValue(status::kDamageTakenMultiplier));
	if(takenPercent != 0) {
		damage = std::max(0, damage * std::max(0, 100 + takenPercent) / 100);
	}
	const int elementShield = static_cast<int>(target.statuses.totalValue("ALL_ELEMENT_SHIELD"));
	if(elementShield > 0) {
		damage = std::max(0, damage * std::max(0, 100 - elementShield) / 100);
	}
	const int corrosion = static_cast<int>(target.statuses.totalValue("BIJUU_CORROSION"));
	if(corrosion > 0) {
		damage = damage * std::max(100, 100 + corrosion) / 100;
	}
	if(&target == &player_ && damage > 20 && target.statuses.value("FIRST_BIG_HIT_HALVE") > 0) {
		target.statuses.remove("FIRST_BIG_HIT_HALVE");
		damage = std::max(1, damage / 2);
		log("RELIC_FIRST_BIG_HIT_HALVE " + std::to_string(damage));
	}

	if(&target == &player_ && fromEnemy) {
		const int absorbed = summons_.absorbIncomingDamage(damage);
		damage -= absorbed;
		result.absorbedBySummon = absorbed;
	}

	if(!options.ignoreBlock && !options.trueDamage) {
		const int blocked = std::min(target.block, damage);
		target.block -= blocked;
		damage -= blocked;
		result.blocked = blocked;
	}
	if(&target == &player_ && target.hasStatus("GUARD")) {
		// B03's guard only survives a hit when the block was not broken; once
		// the hit reaches HP/no-armour the immunity window is spent.
		if(options.ignoreBlock || options.trueDamage || target.block == 0) {
			target.statuses.remove("GUARD");
		}
	}

	if(damage > 0 && &source != &target && target.hasStatus("REFLECT")) {
		const int reflect = static_cast<int>(target.statuses.value("REFLECT"));
		if(reflect > 0 && source.alive()) {
			DamageOptions reflected;
			reflected.guaranteedHit = true;
			reflected.ignoreBlock = true;
			reflected.source = "REFLECT";
			dealDamage(target, source, std::max(1, damage * reflect / 100), reflected);
		}
	}
	if(damage > 0 && &target == &player_ && fromEnemy && target.hasStatus("COUNTER_DAMAGE")) {
		const int counter = static_cast<int>(target.statuses.value("COUNTER_DAMAGE"));
		if(counter > 0 && enemy_.alive()) {
			DamageOptions counterOptions;
			counterOptions.guaranteedHit = true;
			counterOptions.ignoreBlock = true;
			counterOptions.source = "COUNTER_DAMAGE";
			dealDamage(target, enemy_, counter, counterOptions);
		}
	}
	if(damage > 0 && &target == &player_ && fromEnemy && !options.bypassClones && target.clones > 0) {
		target.removeClones(1);
		result.absorbedByClone = damage;
		result.clonesConsumed = 1;
		damage = 0;
		log("SHADOW_CLONE_ABSORB player clones=" + std::to_string(target.clones));
	}

	if(damage > 0) {
		target.hp = std::max(0, target.hp - damage);
		result.hpLoss = damage;
		log("DAMAGE " + target.name + " " + std::to_string(damage) + " attack=" + options.source);
		if(target.hp <= 0) {
			handleLethal(target, result);
		}
	}
	return result;
}

DamageResult BattleEngine::enemyAttack(int amount, int hits, bool guaranteed, bool ignoreBlock) {
	DamageResult total;
	if(!enemy_.alive()) {
		return total;
	}
	const bool previous = !enemyAttackSkillId_.empty();
	const std::string previousType = enemyAttackType_;
	const bool previousRanged = enemyAttackRanged_;
	const bool previousUltimate = enemyAttackUltimate_;
	const std::string previousSkill = enemyAttackSkillId_;
	beginEnemyAttackContext("TAIJUTSU", false, false, "ENEMY_ATTACK");
	DamageOptions options;
	options.ignoreBlock = ignoreBlock;
	options.guaranteedHit = guaranteed;
	options.fromEnemy = true;
	options.source = "ENEMY_ATTACK";
	options.attackType = "TAIJUTSU";
	for(int hit = 0; hit < std::max(1, hits); ++hit) {
		if(!player_.alive()) {
			break;
		}
		const DamageResult part = dealDamage(enemy_, player_, amount, options);
		mergeDamage(total, part);
	}
	if(previous) {
		beginEnemyAttackContext(previousType, previousRanged, previousUltimate, previousSkill);
	} else {
		endEnemyAttackContext();
	}
	return total;
}

void BattleEngine::applyDamageOverTime(Combatant& target) {
	int damage = 0;
	damage += target.statuses.stacks(status::kBurn);
	damage += target.statuses.stacks(status::kAmaterasu);
	damage += target.statuses.stacks(status::kBleed);
	damage += target.statuses.stacks("SPORE") * 2;
	damage += target.statuses.stacks("DECAY") * 2;
	if(!target.hasStatus("POISON_IMMUNE")) {
		damage += target.statuses.stacks(status::kPoison);
	}
	if(damage <= 0) {
		return;
	}
	DamageOptions options;
	options.trueDamage = true;
	options.ignoreBlock = true;
	options.bypassClones = true;
	options.source = "DAMAGE_OVER_TIME";
	dealDamage(target, target, damage, options);
}

void BattleEngine::tickEnemyDamageOverTime() {
	if(!enemy_.alive()) {
		return;
	}
	applyDamageOverTime(enemy_);
	if(!enemy_.alive()) {
		phase_ = Phase::Victory;
	}
}

void BattleEngine::applyTurnStartEffects(Combatant& target, bool playerTurn) {
	if(target.hasStatus(status::kHealPerTurn)) {
		heal(target, static_cast<int>(target.statuses.totalValue(status::kHealPerTurn)));
	}
	if(target.hasStatus(status::kBlockPerTurn)) {
		gainBlock(target, static_cast<int>(target.statuses.totalValue(status::kBlockPerTurn)));
	}
	if(playerTurn && target.hasStatus(status::kDrawPerTurn)) {
		drawCards(static_cast<int>(target.statuses.totalValue(status::kDrawPerTurn)));
	}
	if(target.hasStatus(status::kNaturePerTurn)) {
		target.addNatureEnergy(static_cast<int>(target.statuses.totalValue(status::kNaturePerTurn)));
	}
	if(target.hasStatus(status::kBijuuPerTurn)) {
		target.addBijuuRage(static_cast<int>(target.statuses.totalValue(status::kBijuuPerTurn)));
	}
}

void BattleEngine::tickScrollCooldowns() {
	for(auto& entry : scrollCooldowns_) {
		if(entry.second > 0) {
			--entry.second;
		}
	}
}

void BattleEngine::beginPlayerTurn() {
	if(phase_ == Phase::Victory || phase_ == Phase::Defeat) {
		return;
	}
	phase_ = Phase::PlayerTurn;
	++turnNumber_;
	dodgedThisTurn_ = false;
	attacksPlayedThisTurn_ = 0;
	if(enemyAI_) {
		enemyAI_->onPlayerTurnStart(*this);
	}
	const int blockRetention = static_cast<int>(player_.statuses.value("BLOCK_RETENTION"));
	player_.block = blockRetention > 0 ? player_.block * std::clamp(blockRetention, 0, 100) / 100 : 0;

	// UZ/UC delayed meteor: the second strike lands at the start of the next
	// player turn, then stuns. This is an actual delayed status, not just text.
	if(enemy_.statuses.has(status::kMeteor)) {
		const int meteor = static_cast<int>(enemy_.statuses.value(status::kMeteor));
		enemy_.statuses.remove(status::kMeteor);
		DamageOptions meteorOptions;
		meteorOptions.source = "METEOR";
		meteorOptions.guaranteedHit = true;
		log("METEOR_IMPACT enemy=" + enemy_.name + " damage=" + std::to_string(meteor));
		dealDamage(player_, enemy_, meteor, meteorOptions);
		addStatus(enemy_, status::kStun, 1, 1);
		if(!enemy_.alive()) {
			phase_ = Phase::Victory;
			return;
		}
	}

	int chakra = setup_.chakraPerTurn + static_cast<int>(player_.statuses.totalValue(status::kChakraPerTurn)) +
		nextTurnChakraBonus_;
	if(player_.hp * 2 < player_.effectiveMaxHp()) {
		chakra += static_cast<int>(player_.statuses.totalValue("LOW_HP_CHAKRA"));
	}
	const int nextFlag = flag("NEXT_CHAKRA");
	chakra += nextFlag;
	if(nextFlag != 0) {
		setFlag("NEXT_CHAKRA", 0);
	}
	chakra += retainedChakra_;
	retainedChakra_ = 0;
	player_.chakra = std::clamp(chakra, 0, player_.maxChakra);
	nextTurnChakraBonus_ = 0;

	tickScrollCooldowns();
	drawCards(setup_.drawPerTurn);
	applyTurnStartEffects(player_, true);
	if(player_.statuses.value("BLINDNESS_RECOVERY") > 0) {
		if(player_.statuses.has(status::kBlindness)) {
			player_.statuses.removeStacks(status::kBlindness, 1);
		} else {
			heal(player_, 3);
		}
	}
	applyDamageOverTime(player_);
	if(!player_.alive()) {
		phase_ = Phase::Defeat;
		log("DEFEAT");
		return;
	}
	log("TURN_START turn=" + std::to_string(turnNumber_) + " chakra=" + std::to_string(player_.chakra) +
		" hand=" + std::to_string(hand_.size()));
}

EndTurnResult BattleEngine::endTurn() {
	EndTurnResult result;
	if(phase_ != Phase::PlayerTurn) {
		return result;
	}
	result.ok = true;
	phase_ = Phase::EnemyTurn;
	retainedChakra_ = std::clamp(player_.chakra, 0, std::max(0, setup_.retainChakraCap));
	log("TURN_END turn=" + std::to_string(turnNumber_) +
		" retained=" + std::to_string(retainedChakra_));

	// 1. Shadow Clone volley: each surviving clone performs one Taijutsu hit.
	if(player_.clones > 0 && enemy_.alive()) {
		const int perClone = 3 + player_.taiAtk / 2 +
			static_cast<int>(player_.statuses.totalValue(status::kTaijutsuFlat)) +
			static_cast<int>(player_.statuses.totalValue("CLONE_VOLLEY_BONUS")) +
			static_cast<int>(player_.statuses.totalValue("EXTRA_CLONE_ATTACK"));
		const int before = enemy_.hp;
		DamageOptions options;
		options.source = "SHADOW_CLONE_VOLLEY";
		for(int i = 0; i < player_.clones && enemy_.alive(); ++i) {
			dealDamage(player_, enemy_, perClone, options);
		}
		result.cloneVolleyDamage = std::max(0, before - enemy_.hp);
		log("SHADOW_CLONE_VOLLEY clones=" + std::to_string(player_.clones) + " per=" +
			std::to_string(perClone) + " total=" + std::to_string(result.cloneVolleyDamage));
	}
	if(!enemy_.alive()) {
		phase_ = Phase::Victory;
		result.victory = true;
		log("VICTORY");
		return result;
	}

	// 2. Summon end-of-turn actions, then advance their duration.
	const std::vector<ActiveSummon> activeSummons = summons_.active();
	for(const ActiveSummon& summon : activeSummons) {
		if(enemy_.alive()) {
			effects_.execute(summon.onTurnEnd, player_, enemy_, nullptr);
			if(enemy_.alive() && player_.statuses.value("SUMMON_EXTRA_ACTION") > 0) {
				effects_.execute(summon.onTurnEnd, player_, enemy_, nullptr);
			}
		}
	}
	summons_.tickEndOfTurn();
	if(!enemy_.alive()) {
		phase_ = Phase::Victory;
		result.victory = true;
		log("VICTORY");
		return result;
	}

	// 3. Player end-of-turn self damage and status durations.
	const int selfDamage = static_cast<int>(player_.statuses.totalValue(status::kSelfDamagePerTurn));
	if(selfDamage > 0) {
		DamageOptions options;
		options.trueDamage = true;
		options.ignoreBlock = true;
		options.bypassClones = true;
		options.source = "END_TURN_COST";
		dealDamage(player_, player_, selfDamage, options);
	}
	// Player debuffs expire before the enemy action; player buffs (dodge,
	// phantom evasion, next-turn flags) need to survive through it.
	player_.statuses.tickDurationsOf(true);
	discardHand();
	if(!player_.alive()) {
		phase_ = Phase::Defeat;
		result.defeat = true;
		log("DEFEAT");
		return result;
	}

	// 4. Enemy turn: damage over time, then the configured attack.
	tickEnemyDamageOverTime();
	if(!enemy_.alive()) {
		phase_ = Phase::Victory;
		result.victory = true;
		log("VICTORY");
		return result;
	}
	enemyAttackedLastTurn_ = false;
	if(enemyAI_) {
		enemyAI_->onPlayerTurnEnd(*this);
		enemyAI_->takeTurn(*this);
		enemyAI_->onEnemyTurnEnd(*this);
	} else if(setup_.enemyAttackDamage > 0) {
		const DamageResult attack = enemyAttack(setup_.enemyAttackDamage, setup_.enemyAttackHits,
			setup_.enemyAttackGuaranteed, setup_.enemyAttackIgnoresBlock);
		result.enemyDamage = attack.hpLoss;
	}
	enemyAttackedLastTurn_ = enemy_.alive();
	player_.statuses.tickDurationsOf(false);
	enemy_.statuses.tickDurations();
	if(!player_.alive()) {
		phase_ = Phase::Defeat;
		result.defeat = true;
		log("DEFEAT");
		return result;
	}
	if(!enemy_.alive()) {
		phase_ = Phase::Victory;
		result.victory = true;
		log("VICTORY");
		return result;
	}

	// 5. Next player turn.
	beginPlayerTurn();
	result.victory = phase_ == Phase::Victory;
	result.defeat = phase_ == Phase::Defeat;
	return result;
}

bool BattleEngine::equipScroll(const std::string& cardId) {
	const CardDefinition* card = cards_.find(cardId);
	if(card == nullptr || card->type != CardType::Scroll) {
		return false;
	}
	if(scrollSlots_.size() >= 2) {
		return false;
	}
	if(std::find(scrollSlots_.begin(), scrollSlots_.end(), card->id) != scrollSlots_.end()) {
		return false;
	}
	scrollSlots_.push_back(card->id);
	log("SCROLL_EQUIPPED " + card->id);
	return true;
}

int BattleEngine::scrollCooldown(const std::string& cardId) const {
	const auto it = scrollCooldowns_.find(toUpper(cardId));
	return it == scrollCooldowns_.end() ? 0 : it->second;
}

bool BattleEngine::useScroll(const std::string& cardId) {
	if(phase_ != Phase::PlayerTurn) {
		return false;
	}
	const std::string wanted = toUpper(cardId);
	if(std::find(scrollSlots_.begin(), scrollSlots_.end(), wanted) == scrollSlots_.end()) {
		return false;
	}
	if(scrollCooldown(wanted) > 0) {
		return false;
	}
	if(usedOnceScrolls_.find(wanted) != usedOnceScrolls_.end()) {
		return false;
	}
	const CardDefinition* card = cards_.find(wanted);
	if(card == nullptr) {
		return false;
	}
	effects_.execute(card->effects, player_, enemy_, card, false);
	const int cdReduction = static_cast<int>(player_.statuses.value("SCROLL_CD_REDUCTION"));
	scrollCooldowns_[wanted] = std::max(1, std::max(1, card->cooldown) - cdReduction);
	if(card->cooldown <= 0) {
		usedOnceScrolls_.insert(wanted);
	}
	log("SCROLL_USE " + wanted + " cd=" + std::to_string(scrollCooldowns_[wanted]));
	return true;
}

bool BattleEngine::summonFromCard(const CardDefinition& card) {
	if(!card.summon.has_value() || !summons_.add(card)) {
		return false;
	}
	const SummonSpec& spec = *card.summon;
	effects_.execute(spec.onSummon, player_, enemy_, &card, false);
	log("SUMMON " + card.id + " duration=" + std::to_string(spec.duration) + " slots=" +
		std::to_string(summons_.size()) + "/" + std::to_string(summons_.slotLimit()));
	return true;
}

bool BattleEngine::hasSummonWithTag(const std::string& tag) const {
	const std::string wanted = toUpper(tag);
	for(const ActiveSummon& summon : summons_.active()) {
		const CardDefinition* card = cards_.find(summon.cardId);
		if(card != nullptr && card->hasTag(wanted)) {
			return true;
		}
	}
	return false;
}

bool BattleEngine::hasSummonWithClan(Clan clan) const {
	for(const ActiveSummon& summon : summons_.active()) {
		const CardDefinition* card = cards_.find(summon.cardId);
		if(card != nullptr && card->clan == clan) {
			return true;
		}
	}
	return false;
}

bool BattleEngine::returnFromDiscard(const std::string& cardIdOrTag, bool byTag) {
	const std::string wanted = toUpper(cardIdOrTag);
	for(auto it = discardPile_.begin(); it != discardPile_.end(); ++it) {
		const CardDefinition* card = cards_.find(it->cardId);
		if(card == nullptr) {
			continue;
		}
		const bool matches = byTag ? card->hasTag(wanted) : card->id == wanted;
		if(!matches) {
			continue;
		}
		if(static_cast<int>(hand_.size()) >= setup_.handLimit) {
			return false;
		}
		hand_.push_back(*it);
		discardPile_.erase(it);
		log("CARD_RETURNED " + card->id);
		return true;
	}
	return false;
}

bool BattleEngine::copyLastPlayedCard() {
	if(lastPlayedCardId_.empty()) {
		return false;
	}
	const CardDefinition* card = cards_.find(lastPlayedCardId_);
	return addCardToHand(lastPlayedCardId_, 0, true, 0, true,
		card != nullptr ? card->name + "(复制)" : std::string());
}

bool BattleEngine::copyLastEnemySkill() {
	if(lastEnemySkillId_.empty() || enemyAI_ == nullptr) {
		return false;
	}
	const EnemySkill* skill = enemyAI_->definition().findSkill(lastEnemySkillId_);
	if(skill == nullptr) {
		return false;
	}
	const std::string copyId = "COPY_" + skill->id;
	const CardDefinition* existing = cards_.find(copyId);
	if(existing == nullptr) {
		CardDefinition copy;
		copy.id = copyId;
		copy.name = "写轮眼拷贝·" + skill->name;
		copy.cost = 0;
		copy.type = skill->attackType == "TAIJUTSU" ? CardType::Taijutsu
			: skill->attackType == "GENJUTSU" ? CardType::Genjutsu
			: skill->attackType == "TOOL" ? CardType::Tool : CardType::Ninjutsu;
		copy.element = Element::None;
		copy.tags = {"DOUJUTSU", "COPIED"};
		copy.effects = skill->effects;
		for(Effect& effect : copy.effects) {
			if(effect.target == "PLAYER") {
				effect.target = "ENEMY";
			} else if(effect.target == "ENEMY") {
				effect.target = "SELF";
			}
		}
		cards_.add(std::move(copy));
	}
	return addCardToHand(copyId, -1, true, -1, true, "写轮眼拷贝·" + skill->name);
}

bool BattleEngine::searchDeck(const std::string& tag, int count, int costDelta) {
	const std::string wanted = toUpper(tag);
	int found = 0;
	for(auto it = drawPile_.begin(); it != drawPile_.end() && found < std::max(0, count);) {
		const CardDefinition* card = cards_.find(it->cardId);
		const bool typeMatch = (wanted == "TOOL" && card != nullptr && card->type == CardType::Tool) ||
			(wanted == "NINJUTSU" && card != nullptr && card->type == CardType::Ninjutsu) ||
			(wanted == "TAIJUTSU" && card != nullptr && card->type == CardType::Taijutsu) ||
			(wanted == "GENJUTSU" && card != nullptr && card->type == CardType::Genjutsu);
		if(card == nullptr || (!wanted.empty() && !card->hasTag(wanted) && !typeMatch)) {
			++it;
			continue;
		}
		if(static_cast<int>(hand_.size()) >= setup_.handLimit) {
			break;
		}
		HandCard searched = *it;
		searched.costOverride = std::max(0, card->cost + costDelta);
		searched.costDelta = 0;
		hand_.push_back(std::move(searched));
		it = drawPile_.erase(it);
		++found;
		log("CARD_SEARCHED " + card->id + " cost=" + std::to_string(searched.costOverride));
	}
	return found > 0;
}

bool BattleEngine::addCurseToDraw(const std::string& cardId, int count) {
	const CardDefinition* card = cards_.find(toUpper(cardId));
	if(card == nullptr || count <= 0) {
		return false;
	}
	for(int i = 0; i < count; ++i) {
		drawPile_.push_back(makeInstance(card->id));
	}
	log("CURSE_ADDED " + card->id + " x" + std::to_string(count));
	return true;
}

void BattleEngine::setNextCardFree(bool value) {
	nextCardFree_ = value;
	log(std::string("NEXT_CARD_FREE ") + (value ? "on" : "off"));
}

void BattleEngine::setFlag(const std::string& key, int value) {
	flags_[toUpper(key)] = value;
}

int BattleEngine::flag(const std::string& key) const {
	const auto it = flags_.find(toUpper(key));
	return it == flags_.end() ? 0 : it->second;
}

} // namespace naruto
