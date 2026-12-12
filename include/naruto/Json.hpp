#pragma once

// Minimal dependency-free JSON DOM used by the data-driven card loader.
// Keeping this in-tree means the battle engine can be built offline with only
// a C++17 compiler; pybind11 is the single optional external dependency.

#include <cstddef>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace naruto {

class JsonError : public std::runtime_error {
public:
	JsonError(const std::string& message, std::size_t line, std::size_t column);

	std::size_t line() const noexcept { return line_; }
	std::size_t column() const noexcept { return column_; }

private:
	std::size_t line_;
	std::size_t column_;
};

class Json {
public:
	enum class Type { Null, Boolean, Number, String, Array, Object };

	using Array = std::vector<Json>;
	using Object = std::map<std::string, Json>;

	Json();
	Json(std::nullptr_t);
	Json(bool value);
	Json(int value);
	Json(std::int64_t value);
	Json(double value);
	Json(const char* value);
	Json(std::string value);
	Json(Array value);
	Json(Object value);

	static Json array();
	static Json object();

	Type type() const noexcept { return type_; }
	bool isNull() const noexcept { return type_ == Type::Null; }
	bool isBool() const noexcept { return type_ == Type::Boolean; }
	bool isNumber() const noexcept { return type_ == Type::Number; }
	bool isString() const noexcept { return type_ == Type::String; }
	bool isArray() const noexcept { return type_ == Type::Array; }
	bool isObject() const noexcept { return type_ == Type::Object; }

	bool asBool(bool fallback = false) const;
	double asDouble(double fallback = 0.0) const;
	std::int64_t asInt(std::int64_t fallback = 0) const;
	const std::string& asString() const;
	const Array& asArray() const;
	Array& asArray();
	const Object& asObject() const;
	Object& asObject();

	bool contains(const std::string& key) const;
	const Json& at(const std::string& key) const;
	const Json& at(std::size_t index) const;
	const Json& operator[](const std::string& key) const { return at(key); }
	const Json& operator[](std::size_t index) const { return at(index); }

	void set(std::string key, Json value);
	void push(Json value);
	std::size_t size() const noexcept;

	const Json* find(const std::string& key) const;

	// Throws JsonError on malformed input. Duplicate object keys, trailing
	// garbage and excessive nesting are rejected rather than silently fixed.
	static Json parse(std::string_view text);
	static Json parse(const std::string& text);
	static Json fromFile(const std::string& path);

	std::string dump(int indent = 2) const;

private:
	Type type_ = Type::Null;
	bool bool_ = false;
	double number_ = 0.0;
	std::string string_;
	Array array_;
	Object object_;
};

} // namespace naruto
