#include "naruto/BattleEngine.hpp"
#include "naruto/Card.hpp"

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

namespace py = pybind11;
using namespace naruto;

PYBIND11_MODULE(naruto_engine, m) {
	m.doc() = "Naruto turn-based card RPG battle engine (C++17 core)";

	py::enum_<Clan>(m, "Clan")
		.value("BASE", Clan::Base)
		.value("UZUMAKI", Clan::Uzumaki)
		.value("UCHIHA", Clan::Uchiha)
		.value("SUMMON", Clan::Summon)
		.value("SCROLL", Clan::Scroll);

	py::enum_<CardType>(m, "CardType")
		.value("TAIJUTSU", CardType::Taijutsu)
		.value("NINJUTSU", CardType::Ninjutsu)
		.value("GENJUTSU", CardType::Genjutsu)
		.value("TOOL", CardType::Tool)
		.value("FORM", CardType::Form)
		.value("SUMMON", CardType::Summon)
		.value("SCROLL", CardType::Scroll);

	py::enum_<Element>(m, "Element")
		.value("NONE", Element::None)
		.value("FIRE", Element::Fire)
		.value("WIND", Element::Wind)
		.value("LIGHTNING", Element::Lightning)
		.value("EARTH", Element::Earth)
		.value("WATER", Element::Water)
		.value("YIN", Element::Yin)
		.value("YANG", Element::Yang)
		.value("NATURE", Element::Nature)
		.value("BIJUU", Element::Bijuu)
		.value("SPACE_TIME", Element::SpaceTime)
		.value("SIX_PATHS", Element::SixPaths)
		.value("GRAVITY", Element::Gravity)
		.value("REPULSION", Element::Repulsion);

	py::enum_<Phase>(m, "Phase")
		.value("NOT_STARTED", Phase::NotStarted)
		.value("PLAYER_TURN", Phase::PlayerTurn)
		.value("ENEMY_TURN", Phase::EnemyTurn)
		.value("VICTORY", Phase::Victory)
		.value("DEFEAT", Phase::Defeat);

	py::class_<StatusEffect>(m, "StatusEffect")
		.def_readwrite("stacks", &StatusEffect::stacks)
		.def_readwrite("duration", &StatusEffect::duration)
		.def_readwrite("value", &StatusEffect::value)
		.def_readwrite("debuff", &StatusEffect::debuff);

	py::class_<StatusMap>(m, "StatusMap")
		.def("has", &StatusMap::has)
		.def("stacks", &StatusMap::stacks)
		.def("duration", &StatusMap::duration)
		.def("value", &StatusMap::value)
		.def("remove", &StatusMap::remove)
		.def("keys", &StatusMap::keys)
		.def("empty", &StatusMap::empty);

	py::class_<Combatant>(m, "Combatant")
		.def_readwrite("name", &Combatant::name)
		.def_readwrite("player_controlled", &Combatant::playerControlled)
		.def_readwrite("base_max_hp", &Combatant::baseMaxHp)
		.def_readwrite("max_hp_bonus", &Combatant::maxHpBonus)
		.def_readwrite("hp", &Combatant::hp)
		.def_readwrite("block", &Combatant::block)
		.def_readwrite("chakra", &Combatant::chakra)
		.def_readwrite("max_chakra", &Combatant::maxChakra)
		.def_readwrite("speed", &Combatant::speed)
		.def_readwrite("tai_atk", &Combatant::taiAtk)
		.def_readwrite("nin_atk", &Combatant::ninAtk)
		.def_readwrite("clones", &Combatant::clones)
		.def_readwrite("clone_cap", &Combatant::cloneCap)
		.def_readwrite("clone_cap_bonus", &Combatant::cloneCapBonus)
		.def_readwrite("nature_energy", &Combatant::natureEnergy)
		.def_readwrite("bijuu_rage", &Combatant::bijuuRage)
		.def_readwrite("eternal_mangekyo", &Combatant::eternalMangekyo)
		.def_readwrite("dodge_chance", &Combatant::dodgeChance)
		.def_readwrite("crit_chance", &Combatant::critChance)
		.def_readwrite("statuses", &Combatant::statuses)
		.def("alive", &Combatant::alive)
		.def("effective_max_hp", &Combatant::effectiveMaxHp)
		.def("effective_clone_cap", &Combatant::effectiveCloneCap)
		.def("blindness_stacks", &Combatant::blindnessStacks)
		.def("accuracy", &Combatant::accuracy)
		.def("has_status", &Combatant::hasStatus)
		.def("status_stacks", &Combatant::statusStacks);

	py::class_<Condition>(m, "Condition")
		.def_readwrite("type", &Condition::type)
		.def_readwrite("key", &Condition::key)
		.def_readwrite("min", &Condition::min)
		.def_readwrite("value", &Condition::value)
		.def_readwrite("negate", &Condition::negate);

	py::class_<CostRule>(m, "CostRule")
		.def_readwrite("condition", &CostRule::condition)
		.def_readwrite("delta", &CostRule::delta)
		.def_readwrite("override_cost", &CostRule::overrideCost)
		.def_readwrite("override_value", &CostRule::overrideValue)
		.def_readwrite("consume_clone", &CostRule::consumeClone)
		.def_readwrite("consume_status", &CostRule::consumeStatus)
		.def_readwrite("consume_stacks", &CostRule::consumeStacks);

	py::class_<Effect>(m, "Effect")
		.def_readwrite("action", &Effect::action)
		.def_readwrite("target", &Effect::target)
		.def_readwrite("key", &Effect::key)
		.def_readwrite("status", &Effect::status)
		.def_readwrite("card_id", &Effect::cardId)
		.def_readwrite("amount", &Effect::amount)
		.def_readwrite("hits", &Effect::hits)
		.def_readwrite("stacks", &Effect::stacks)
		.def_readwrite("duration", &Effect::duration)
		.def_readwrite("per_unit", &Effect::perUnit)
		.def_readwrite("max_units", &Effect::maxUnits)
		.def_readwrite("scale", &Effect::scale)
		.def_readwrite("scale_key", &Effect::scaleKey)
		.def_readwrite("ignore_block", &Effect::ignoreBlock)
		.def_readwrite("guaranteed_hit", &Effect::guaranteedHit)
		.def_readwrite("true_damage", &Effect::trueDamage);

	py::class_<SummonSpec>(m, "SummonSpec")
		.def_readwrite("duration", &SummonSpec::duration)
		.def_readwrite("hp", &SummonSpec::hp)
		.def_readwrite("intercept", &SummonSpec::intercept)
		.def_readwrite("on_summon", &SummonSpec::onSummon)
		.def_readwrite("on_turn_end", &SummonSpec::onTurnEnd);

	py::class_<CardUpgrade>(m, "CardUpgrade")
		.def_readwrite("name", &CardUpgrade::name)
		.def_readwrite("effects", &CardUpgrade::effects);

	py::class_<CardDefinition>(m, "CardDefinition")
		.def_readonly("id", &CardDefinition::id)
		.def_readonly("name", &CardDefinition::name)
		.def_readonly("description", &CardDefinition::description)
		.def_readonly("clan", &CardDefinition::clan)
		.def_readonly("cost", &CardDefinition::cost)
		.def_readonly("type", &CardDefinition::type)
		.def_readonly("element", &CardDefinition::element)
		.def_readonly("tags", &CardDefinition::tags)
		.def_readonly("unlock_tier", &CardDefinition::unlockTier)
		.def_readonly("exhaust", &CardDefinition::exhaust)
		.def_readonly("cooldown", &CardDefinition::cooldown)
		.def_readonly("requirements", &CardDefinition::requirements)
		.def_readonly("require_any", &CardDefinition::requireAny)
		.def_readonly("cost_rules", &CardDefinition::costRules)
		.def_readonly("effects", &CardDefinition::effects)
		.def_readonly("summon", &CardDefinition::summon)
		.def_readonly("upgrade", &CardDefinition::upgrade)
		.def("has_tag", &CardDefinition::hasTag);

	py::class_<CardDatabase>(m, "CardDatabase")
		.def(py::init<>())
		.def("load_from_file", &CardDatabase::loadFromFile)
		.def("size", &CardDatabase::size)
		.def("all", &CardDatabase::all, py::return_value_policy::reference_internal)
		.def("find", [](const CardDatabase& database, const std::string& id) -> py::object {
			const CardDefinition* card = database.find(id);
			if(card == nullptr) {
				return py::none();
			}
			return py::cast(*card);
		});

	py::class_<HandCard>(m, "HandCard")
		.def_readonly("card_id", &HandCard::cardId)
		.def_readonly("cost_override", &HandCard::costOverride)
		.def_readonly("temporary", &HandCard::temporary);

	py::class_<BattleSetup>(m, "BattleSetup")
		.def(py::init<>())
		.def_readwrite("player_name", &BattleSetup::playerName)
		.def_readwrite("player_max_hp", &BattleSetup::playerMaxHp)
		.def_readwrite("player_hp", &BattleSetup::playerHp)
		.def_readwrite("player_tai_atk", &BattleSetup::playerTaiAtk)
		.def_readwrite("player_nin_atk", &BattleSetup::playerNinAtk)
		.def_readwrite("player_starting_chakra", &BattleSetup::playerStartingChakra)
		.def_readwrite("player_max_chakra", &BattleSetup::playerMaxChakra)
		.def_readwrite("enemy_name", &BattleSetup::enemyName)
		.def_readwrite("enemy_max_hp", &BattleSetup::enemyMaxHp)
		.def_readwrite("enemy_tai_atk", &BattleSetup::enemyTaiAtk)
		.def_readwrite("enemy_nin_atk", &BattleSetup::enemyNinAtk)
		.def_readwrite("enemy_attack_damage", &BattleSetup::enemyAttackDamage)
		.def_readwrite("enemy_attack_hits", &BattleSetup::enemyAttackHits)
		.def_readwrite("enemy_attack_guaranteed", &BattleSetup::enemyAttackGuaranteed)
		.def_readwrite("enemy_attack_ignores_block", &BattleSetup::enemyAttackIgnoresBlock)
		.def_readwrite("opening_hand", &BattleSetup::openingHand)
		.def_readwrite("draw_per_turn", &BattleSetup::drawPerTurn)
		.def_readwrite("chakra_per_turn", &BattleSetup::chakraPerTurn)
		.def_readwrite("hand_limit", &BattleSetup::handLimit)
		.def_readwrite("summon_slots", &BattleSetup::summonSlots)
		.def_readwrite("summon_master", &BattleSetup::summonMaster)
		.def_readwrite("deck", &BattleSetup::deck)
		.def_readwrite("scrolls", &BattleSetup::scrolls)
		.def_readwrite("seed", &BattleSetup::seed);

	py::class_<DamageResult>(m, "DamageResult")
		.def_readonly("requested", &DamageResult::requested)
		.def_readonly("blocked", &DamageResult::blocked)
		.def_readonly("absorbed_by_summon", &DamageResult::absorbedBySummon)
		.def_readonly("absorbed_by_clone", &DamageResult::absorbedByClone)
		.def_readonly("hp_loss", &DamageResult::hpLoss)
		.def_readonly("clones_consumed", &DamageResult::clonesConsumed)
		.def_readonly("dodged", &DamageResult::dodged)
		.def_readonly("revived", &DamageResult::revived)
		.def_readonly("lethal", &DamageResult::lethal);

	py::class_<PlayResult>(m, "PlayResult")
		.def_readonly("ok", &PlayResult::ok)
		.def_readonly("error", &PlayResult::error)
		.def_readonly("card_id", &PlayResult::cardId)
		.def_readonly("cost_paid", &PlayResult::costPaid)
		.def_readonly("damage", &PlayResult::damage)
		.def_readonly("victory", &PlayResult::victory);

	py::class_<EndTurnResult>(m, "EndTurnResult")
		.def_readonly("ok", &EndTurnResult::ok)
		.def_readonly("clone_volley_damage", &EndTurnResult::cloneVolleyDamage)
		.def_readonly("enemy_damage", &EndTurnResult::enemyDamage)
		.def_readonly("victory", &EndTurnResult::victory)
		.def_readonly("defeat", &EndTurnResult::defeat);

	py::class_<ActiveSummon>(m, "ActiveSummon")
		.def_readonly("card_id", &ActiveSummon::cardId)
		.def_readonly("name", &ActiveSummon::name)
		.def_readonly("hp", &ActiveSummon::hp)
		.def_readonly("duration", &ActiveSummon::duration)
		.def_readonly("intercept", &ActiveSummon::intercept);

	py::class_<SummonSystem>(m, "SummonSystem")
		.def("slot_limit", &SummonSystem::slotLimit)
		.def("size", &SummonSystem::size)
		.def("has_room", &SummonSystem::hasRoom)
		.def("active", &SummonSystem::active, py::return_value_policy::reference_internal);

	py::class_<BattleEngine>(m, "BattleEngine")
		.def(py::init<CardDatabase>())
		.def(py::init<CardDatabase, BattleSetup>())
		.def("start", &BattleEngine::start)
		.def("card_database", [](BattleEngine& engine) -> CardDatabase& {
			return engine.cardDatabase();
		}, py::return_value_policy::reference_internal)
		.def("player", [](BattleEngine& engine) -> Combatant& {
			return engine.player();
		}, py::return_value_policy::reference_internal)
		.def("enemy", [](BattleEngine& engine) -> Combatant& {
			return engine.enemy();
		}, py::return_value_policy::reference_internal)
		.def("phase", &BattleEngine::phase)
		.def("turn_number", &BattleEngine::turnNumber)
		.def("is_battle_over", &BattleEngine::isBattleOver)
		.def("hand", &BattleEngine::hand, py::return_value_policy::reference_internal)
		.def("hand_card_ids", &BattleEngine::handCardIds)
		.def("draw_pile", &BattleEngine::drawPile, py::return_value_policy::reference_internal)
		.def("discard_pile", &BattleEngine::discardPile, py::return_value_policy::reference_internal)
		.def("exhaust_pile", &BattleEngine::exhaustPile, py::return_value_policy::reference_internal)
		.def("summons", [](BattleEngine& engine) -> SummonSystem& {
			return engine.summons();
		}, py::return_value_policy::reference_internal)
		.def("scroll_slots", &BattleEngine::scrollSlots, py::return_value_policy::reference_internal)
		.def("equip_scroll", &BattleEngine::equipScroll)
		.def("use_scroll", &BattleEngine::useScroll)
		.def("scroll_cooldown", &BattleEngine::scrollCooldown)
		.def("add_card_to_hand", &BattleEngine::addCardToHand,
			py::arg("card_id"), py::arg("cost_override") = -1, py::arg("temporary") = false)
		.def("remove_card_from_hand", &BattleEngine::removeCardFromHand,
			py::arg("card_id"), py::arg("to_discard") = true)
		.def("has_card_in_hand", &BattleEngine::hasCardInHand)
		.def("effective_cost", &BattleEngine::effectiveCost,
			py::arg("card"), py::arg("target"), py::arg("base_override") = -1)
		.def("can_play", &BattleEngine::canPlay, py::arg("card_id"), py::arg("target") = "ENEMY")
		.def("play_card", &BattleEngine::playCard,
			py::arg("card_id"), py::arg("target") = "ENEMY", py::arg("upgraded") = false)
		.def("end_turn", &BattleEngine::endTurn)
		.def("enemy_attack", &BattleEngine::enemyAttack,
			py::arg("amount"), py::arg("hits") = 1, py::arg("guaranteed") = false,
			py::arg("ignore_block") = false)
		.def("deal_damage", [](BattleEngine& engine, Combatant& source, Combatant& target, int amount,
							  bool ignore_block, bool guaranteed, bool true_damage) {
			DamageOptions options;
			options.ignoreBlock = ignore_block;
			options.guaranteedHit = guaranteed;
			options.trueDamage = true_damage;
			options.source = "PYTHON";
			return engine.dealDamage(source, target, amount, options);
		}, py::arg("source"), py::arg("target"), py::arg("amount"),
			py::arg("ignore_block") = false, py::arg("guaranteed") = false, py::arg("true_damage") = false)
		.def("heal", &BattleEngine::heal)
		.def("gain_block", &BattleEngine::gainBlock)
		.def("gain_chakra", &BattleEngine::gainChakra)
		.def("add_status", &BattleEngine::addStatus,
			py::arg("target"), py::arg("key"), py::arg("stacks"), py::arg("duration") = 0,
			py::arg("value") = 0.0, py::arg("debuff") = true)
		.def("remove_status", &BattleEngine::removeStatus)
		.def("consume_status", &BattleEngine::consumeStatus)
		.def("dispel", &BattleEngine::dispel, py::arg("target"), py::arg("include_block") = true)
		.def("enable_eternal_mangekyo", &BattleEngine::enableEternalMangekyo)
		.def("set_izanagi", &BattleEngine::setIzanagi)
		.def("add_blindness", &BattleEngine::addBlindness)
		.def("draw_cards", &BattleEngine::drawCards)
		.def("discard_random", &BattleEngine::discardRandom)
		.def("hand_size", &BattleEngine::handSize)
		.def("event_log", &BattleEngine::eventLog, py::return_value_policy::reference_internal)
		.def("clear_log", &BattleEngine::clearLog)
		.def("log", &BattleEngine::log)
		.def("set_next_card_free", &BattleEngine::setNextCardFree);
}
