#include "naruto/Types.hpp"

#include <array>
#include <utility>

namespace naruto {

namespace {

std::string normalizeEnumToken(std::string_view value) {
	std::string token = trim(value);
	for(char& c : token) {
		if(c == '-' || c == ' ') {
			c = '_';
		}
	}
	return toUpper(token);
}

template <typename T, std::size_t N>
std::optional<T> lookup(const std::array<std::pair<std::string_view, T>, N>& table, std::string_view value) {
	const std::string token = normalizeEnumToken(value);
	for(const auto& entry : table) {
		if(entry.first == token) {
			return entry.second;
		}
	}
	return std::nullopt;
}

constexpr std::array<std::pair<std::string_view, Clan>, 5> kClans = {{
	{"BASE", Clan::Base},
	{"UZUMAKI", Clan::Uzumaki},
	{"UCHIHA", Clan::Uchiha},
	{"SUMMON", Clan::Summon},
	{"SCROLL", Clan::Scroll},
}};

constexpr std::array<std::pair<std::string_view, CardType>, 7> kCardTypes = {{
	{"TAIJUTSU", CardType::Taijutsu},
	{"NINJUTSU", CardType::Ninjutsu},
	{"GENJUTSU", CardType::Genjutsu},
	{"TOOL", CardType::Tool},
	{"FORM", CardType::Form},
	{"SUMMON", CardType::Summon},
	{"SCROLL", CardType::Scroll},
}};

constexpr std::array<std::pair<std::string_view, Element>, 14> kElements = {{
	{"NONE", Element::None},
	{"FIRE", Element::Fire},
	{"WIND", Element::Wind},
	{"LIGHTNING", Element::Lightning},
	{"EARTH", Element::Earth},
	{"WATER", Element::Water},
	{"YIN", Element::Yin},
	{"YANG", Element::Yang},
	{"NATURE", Element::Nature},
	{"BIJUU", Element::Bijuu},
	{"SPACE_TIME", Element::SpaceTime},
	{"SIX_PATHS", Element::SixPaths},
	{"GRAVITY", Element::Gravity},
	{"REPULSION", Element::Repulsion},
}};

} // namespace

std::string toString(Clan value) {
	switch(value) {
	case Clan::Base:
		return "BASE";
	case Clan::Uzumaki:
		return "UZUMAKI";
	case Clan::Uchiha:
		return "UCHIHA";
	case Clan::Summon:
		return "SUMMON";
	case Clan::Scroll:
		return "SCROLL";
	}
	return "BASE";
}

std::string toString(CardType value) {
	switch(value) {
	case CardType::Taijutsu:
		return "TAIJUTSU";
	case CardType::Ninjutsu:
		return "NINJUTSU";
	case CardType::Genjutsu:
		return "GENJUTSU";
	case CardType::Tool:
		return "TOOL";
	case CardType::Form:
		return "FORM";
	case CardType::Summon:
		return "SUMMON";
	case CardType::Scroll:
		return "SCROLL";
	}
	return "NINJUTSU";
}

std::string toString(Element value) {
	switch(value) {
	case Element::None:
		return "NONE";
	case Element::Fire:
		return "FIRE";
	case Element::Wind:
		return "WIND";
	case Element::Lightning:
		return "LIGHTNING";
	case Element::Earth:
		return "EARTH";
	case Element::Water:
		return "WATER";
	case Element::Yin:
		return "YIN";
	case Element::Yang:
		return "YANG";
	case Element::Nature:
		return "NATURE";
	case Element::Bijuu:
		return "BIJUU";
	case Element::SpaceTime:
		return "SPACE_TIME";
	case Element::SixPaths:
		return "SIX_PATHS";
	case Element::Gravity:
		return "GRAVITY";
	case Element::Repulsion:
		return "REPULSION";
	}
	return "NONE";
}

std::string toString(Phase value) {
	switch(value) {
	case Phase::NotStarted:
		return "NOT_STARTED";
	case Phase::PlayerTurn:
		return "PLAYER_TURN";
	case Phase::EnemyTurn:
		return "ENEMY_TURN";
	case Phase::Victory:
		return "VICTORY";
	case Phase::Defeat:
		return "DEFEAT";
	}
	return "NOT_STARTED";
}

std::optional<Clan> clanFromString(std::string_view value) {
	if(value == "通用") {
		return Clan::Base;
	}
	if(value == "漩涡") {
		return Clan::Uzumaki;
	}
	if(value == "宇智波") {
		return Clan::Uchiha;
	}
	if(value == "通灵兽") {
		return Clan::Summon;
	}
	if(value == "秘卷") {
		return Clan::Scroll;
	}
	return lookup(kClans, value);
}

std::optional<CardType> cardTypeFromString(std::string_view value) {
	if(value == "体术") {
		return CardType::Taijutsu;
	}
	if(value == "忍术") {
		return CardType::Ninjutsu;
	}
	if(value == "幻术") {
		return CardType::Genjutsu;
	}
	if(value == "忍具") {
		return CardType::Tool;
	}
	if(value == "形态") {
		return CardType::Form;
	}
	if(value == "通灵兽") {
		return CardType::Summon;
	}
	if(value == "秘卷") {
		return CardType::Scroll;
	}
	return lookup(kCardTypes, value);
}

std::optional<Element> elementFromString(std::string_view value) {
	if(value == "无") {
		return Element::None;
	}
	if(value == "火") {
		return Element::Fire;
	}
	if(value == "风") {
		return Element::Wind;
	}
	if(value == "雷") {
		return Element::Lightning;
	}
	if(value == "土") {
		return Element::Earth;
	}
	if(value == "水") {
		return Element::Water;
	}
	if(value == "阴") {
		return Element::Yin;
	}
	if(value == "阳") {
		return Element::Yang;
	}
	if(value == "自然") {
		return Element::Nature;
	}
	if(value == "尾兽") {
		return Element::Bijuu;
	}
	if(value == "时空") {
		return Element::SpaceTime;
	}
	if(value == "六道") {
		return Element::SixPaths;
	}
	if(value == "引力") {
		return Element::Gravity;
	}
	if(value == "斥力") {
		return Element::Repulsion;
	}
	return lookup(kElements, value);
}

std::string toUpper(std::string_view value) {
	std::string out(value);
	for(char& c : out) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return out;
}

std::string toLower(std::string_view value) {
	std::string out(value);
	for(char& c : out) {
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return out;
}

std::string trim(std::string_view value) {
	std::size_t begin = 0;
	std::size_t end = value.size();
	while(begin < end && std::isspace(static_cast<unsigned char>(value[begin])) != 0) {
		++begin;
	}
	while(end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
		--end;
	}
	return std::string(value.substr(begin, end - begin));
}

} // namespace naruto
