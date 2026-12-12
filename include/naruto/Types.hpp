#pragma once

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>

namespace naruto {

enum class Clan { Base, Uzumaki, Uchiha, Summon, Scroll };

enum class CardType { Taijutsu, Ninjutsu, Genjutsu, Tool, Form, Summon, Scroll };

enum class Element {
	None,
	Fire,
	Wind,
	Lightning,
	Earth,
	Water,
	Yin,
	Yang,
	Nature,
	Bijuu,
	SpaceTime,
	SixPaths,
	Gravity,
	Repulsion,
};

enum class Phase { NotStarted, PlayerTurn, EnemyTurn, Victory, Defeat };

std::string toString(Clan value);
std::string toString(CardType value);
std::string toString(Element value);
std::string toString(Phase value);

std::optional<Clan> clanFromString(std::string_view value);
std::optional<CardType> cardTypeFromString(std::string_view value);
std::optional<Element> elementFromString(std::string_view value);

std::string toUpper(std::string_view value);
std::string toLower(std::string_view value);
std::string trim(std::string_view value);

// Canonical status/buff keys. Card data uses these strings directly; keeping
// them in one place prevents typo-driven gameplay bugs.
namespace status {
inline constexpr const char* kBlock = "BLOCK";
inline constexpr const char* kBlindness = "BLINDNESS";
inline constexpr const char* kHiraishinMark = "HIRAISHIN_MARK";
inline constexpr const char* kIzanagi = "IZANAGI";
inline constexpr const char* kEternalMangekyo = "ETERNAL_MANGEKYO";
inline constexpr const char* kSageMode = "SAGE_MODE";
inline constexpr const char* kKcm = "KCM";
inline constexpr const char* kSixPaths = "SIX_PATHS";
inline constexpr const char* kMangekyo = "MANGEKYO";
inline constexpr const char* kSusanoo = "SUSANOO";
inline constexpr const char* kFullSusanoo = "FULL_SUSANOO";
inline constexpr const char* kRinnegan = "RINNEGAN";
inline constexpr const char* kBurn = "BURN";
inline constexpr const char* kAmaterasu = "AMATERASU";
inline constexpr const char* kBleed = "BLEED";
inline constexpr const char* kPoison = "POISON";
inline constexpr const char* kParalyze = "PARALYZE";
inline constexpr const char* kStun = "STUN";
inline constexpr const char* kRoot = "ROOT";
inline constexpr const char* kSeal = "SEAL";
inline constexpr const char* kWeaken = "WEAKEN";
inline constexpr const char* kConfuse = "CONFUSE";
inline constexpr const char* kGenjutsuConfuse = "GENJUTSU_CONFUSE";
inline constexpr const char* kVulnerable = "VULNERABLE";
inline constexpr const char* kDodge = "DODGE";
inline constexpr const char* kPhantomEvasion = "PHANTOM_EVASION";
inline constexpr const char* kPhantomDraw = "PHANTOM_DRAW";
inline constexpr const char* kIzanami = "IZANAMI";
inline constexpr const char* kMeteor = "METEOR";
inline constexpr const char* kStealth = "STEALTH";
inline constexpr const char* kIntangible = "INTANGIBLE";
inline constexpr const char* kCharge = "CHARGE";
inline constexpr const char* kCloud = "RAIN_CLOUD";
inline constexpr const char* kChakraPerTurn = "CHAKRA_PER_TURN";
inline constexpr const char* kBlockPerTurn = "BLOCK_PER_TURN";
inline constexpr const char* kDrawPerTurn = "DRAW_PER_TURN";
inline constexpr const char* kSelfDamagePerTurn = "SELF_DAMAGE_PER_TURN";
inline constexpr const char* kNaturePerTurn = "NATURE_PER_TURN";
inline constexpr const char* kBijuuPerTurn = "BIJUU_PER_TURN";
inline constexpr const char* kAllDamageFlat = "ALL_DAMAGE_FLAT";
inline constexpr const char* kTaijutsuFlat = "TAIJUTSU_FLAT";
inline constexpr const char* kNinjutsuFlat = "NINJUTSU_FLAT";
inline constexpr const char* kDamageTakenMultiplier = "DAMAGE_TAKEN_MULT";
inline constexpr const char* kAccuracy = "ACCURACY";
inline constexpr const char* kCounterDamage = "COUNTER_DAMAGE";
inline constexpr const char* kReflectPercent = "REFLECT_PERCENT";
inline constexpr const char* kHealPerTurn = "HEAL_PER_TURN";
inline constexpr const char* kLostSanity = "LOST_SANITY";
inline constexpr const char* kChakraLock = "CHAKRA_LOCK";
inline constexpr const char* kBind = "BIND";
inline constexpr const char* kFear = "FEAR";
inline constexpr const char* kGuard = "GUARD";
inline constexpr const char* kSpeed = "SPEED";
inline constexpr const char* kControlImmunity = "CONTROL_IMMUNITY";
inline constexpr const char* kSharingan = "SHARINGAN";
} // namespace status

struct Condition {
	std::string type;
	std::string key;
	int min = 0;
	int value = 0;
	bool negate = false;
};

struct CostRule {
	Condition condition;
	int delta = 0;
	bool overrideCost = false;
	int overrideValue = 0;
	bool consumeClone = false;
	std::string consumeStatus;
	int consumeStacks = 0;
};

} // namespace naruto
