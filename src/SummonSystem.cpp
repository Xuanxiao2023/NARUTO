#include "naruto/SummonSystem.hpp"

#include <algorithm>

namespace naruto {

bool SummonSystem::add(const CardDefinition& card) {
	if(!card.summon.has_value() || !hasRoom()) {
		return false;
	}
	const SummonSpec& spec = *card.summon;
	ActiveSummon summon;
	summon.cardId = card.id;
	summon.name = card.name;
	summon.hp = spec.hp;
	summon.maxHp = spec.hp;
	summon.duration = spec.duration + durationBonus_;
	summon.intercept = spec.intercept;
	summon.onTurnEnd = spec.onTurnEnd;
	active_.push_back(std::move(summon));
	return true;
}

bool SummonSystem::remove(const std::string& cardId) {
	const auto it = std::find_if(active_.begin(), active_.end(), [&](const ActiveSummon& summon) {
		return summon.cardId == cardId;
	});
	if(it == active_.end()) {
		return false;
	}
	active_.erase(it);
	return true;
}

int SummonSystem::absorbIncomingDamage(int amount) {
	int remaining = std::max(0, amount);
	int absorbed = 0;
	for(ActiveSummon& summon : active_) {
		if(remaining <= 0) {
			break;
		}
		if(summon.intercept <= 0) {
			continue;
		}
		const int take = std::min(remaining, summon.intercept);
		summon.intercept -= take;
		remaining -= take;
		absorbed += take;
	}
	active_.erase(std::remove_if(active_.begin(), active_.end(), [](const ActiveSummon& summon) {
			return summon.intercept == 0 && summon.maxHp == 0 && summon.duration <= 0;
		}),
		active_.end());
	return absorbed;
}

void SummonSystem::tickEndOfTurn() {
	for(ActiveSummon& summon : active_) {
		if(summon.duration > 0) {
			--summon.duration;
		}
	}
	active_.erase(std::remove_if(active_.begin(), active_.end(), [](const ActiveSummon& summon) {
			return summon.duration <= 0 || (summon.maxHp > 0 && summon.hp <= 0);
		}),
		active_.end());
}

} // namespace naruto
