#include "naruto/BuffSystem.hpp"

#include "naruto/Entity.hpp"

#include <algorithm>
#include <array>
#include <random>

namespace naruto {

namespace {

constexpr std::array<const char*, 18> kNegativeStatuses = {{
	status::kBurn,
	status::kAmaterasu,
	status::kBleed,
	status::kPoison,
	status::kParalyze,
	status::kStun,
	status::kRoot,
	status::kSeal,
	status::kWeaken,
	status::kConfuse,
	status::kGenjutsuConfuse,
	status::kVulnerable,
	status::kFear,
	status::kChakraLock,
	status::kBind,
	status::kLostSanity,
	status::kIzanami,
	status::kMeteor,
}};

constexpr std::array<const char*, 27> kCleanseableDebuffs = {{
	status::kBurn,
	status::kAmaterasu,
	status::kBleed,
	"TEAR",
	status::kPoison,
	status::kParalyze,
	status::kStun,
	status::kRoot,
	status::kSeal,
	status::kWeaken,
	status::kConfuse,
	status::kGenjutsuConfuse,
	status::kVulnerable,
	"ARMOR_BREAK",
	status::kFear,
	status::kChakraLock,
	status::kBind,
	status::kLostSanity,
	status::kIzanami,
	"FROST",
	"FROSTBITE",
	"BLIND_ACC",
	"CURSE",
	"BOMB",
	"SPORE",
	"DECAY",
	"SELF_DAMAGE_PER_TURN",
}};

constexpr std::array<const char*, 10> kControlStatuses = {{
	status::kStun,
	status::kRoot,
	status::kSeal,
	status::kParalyze,
	status::kConfuse,
	status::kGenjutsuConfuse,
	status::kBind,
	status::kFear,
	status::kIzanami,
	"GENJUTSU_CONTROL",
}};

template <std::size_t N>
bool contains(const std::array<const char*, N>& values, const std::string& key) {
	for(const char* value : values) {
		if(key == value) {
			return true;
		}
	}
	return false;
}

} // namespace

void StatusMap::add(const std::string& key, int stacks, int duration, double value, bool debuff, int maxStacks) {
	if(stacks <= 0) {
		return;
	}
	auto [it, inserted] = effects_.emplace(key, StatusEffect{0, 0, 0.0, debuff});
	StatusEffect& effect = it->second;
	effect.stacks = std::min(maxStacks, effect.stacks + stacks);
	if(inserted) {
		effect.duration = duration;
	} else if(duration == 0) {
		// A permanent application upgrades a temporary one.
		effect.duration = 0;
	} else if(effect.duration > 0) {
		effect.duration = std::max(effect.duration, duration);
	}
	effect.value += value;
	effect.debuff = debuff;
}

bool StatusMap::has(const std::string& key) const {
	auto it = effects_.find(key);
	return it != effects_.end() && it->second.stacks > 0;
}

int StatusMap::stacks(const std::string& key) const {
	auto it = effects_.find(key);
	return it == effects_.end() ? 0 : it->second.stacks;
}

int StatusMap::duration(const std::string& key) const {
	auto it = effects_.find(key);
	return it == effects_.end() ? 0 : it->second.duration;
}

double StatusMap::value(const std::string& key) const {
	auto it = effects_.find(key);
	return it == effects_.end() ? 0.0 : it->second.value;
}

double StatusMap::totalValue(const std::string& key) const {
	auto it = effects_.find(key);
	return it == effects_.end() ? 0.0 : it->second.value;
}

void StatusMap::setDuration(const std::string& key, int duration) {
	auto it = effects_.find(key);
	if(it != effects_.end()) {
		it->second.duration = duration;
	}
}

void StatusMap::setValue(const std::string& key, double value) {
	auto it = effects_.find(key);
	if(it != effects_.end()) {
		it->second.value = value;
	}
}

void StatusMap::remove(const std::string& key) {
	effects_.erase(key);
}

bool StatusMap::removeStacks(const std::string& key, int stacks) {
	auto it = effects_.find(key);
	if(it == effects_.end() || stacks <= 0) {
		return false;
	}
	it->second.stacks -= stacks;
	if(it->second.stacks <= 0) {
		effects_.erase(it);
	}
	return true;
}

int StatusMap::consume(const std::string& key, int maxStacks) {
	auto it = effects_.find(key);
	if(it == effects_.end() || it->second.stacks <= 0 || maxStacks <= 0) {
		return 0;
	}
	const int consumed = std::min(it->second.stacks, maxStacks);
	it->second.stacks -= consumed;
	if(it->second.stacks == 0) {
		effects_.erase(it);
	}
	return consumed;
}

void StatusMap::tickDurations() {
	for(auto it = effects_.begin(); it != effects_.end();) {
		if(it->second.duration > 0) {
			--it->second.duration;
			if(it->second.duration == 0) {
				it = effects_.erase(it);
				continue;
			}
		}
		++it;
	}
}

void StatusMap::tickDurationsOf(bool debuff) {
	for(auto it = effects_.begin(); it != effects_.end();) {
		if(it->second.duration > 0 && it->second.debuff == debuff) {
			--it->second.duration;
			if(it->second.duration == 0) {
				it = effects_.erase(it);
				continue;
			}
		}
		++it;
	}
}

void StatusMap::clear() {
	effects_.clear();
}

void StatusMap::clearWhere(const std::vector<std::string>& keys) {
	for(const std::string& key : keys) {
		effects_.erase(key);
	}
}

std::vector<std::string> StatusMap::keys() const {
	std::vector<std::string> result;
	result.reserve(effects_.size());
	for(const auto& entry : effects_) {
		result.push_back(entry.first);
	}
	return result;
}

bool BuffSystem::isNegative(const std::string& key) {
	return contains(kNegativeStatuses, key) || key == status::kBlindness;
}

bool BuffSystem::isControl(const std::string& key) {
	return contains(kControlStatuses, key);
}

bool BuffSystem::isBlindness(const std::string& key) {
	return key == status::kBlindness;
}

bool BuffSystem::isCleanseableDebuff(const std::string& key, double value) {
	if(contains(kCleanseableDebuffs, key)) {
		return true;
	}
	// Shared stat fields: only the negative side is a debuff. A positive SPEED,
	// TAIJUTSU_FLAT or relic bonus must survive a cleanse untouched.
	if(key == "DAMAGE_TAKEN_MULT" || key == "CARD_COST_UP") {
		// Positive values are harmful for these two fields; negative values are
		// actually beneficial and must not be cleansed.
		return value > 0.0;
	}
	if(key == status::kSpeed || key == status::kAccuracy || key == "DODGE" ||
		key == "DAMAGE_REDUCTION" ||
		key == "ALL_DAMAGE_FLAT" || key == "TAIJUTSU_FLAT" ||
		key == "NINJUTSU_FLAT" || key == "TOOL_FLAT" ||
		key == "LIGHTNING_BOOST" || key == "LIGHTNING_ENCHANT" ||
		key == "CHAKRA_PER_TURN" ||
		key == "BLOCK_PER_TURN" || key == "HEAL_PER_TURN" ||
		key == "DRAW_PER_TURN" || key == "CRIT_CHANCE") {
		return value < 0.0;
	}
	return false;
}

int BuffSystem::removeNegative(Combatant& target, int maxCount) {
	std::vector<std::string> candidates;
	for(const auto& entry : target.statuses.all()) {
		if(isCleanseableDebuff(entry.first, entry.second.value)) {
			candidates.push_back(entry.first);
		}
	}
	if(candidates.empty()) {
		return 0;
	}
	if(maxCount <= 0 || maxCount > static_cast<int>(candidates.size())) {
		maxCount = static_cast<int>(candidates.size());
	}
	static std::mt19937 rng(0x434C4541u);
	std::shuffle(candidates.begin(), candidates.end(), rng);
	int removed = 0;
	for(int i = 0; i < maxCount; ++i) {
		const std::string& key = candidates[static_cast<std::size_t>(i)];
		const auto it = target.statuses.all().find(key);
		if(it == target.statuses.all().end()) {
			continue;
		}
		if(isCleanseableDebuff(key, it->second.value) &&
			(key == status::kSpeed || key == status::kAccuracy || key == "DODGE" ||
			 key == "DAMAGE_REDUCTION" || key == "DAMAGE_TAKEN_MULT" ||
			 key == "ALL_DAMAGE_FLAT" || key == "TAIJUTSU_FLAT" ||
			 key == "NINJUTSU_FLAT" || key == "TOOL_FLAT" ||
			 key == "LIGHTNING_BOOST" || key == "LIGHTNING_ENCHANT" ||
			 key == "CARD_COST_UP" || key == "CHAKRA_PER_TURN" ||
			 key == "BLOCK_PER_TURN" || key == "HEAL_PER_TURN" ||
			 key == "DRAW_PER_TURN" || key == "CRIT_CHANCE")) {
			// Shared stats are normalized to zero, never removed wholesale:
			// an existing positive component from relics/forms remains intact.
			target.statuses.setValue(key, 0.0);
		} else {
			target.statuses.remove(key);
		}
		++removed;
	}
	return removed;
}

int BuffSystem::blindnessStacks(const Combatant& target) {
	return target.eternalMangekyo ? 0 : target.statuses.stacks(status::kBlindness);
}

int BuffSystem::maxHpPenalty(const Combatant& target) {
	return blindnessStacks(target) * 2;
}

int BuffSystem::effectiveMaxHp(const Combatant& target) {
	return std::max(1, target.baseMaxHp + target.maxHpBonus - maxHpPenalty(target));
}

void BuffSystem::clampHp(Combatant& target) {
	const int maximum = effectiveMaxHp(target);
	if(target.hp > maximum) {
		target.hp = maximum;
	}
	if(target.hp < 0) {
		target.hp = 0;
	}
}

void BuffSystem::addBlindness(Combatant& target, int stacks) {
	if(stacks <= 0 || target.eternalMangekyo) {
		return;
	}
	target.statuses.add(status::kBlindness, stacks, 0, 0.0, true, 999);
	clampHp(target);
}

void BuffSystem::clearBlindness(Combatant& target) {
	target.statuses.remove(status::kBlindness);
}

double BuffSystem::hitChance(const Combatant& attacker, const Combatant& defender, bool guaranteed) {
	if(guaranteed) {
		return 1.0;
	}
	const double blindPenalty = 0.03 * static_cast<double>(blindnessStacks(attacker));
	const double oneEyePenalty = attacker.lostEyes == 1 ? 0.15 : 0.0;
	// ACCURACY / DODGE status values are percentage points (25 == 25%).
	const double accuracy = 1.0 - blindPenalty - oneEyePenalty
		+ attacker.statuses.totalValue(status::kAccuracy) / 100.0;
	double dodge = defender.dodgeChance
		+ defender.statuses.totalValue(status::kDodge) / 100.0
		+ defender.statuses.totalValue(status::kPhantomEvasion) / 100.0;
	if(defender.hasStatus(status::kStealth)) {
		dodge += 0.5;
	}
	if(defender.hasStatus(status::kBind)) {
		dodge = 0.0;
	}
	if(defender.hasStatus("MIST")) {
		dodge += 0.25;
	}
	if(defender.lostEyes == 1 && defender.hasStatus(status::kSharingan)) {
		dodge *= 0.5;
	}
	return std::clamp(accuracy - dodge, 0.0, 1.0);
}

void BuffSystem::clearNegative(Combatant& target) {
	removeNegative(target, 0);
}

void BuffSystem::clearControl(Combatant& target) {
	for(const std::string& key : target.statuses.keys()) {
		if(isControl(key)) {
			target.statuses.remove(key);
		}
	}
}

void BuffSystem::tick(Combatant& target) {
	target.statuses.tickDurations();
}

} // namespace naruto
