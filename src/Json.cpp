#include "naruto/Json.hpp"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

namespace naruto {

namespace {

[[noreturn]] void fail(const std::string& message, std::size_t line, std::size_t column) {
	throw JsonError(message, line, column);
}

bool isWhitespace(char c) {
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

int hexValue(char c) {
	if(c >= '0' && c <= '9') {
		return c - '0';
	}
	if(c >= 'a' && c <= 'f') {
		return c - 'a' + 10;
	}
	if(c >= 'A' && c <= 'F') {
		return c - 'A' + 10;
	}
	return -1;
}

void appendUtf8(std::string& out, std::uint32_t codePoint) {
	if(codePoint <= 0x7F) {
		out.push_back(static_cast<char>(codePoint));
	} else if(codePoint <= 0x7FF) {
		out.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
		out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
	} else if(codePoint <= 0xFFFF) {
		out.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
		out.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
		out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
	} else if(codePoint <= 0x10FFFF) {
		out.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
		out.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
		out.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
		out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
	} else {
		fail("invalid Unicode code point", 1, 1);
	}
}

class Parser {
public:
	explicit Parser(std::string_view text) : text_(text) {}

	Json parse() {
		skipWhitespace();
		Json value = parseValue(0);
		skipWhitespace();
		if(pos_ != text_.size()) {
			error("trailing characters after top-level JSON value");
		}
		return value;
	}

private:
	std::string_view text_;
	std::size_t pos_ = 0;

	void skipWhitespace() {
		while(pos_ < text_.size() && isWhitespace(text_[pos_])) {
			++pos_;
		}
	}

	[[noreturn]] void error(const std::string& message) const {
		std::size_t line = 1;
		std::size_t column = 1;
		for(std::size_t i = 0; i < pos_ && i < text_.size(); ++i) {
			if(text_[i] == '\n') {
				++line;
				column = 1;
			} else {
				++column;
			}
		}
		fail(message, line, column);
	}

	char peek() const {
		if(pos_ >= text_.size()) {
			error("unexpected end of JSON input");
		}
		return text_[pos_];
	}

	char take() {
		char c = peek();
		++pos_;
		return c;
	}

	void expect(char expected) {
		if(take() != expected) {
			error(std::string("expected '") + expected + "'");
		}
	}

	Json parseValue(int depth) {
		if(depth > 256) {
			error("JSON nesting is too deep");
		}
		skipWhitespace();
		if(pos_ >= text_.size()) {
			error("unexpected end of JSON input");
		}
		switch(text_[pos_]) {
		case '{':
			return parseObject(depth);
		case '[':
			return parseArray(depth);
		case '"':
			return Json(parseString());
		case 't':
			consumeLiteral("true");
			return Json(true);
		case 'f':
			consumeLiteral("false");
			return Json(false);
		case 'n':
			consumeLiteral("null");
			return Json();
		default:
			if(text_[pos_] == '-' || (text_[pos_] >= '0' && text_[pos_] <= '9')) {
				return Json(parseNumber());
			}
			error("unexpected character while parsing a JSON value");
		}
	}

	void consumeLiteral(const char* literal) {
		for(const char* p = literal; *p != '\0'; ++p) {
			if(pos_ >= text_.size() || text_[pos_] != *p) {
				error(std::string("invalid literal, expected ") + literal);
			}
			++pos_;
		}
	}

	Json parseObject(int depth) {
		expect('{');
		Json::Object object;
		skipWhitespace();
		if(pos_ < text_.size() && text_[pos_] == '}') {
			++pos_;
			return Json(std::move(object));
		}
		while(true) {
			skipWhitespace();
			if(pos_ >= text_.size() || text_[pos_] != '"') {
				error("object key must be a string");
			}
			std::string key = parseString();
			skipWhitespace();
			expect(':');
			Json value = parseValue(depth + 1);
			if(!object.emplace(key, std::move(value)).second) {
				error("duplicate object key: " + key);
			}
			skipWhitespace();
			char delimiter = take();
			if(delimiter == '}') {
				break;
			}
			if(delimiter != ',') {
				error("expected ',' or '}' in object");
			}
		}
		return Json(std::move(object));
	}

	Json parseArray(int depth) {
		expect('[');
		Json::Array array;
		skipWhitespace();
		if(pos_ < text_.size() && text_[pos_] == ']') {
			++pos_;
			return Json(std::move(array));
		}
		while(true) {
			array.push_back(parseValue(depth + 1));
			skipWhitespace();
			char delimiter = take();
			if(delimiter == ']') {
				break;
			}
			if(delimiter != ',') {
				error("expected ',' or ']' in array");
			}
		}
		return Json(std::move(array));
	}

	std::string parseString() {
		expect('"');
		std::string out;
		while(true) {
			if(pos_ >= text_.size()) {
				error("unterminated string");
			}
			char c = take();
			if(c == '"') {
				break;
			}
			if(static_cast<unsigned char>(c) < 0x20) {
				error("unescaped control character in string");
			}
			if(c != '\\') {
				out.push_back(c);
				continue;
			}
			char escape = take();
			switch(escape) {
			case '"':
				out.push_back('"');
				break;
			case '\\':
				out.push_back('\\');
				break;
			case '/':
				out.push_back('/');
				break;
			case 'b':
				out.push_back('\b');
				break;
			case 'f':
				out.push_back('\f');
				break;
			case 'n':
				out.push_back('\n');
				break;
			case 'r':
				out.push_back('\r');
				break;
			case 't':
				out.push_back('\t');
				break;
			case 'u': {
				std::uint32_t codePoint = parseHex4();
				if(codePoint >= 0xD800 && codePoint <= 0xDBFF) {
					if(pos_ + 1 >= text_.size() || text_[pos_] != '\\' || text_[pos_ + 1] != 'u') {
						error("high surrogate must be followed by a low surrogate");
					}
					pos_ += 2;
					std::uint32_t low = parseHex4();
					if(low < 0xDC00 || low > 0xDFFF) {
						error("invalid low surrogate");
					}
					codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (low - 0xDC00);
				} else if(codePoint >= 0xDC00 && codePoint <= 0xDFFF) {
					error("unexpected low surrogate");
				}
				appendUtf8(out, codePoint);
				break;
			}
			default:
				error("invalid escape sequence in string");
			}
		}
		return out;
	}

	std::uint32_t parseHex4() {
		std::uint32_t value = 0;
		for(int i = 0; i < 4; ++i) {
			if(pos_ >= text_.size()) {
				error("truncated \\u escape");
			}
			int digit = hexValue(text_[pos_++]);
			if(digit < 0) {
				error("invalid hex digit in \\u escape");
			}
			value = (value << 4) | static_cast<std::uint32_t>(digit);
		}
		return value;
	}

	double parseNumber() {
		std::size_t start = pos_;
		if(peek() == '-') {
			++pos_;
		}
		if(pos_ >= text_.size()) {
			error("truncated number");
		}
		if(text_[pos_] == '0') {
			++pos_;
		} else if(text_[pos_] >= '1' && text_[pos_] <= '9') {
			while(pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
				++pos_;
			}
		} else {
			error("invalid number");
		}
		if(pos_ < text_.size() && text_[pos_] == '.') {
			++pos_;
			if(pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') {
				error("fractional part must contain at least one digit");
			}
			while(pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
				++pos_;
			}
		}
		if(pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
			++pos_;
			if(pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) {
				++pos_;
			}
			if(pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') {
				error("exponent must contain at least one digit");
			}
			while(pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
				++pos_;
			}
		}
		std::string token(text_.substr(start, pos_ - start));
		char* end = nullptr;
		double value = std::strtod(token.c_str(), &end);
		if(end == token.c_str() || *end != '\0' || !std::isfinite(value)) {
			error("number is out of range");
		}
		return value;
	}
};

void dumpString(const std::string& value, std::ostream& out) {
	out << '"';
	for(unsigned char c : value) {
		switch(c) {
		case '"':
			out << "\\\"";
			break;
		case '\\':
			out << "\\\\";
			break;
		case '\b':
			out << "\\b";
			break;
		case '\f':
			out << "\\f";
			break;
		case '\n':
			out << "\\n";
			break;
		case '\r':
			out << "\\r";
			break;
		case '\t':
			out << "\\t";
			break;
		default:
			if(c < 0x20) {
				out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c) << std::dec
					<< std::setfill(' ');
			} else {
				out << static_cast<char>(c);
			}
		}
	}
	out << '"';
}

void dumpValue(const Json& value, std::ostream& out, int indent, int depth) {
	auto newline = [&](int level) {
		if(indent > 0) {
			out << '\n' << std::string(static_cast<std::size_t>(indent * level), ' ');
		}
	};
	switch(value.type()) {
	case Json::Type::Null:
		out << "null";
		break;
	case Json::Type::Boolean:
		out << (value.asBool() ? "true" : "false");
		break;
	case Json::Type::Number: {
		double number = value.asDouble();
		if(std::floor(number) == number && std::fabs(number) < 9.0e15) {
			out << static_cast<std::int64_t>(number);
		} else {
			out << std::setprecision(std::numeric_limits<double>::max_digits10) << number;
		}
		break;
	}
	case Json::Type::String:
		dumpString(value.asString(), out);
		break;
	case Json::Type::Array: {
		const Json::Array& array = value.asArray();
		out << '[';
		for(std::size_t i = 0; i < array.size(); ++i) {
			if(i != 0) {
				out << ',';
			}
			newline(depth + 1);
			dumpValue(array[i], out, indent, depth + 1);
		}
		if(!array.empty()) {
			newline(depth);
		}
		out << ']';
		break;
	}
	case Json::Type::Object: {
		const Json::Object& object = value.asObject();
		out << '{';
		bool first = true;
		for(const auto& entry : object) {
			if(!first) {
				out << ',';
			}
			first = false;
			newline(depth + 1);
			dumpString(entry.first, out);
			out << (indent > 0 ? ": " : ":");
			dumpValue(entry.second, out, indent, depth + 1);
		}
		if(!object.empty()) {
			newline(depth);
		}
		out << '}';
		break;
	}
	}
}

} // namespace

JsonError::JsonError(const std::string& message, std::size_t line, std::size_t column)
	: std::runtime_error(message + " (line " + std::to_string(line) + ", column " + std::to_string(column) + ")"),
	  line_(line),
	  column_(column) {}

Json::Json() = default;
Json::Json(std::nullptr_t) : type_(Type::Null) {}
Json::Json(bool value) : type_(Type::Boolean), bool_(value) {}
Json::Json(int value) : type_(Type::Number), number_(static_cast<double>(value)) {}
Json::Json(std::int64_t value) : type_(Type::Number), number_(static_cast<double>(value)) {}
Json::Json(double value) : type_(Type::Number), number_(value) {}
Json::Json(const char* value) : type_(Type::String), string_(value == nullptr ? "" : value) {}
Json::Json(std::string value) : type_(Type::String), string_(std::move(value)) {}
Json::Json(Array value) : type_(Type::Array), array_(std::move(value)) {}
Json::Json(Object value) : type_(Type::Object), object_(std::move(value)) {}

Json Json::array() {
	Json value;
	value.type_ = Type::Array;
	return value;
}

Json Json::object() {
	Json value;
	value.type_ = Type::Object;
	return value;
}

bool Json::asBool(bool fallback) const {
	if(type_ == Type::Boolean) {
		return bool_;
	}
	if(type_ == Type::Number) {
		return number_ != 0.0;
	}
	return fallback;
}

double Json::asDouble(double fallback) const {
	if(type_ == Type::Number) {
		return number_;
	}
	if(type_ == Type::Boolean) {
		return bool_ ? 1.0 : 0.0;
	}
	return fallback;
}

std::int64_t Json::asInt(std::int64_t fallback) const {
	if(type_ == Type::Number) {
		return static_cast<std::int64_t>(number_);
	}
	if(type_ == Type::Boolean) {
		return bool_ ? 1 : 0;
	}
	return fallback;
}

const std::string& Json::asString() const {
	if(type_ != Type::String) {
		throw std::logic_error("Json value is not a string");
	}
	return string_;
}

const Json::Array& Json::asArray() const {
	if(type_ != Type::Array) {
		throw std::logic_error("Json value is not an array");
	}
	return array_;
}

Json::Array& Json::asArray() {
	if(type_ != Type::Array) {
		throw std::logic_error("Json value is not an array");
	}
	return array_;
}

const Json::Object& Json::asObject() const {
	if(type_ != Type::Object) {
		throw std::logic_error("Json value is not an object");
	}
	return object_;
}

Json::Object& Json::asObject() {
	if(type_ != Type::Object) {
		throw std::logic_error("Json value is not an object");
	}
	return object_;
}

bool Json::contains(const std::string& key) const {
	return type_ == Type::Object && object_.find(key) != object_.end();
}

const Json& Json::at(const std::string& key) const {
	if(type_ != Type::Object) {
		throw std::logic_error("Json value is not an object");
	}
	auto it = object_.find(key);
	if(it == object_.end()) {
		throw std::out_of_range("missing JSON key: " + key);
	}
	return it->second;
}

const Json& Json::at(std::size_t index) const {
	if(type_ != Type::Array) {
		throw std::logic_error("Json value is not an array");
	}
	if(index >= array_.size()) {
		throw std::out_of_range("JSON array index out of range");
	}
	return array_[index];
}

void Json::set(std::string key, Json value) {
	if(type_ != Type::Object) {
		type_ = Type::Object;
		object_.clear();
	}
	object_[std::move(key)] = std::move(value);
}

void Json::push(Json value) {
	if(type_ != Type::Array) {
		type_ = Type::Array;
		array_.clear();
	}
	array_.push_back(std::move(value));
}

std::size_t Json::size() const noexcept {
	if(type_ == Type::Array) {
		return array_.size();
	}
	if(type_ == Type::Object) {
		return object_.size();
	}
	return 0;
}

const Json* Json::find(const std::string& key) const {
	if(type_ != Type::Object) {
		return nullptr;
	}
	auto it = object_.find(key);
	return it == object_.end() ? nullptr : &it->second;
}

Json Json::parse(std::string_view text) {
	return Parser(text).parse();
}

Json Json::parse(const std::string& text) {
	return parse(std::string_view(text));
}

Json Json::fromFile(const std::string& path) {
	std::ifstream input(path, std::ios::binary);
	if(!input) {
		throw std::runtime_error("cannot open JSON file: " + path);
	}
	std::ostringstream buffer;
	buffer << input.rdbuf();
	if(!input.good() && !input.eof()) {
		throw std::runtime_error("failed while reading JSON file: " + path);
	}
	return parse(buffer.str());
}

std::string Json::dump(int indent) const {
	std::ostringstream out;
	dumpValue(*this, out, indent, 0);
	return out.str();
}

} // namespace naruto
