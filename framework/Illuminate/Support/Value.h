#pragma once
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <iomanip>
#include <initializer_list>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace Illuminate::Support {

class Value {
public:
    enum class Type { Null, Bool, Int, Float, String, Array, Object };

    Value() = default;
    Value(std::nullptr_t) {}
    Value(bool value) : type_(Type::Bool), bool_(value) {}
    template <class T, std::enable_if_t<std::is_integral_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, bool>, int> = 0>
    Value(T value) : type_(Type::Int), int_(static_cast<long long>(value)) {}
    Value(float value) : type_(Type::Float), float_(value) {}
    Value(double value) : type_(Type::Float), float_(value) {}
    Value(const char* value) : type_(Type::String), string_(value ? value : "") {}
    Value(std::string value) : type_(Type::String), string_(std::move(value)) {}

    static Value array() { Value v; v.type_ = Type::Array; return v; }
    static Value object() { Value v; v.type_ = Type::Object; return v; }
    static Value array(std::initializer_list<Value> items) {
        Value v = array();
        v.array_.assign(items.begin(), items.end());
        return v;
    }
    static Value parse(const std::string& json);

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isInt() const { return type_ == Type::Int; }
    bool isFloat() const { return type_ == Type::Float; }
    bool isNumber() const { return type_ == Type::Int || type_ == Type::Float; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    bool asBool() const { return truthy(); }
    long long asInt() const {
        switch (type_) {
            case Type::Int: return int_;
            case Type::Float: return static_cast<long long>(float_);
            case Type::Bool: return bool_ ? 1 : 0;
            case Type::String: { try { return std::stoll(string_); } catch (...) { return 0; } }
            default: return 0;
        }
    }
    double asDouble() const {
        switch (type_) {
            case Type::Int: return static_cast<double>(int_);
            case Type::Float: return float_;
            case Type::Bool: return bool_ ? 1.0 : 0.0;
            case Type::String: { try { return std::stod(string_); } catch (...) { return 0.0; } }
            default: return 0.0;
        }
    }
    const std::string& asString() const {
        static const std::string empty;
        return type_ == Type::String ? string_ : empty;
    }
    std::string toString() const {
        switch (type_) {
            case Type::Null: return "";
            case Type::Bool: return bool_ ? "1" : "";
            case Type::Int: return std::to_string(int_);
            case Type::Float: return formatFloat(float_);
            case Type::String: return string_;
            case Type::Array:
            case Type::Object: return dump();
        }
        return "";
    }
    bool truthy() const {
        switch (type_) {
            case Type::Null: return false;
            case Type::Bool: return bool_;
            case Type::Int: return int_ != 0;
            case Type::Float: return float_ != 0.0;
            case Type::String: return !string_.empty();
            case Type::Array: return !array_.empty();
            case Type::Object: return !object_.empty();
        }
        return false;
    }
    bool empty() const { return !truthy(); }
    std::size_t size() const {
        switch (type_) {
            case Type::Array: return array_.size();
            case Type::Object: return object_.size();
            case Type::String: return string_.size();
            default: return 0;
        }
    }

    std::vector<Value>& items() { return array_; }
    const std::vector<Value>& items() const { return array_; }
    std::map<std::string, Value>& entries() { return object_; }
    const std::map<std::string, Value>& entries() const { return object_; }

    bool has(const std::string& key) const { return type_ == Type::Object && object_.find(key) != object_.end(); }
    bool contains(const Value& value) const {
        if (type_ == Type::Array) {
            for (const auto& item : array_) if (item == value) return true;
            return false;
        }
        if (type_ == Type::Object) {
            for (const auto& entry : object_) if (entry.second == value) return true;
            return false;
        }
        return false;
    }
    void push(Value value) {
        if (type_ != Type::Array) { type_ = Type::Array; array_.clear(); }
        array_.push_back(std::move(value));
    }
    void remove(const std::string& key) { if (type_ == Type::Object) object_.erase(key); }

    Value& operator[](const std::string& key) {
        if (type_ != Type::Object) { type_ = Type::Object; object_.clear(); }
        return object_[key];
    }
    const Value& operator[](const std::string& key) const {
        static const Value nullValue;
        if (type_ != Type::Object) return nullValue;
        auto it = object_.find(key);
        return it == object_.end() ? nullValue : it->second;
    }
    Value& operator[](const char* key) { return (*this)[std::string(key ? key : "")]; }
    const Value& operator[](const char* key) const { return (*this)[std::string(key ? key : "")]; }
    template <class T, std::enable_if_t<std::is_integral_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, bool>, int> = 0>
    Value& operator[](T index) {
        if (type_ != Type::Array) { type_ = Type::Array; array_.clear(); }
        auto position = static_cast<std::size_t>(index);
        if (position >= array_.size()) array_.resize(position + 1);
        return array_[position];
    }
    template <class T, std::enable_if_t<std::is_integral_v<std::decay_t<T>> && !std::is_same_v<std::decay_t<T>, bool>, int> = 0>
    const Value& operator[](T index) const {
        static const Value nullValue;
        auto position = static_cast<std::size_t>(index);
        return type_ == Type::Array && position < array_.size() ? array_[position] : nullValue;
    }

    bool operator==(const Value& other) const {
        if (isNumber() && other.isNumber()) return asDouble() == other.asDouble();
        if (type_ != other.type_) return toString() == other.toString();
        switch (type_) {
            case Type::Null: return true;
            case Type::Bool: return bool_ == other.bool_;
            case Type::Int: return int_ == other.int_;
            case Type::Float: return float_ == other.float_;
            case Type::String: return string_ == other.string_;
            default: return dump() == other.dump();
        }
    }
    bool operator!=(const Value& other) const { return !(*this == other); }

    std::string dump(int indent = -1) const {
        std::string out;
        dumpTo(out, indent, 0);
        return out;
    }
    void dumpTo(std::string& out, int indent, int depth) const;
    static std::string escapeString(const std::string& value);

private:
    static std::string formatFloat(double value) {
        if (std::isfinite(value) && std::floor(value) == value && std::fabs(value) < 1e15)
            return std::to_string(static_cast<long long>(value));
        std::ostringstream stream;
        stream << std::setprecision(15) << value;
        return stream.str();
    }

    Type type_ = Type::Null;
    bool bool_ = false;
    long long int_ = 0;
    double float_ = 0.0;
    std::string string_;
    std::vector<Value> array_;
    std::map<std::string, Value> object_;
};

inline std::string Value::escapeString(const std::string& value) {
    std::string out = "\"";
    for (unsigned char c : value) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (c < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
                    out += buffer;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
    return out;
}

inline void Value::dumpTo(std::string& out, int indent, int depth) const {
    auto newline = [&](int level) {
        if (indent >= 0) {
            out += '\n';
            out.append(static_cast<std::size_t>(indent) * static_cast<std::size_t>(level), ' ');
        }
    };
    switch (type_) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += bool_ ? "true" : "false"; break;
        case Type::Int: out += std::to_string(int_); break;
        case Type::Float: out += formatFloat(float_); break;
        case Type::String: out += escapeString(string_); break;
        case Type::Array: {
            out += '[';
            bool first = true;
            for (const auto& item : array_) {
                if (!first) out += ',';
                first = false;
                newline(depth + 1);
                item.dumpTo(out, indent, depth + 1);
            }
            if (!array_.empty()) newline(depth);
            out += ']';
            break;
        }
        case Type::Object: {
            out += '{';
            bool first = true;
            for (const auto& entry : object_) {
                if (!first) out += ',';
                first = false;
                newline(depth + 1);
                out += escapeString(entry.first);
                out += indent >= 0 ? ": " : ":";
                entry.second.dumpTo(out, indent, depth + 1);
            }
            if (!object_.empty()) newline(depth);
            out += '}';
            break;
        }
    }
}

namespace detail {

inline void skipWhitespace(const std::string& source, std::size_t& index) {
    while (index < source.size() && std::isspace(static_cast<unsigned char>(source[index]))) ++index;
}

inline void appendUtf8(std::string& out, unsigned int codePoint) {
    if (codePoint <= 0x7F) {
        out += static_cast<char>(codePoint);
    } else if (codePoint <= 0x7FF) {
        out += static_cast<char>(0xC0 | (codePoint >> 6));
        out += static_cast<char>(0x80 | (codePoint & 0x3F));
    } else {
        out += static_cast<char>(0xE0 | (codePoint >> 12));
        out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (codePoint & 0x3F));
    }
}

inline unsigned int readHex4(const std::string& source, std::size_t& index) {
    unsigned int value = 0;
    for (int i = 0; i < 4 && index < source.size(); ++i) {
        char c = source[index++];
        value <<= 4;
        if (c >= '0' && c <= '9') value |= static_cast<unsigned int>(c - '0');
        else if (c >= 'a' && c <= 'f') value |= static_cast<unsigned int>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') value |= static_cast<unsigned int>(c - 'A' + 10);
    }
    return value;
}

inline std::string parseJsonString(const std::string& source, std::size_t& index) {
    ++index;
    std::string out;
    while (index < source.size()) {
        char c = source[index++];
        if (c == '"') return out;
        if (c == '\\' && index < source.size()) {
            char escape = source[index++];
            switch (escape) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': appendUtf8(out, readHex4(source, index)); break;
                default: out += escape;
            }
        } else {
            out += c;
        }
    }
    return out;
}

