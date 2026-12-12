#include "naruto/Entity.hpp"

#include <algorithm>

namespace naruto {

int Combatant::effectiveCloneCap() const {
	return std::clamp(cloneCap + cloneCapBonus, 0, 10);
}

double Combatant::accuracy() const {
	const double value = 1.0 - 0.03 * static_cast<double>(blindnessStacks()) + statuses.totalValue(status::kAccuracy);
	return std::clamp(value, 0.0, 1.0);
}

void Combatant::clearClones() {
	clones = 0;
}

int Combatant::addClones(int amount) {
	if(amount <= 0) {
		return 0;
	}
	const int before = clones;
	clones = std::min(effectiveCloneCap(), clones + amount);
	return clones - before;
}

int Combatant::removeClones(int amount) {
	if(amount <= 0) {
		return 0;
	}
	const int removed = std::min(clones, amount);
	clones -= removed;
	return removed;
}

void Combatant::raiseCloneCap(int amount) {
	cloneCapBonus = std::min(10 - cloneCap, cloneCapBonus + std::max(0, amount));
}

void Combatant::addNatureEnergy(int amount) {
	natureEnergy = std::clamp(natureEnergy + amount, 0, 100);
}

void Combatant::addBijuuRage(int amount) {
	bijuuRage = std::clamp(bijuuRage + amount, 0, 100);
}

} // namespace naruto