inline Value parseJsonValue(const std::string& source, std::size_t& index);

inline Value parseJsonNumber(const std::string& source, std::size_t& index) {
    std::size_t start = index;
    bool isFloat = false;
    if (source[index] == '-') ++index;
    while (index < source.size() && std::isdigit(static_cast<unsigned char>(source[index]))) ++index;
    if (index < source.size() && source[index] == '.') {
        isFloat = true;
        ++index;
        while (index < source.size() && std::isdigit(static_cast<unsigned char>(source[index]))) ++index;
    }
    if (index < source.size() && (source[index] == 'e' || source[index] == 'E')) {
        isFloat = true;
        ++index;
        if (index < source.size() && (source[index] == '+' || source[index] == '-')) ++index;
        while (index < source.size() && std::isdigit(static_cast<unsigned char>(source[index]))) ++index;
    }
    std::string token = source.substr(start, index - start);
    if (isFloat) return Value(std::stod(token));
    return Value(std::stoll(token));
}

inline Value parseJsonValue(const std::string& source, std::size_t& index) {
    skipWhitespace(source, index);
    if (index >= source.size()) return Value();
    char c = source[index];
    if (c == '{') {
        ++index;
        Value object = Value::object();
        skipWhitespace(source, index);
        if (index < source.size() && source[index] == '}') { ++index; return object; }
        while (index < source.size()) {
            skipWhitespace(source, index);
            if (source[index] != '"') break;
            std::string key = parseJsonString(source, index);
            skipWhitespace(source, index);
            if (index < source.size() && source[index] == ':') ++index;
            object[key] = parseJsonValue(source, index);
            skipWhitespace(source, index);
            if (index < source.size() && source[index] == ',') { ++index; continue; }
            if (index < source.size() && source[index] == '}') { ++index; break; }
            break;
        }
        return object;
    }
    if (c == '[') {
        ++index;
        Value array = Value::array();
        skipWhitespace(source, index);
        if (index < source.size() && source[index] == ']') { ++index; return array; }
        while (index < source.size()) {
            array.push(parseJsonValue(source, index));
            skipWhitespace(source, index);
            if (index < source.size() && source[index] == ',') { ++index; continue; }
            if (index < source.size() && source[index] == ']') { ++index; break; }
            break;
        }
        return array;
    }
    if (c == '"') return Value(parseJsonString(source, index));
    if (c == 't' && source.compare(index, 4, "true") == 0) { index += 4; return Value(true); }
    if (c == 'f' && source.compare(index, 5, "false") == 0) { index += 5; return Value(false); }
    if (c == 'n' && source.compare(index, 4, "null") == 0) { index += 4; return Value(); }
    return parseJsonNumber(source, index);
}

}

inline Value Value::parse(const std::string& json) {
    std::size_t index = 0;
    Value value = detail::parseJsonValue(json, index);
    return value;
}

}
