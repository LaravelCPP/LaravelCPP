#pragma once
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/Support/helpers.h"

namespace Illuminate::View {

class Expression {
public:
    static Support::Value evaluate(const std::string& source, const Support::Value& scope) {
        try {
            Parser parser(source, scope);
            return parser.parse();
        } catch (...) {
            return Support::Value();
        }
    }

private:
    using Value = Support::Value;

    struct Token {
        enum class Kind { Number, String, Identifier, Variable, Operator, End };
        Kind kind;
        std::string text;
    };

    class Lexer {
    public:
        explicit Lexer(const std::string& source) : source_(source) {}
        std::vector<Token> all() {
            std::vector<Token> tokens;
            while (true) {
                Token token = next();
                tokens.push_back(token);
                if (token.kind == Token::Kind::End) break;
            }
            return tokens;
        }

    private:
        Token next() {
            while (index_ < source_.size() && std::isspace(static_cast<unsigned char>(source_[index_]))) ++index_;
            if (index_ >= source_.size()) return {Token::Kind::End, ""};

            const char c = source_[index_];
            if (c == '$') {
                ++index_;
                std::string name;
                while (index_ < source_.size() &&
                       (std::isalnum(static_cast<unsigned char>(source_[index_])) || source_[index_] == '_'))
                    name += source_[index_++];
                return {Token::Kind::Variable, name};
            }
            if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
                std::string name;
                while (index_ < source_.size() &&
                       (std::isalnum(static_cast<unsigned char>(source_[index_])) || source_[index_] == '_'))
                    name += source_[index_++];
                return {Token::Kind::Identifier, name};
            }
            if (std::isdigit(static_cast<unsigned char>(c))) {
                std::string number;
                while (index_ < source_.size() && std::isdigit(static_cast<unsigned char>(source_[index_])))
                    number += source_[index_++];
                if (index_ < source_.size() && source_[index_] == '.') {
                    number += source_[index_++];
                    while (index_ < source_.size() && std::isdigit(static_cast<unsigned char>(source_[index_])))
                        number += source_[index_++];
                }
                if (index_ < source_.size() && (source_[index_] == 'e' || source_[index_] == 'E')) {
                    number += source_[index_++];
                    if (index_ < source_.size() && (source_[index_] == '+' || source_[index_] == '-'))
                        number += source_[index_++];
                    while (index_ < source_.size() && std::isdigit(static_cast<unsigned char>(source_[index_])))
                        number += source_[index_++];
                }
                return {Token::Kind::Number, number};
            }
            if (c == '\'' || c == '"') {
                const char quote = c;
                ++index_;
                std::string text;
                while (index_ < source_.size()) {
                    char current = source_[index_++];
                    if (current == quote) break;
                    if (current == '\\' && index_ < source_.size()) {
                        char escaped = source_[index_++];
                        switch (escaped) {
                            case 'n': text += '\n'; break;
                            case 't': text += '\t'; break;
                            case 'r': text += '\r'; break;
                            default: text += escaped;
                        }
                    } else {
                        text += current;
                    }
                }
                return {Token::Kind::String, text};
            }

            static const char* threeChar[] = {"===", "!=="};
            for (const char* op : threeChar) {
                if (source_.compare(index_, 3, op) == 0) {
                    index_ += 3;
                    return {Token::Kind::Operator, op};
                }
            }
            static const char* twoChar[] = {"==", "!=", "<=", ">=", "&&", "||", "->", "=>"};
            for (const char* op : twoChar) {
                if (source_.compare(index_, 2, op) == 0) {
                    index_ += 2;
                    if (std::string(op) == "->") return {Token::Kind::Operator, "."};
                    return {Token::Kind::Operator, op};
                }
            }
            ++index_;
            return {Token::Kind::Operator, std::string(1, c)};
        }

        const std::string& source_;
        std::size_t index_ = 0;
    };

    class Parser {
    public:
        Parser(const std::string& source, const Value& scope) : scope_(scope) {
            Lexer lexer(source);
            tokens_ = lexer.all();
        }

        Value parse() { return parseTernary(); }

    private:
        const Token& peek(std::size_t offset = 0) const {
            const std::size_t index = index_ + offset;
            return index < tokens_.size() ? tokens_[index] : tokens_.back();
        }
        Token advance() {
            Token token = peek();
            if (index_ < tokens_.size()) ++index_;
            return token;
        }
        bool isOp(const std::string& op, std::size_t offset = 0) const {
            return peek(offset).kind == Token::Kind::Operator && peek(offset).text == op;
        }
        bool isWord(const std::string& word, std::size_t offset = 0) const {
            return peek(offset).kind == Token::Kind::Identifier && peek(offset).text == word;
        }
        bool matchOp(const std::string& op) {
            if (!isOp(op)) return false;
            ++index_;
            return true;
        }
        bool matchWord(const std::string& word) {
            if (!isWord(word)) return false;
            ++index_;
            return true;
        }
        void expectOp(const std::string& op) {
            if (!matchOp(op)) throw std::runtime_error("Expected [" + op + "]");
        }

        Value parseTernary() {
            Value condition = parseOr();
            if (matchOp("?")) {
                Value first = parseTernary();
                if (matchOp(":")) {
                    Value second = parseTernary();
                    return condition.truthy() ? first : second;
                }
                return condition.truthy() ? first : Value();
            }
            return condition;
        }

        Value parseOr() {
            Value left = parseAnd();
            while (isOp("||") || isWord("or")) {
                advance();
                Value right = parseAnd();
                left = Value(left.truthy() || right.truthy());
            }
            return left;
        }

        Value parseAnd() {
            Value left = parseEquality();
            while (isOp("&&") || isWord("and")) {
                advance();
                Value right = parseEquality();
                left = Value(left.truthy() && right.truthy());
            }
            return left;
        }

        Value parseEquality() {
            Value left = parseRelational();
            while (isOp("==") || isOp("===") || isOp("!=") || isOp("!==")) {
                const std::string op = advance().text;
                Value right = parseRelational();
                const bool equal = left == right;
                left = Value(op.front() == '!' ? !equal : equal);
            }
            return left;
        }

        Value parseRelational() {
            Value left = parseAdditive();
            while (isOp("<") || isOp(">") || isOp("<=") || isOp(">=")) {
                const std::string op = advance().text;
                Value right = parseAdditive();
                bool result = false;
                if (left.isNumber() && right.isNumber()) {
                    const double a = left.asDouble();
                    const double b = right.asDouble();
                    if (op == "<") result = a < b;
                    else if (op == ">") result = a > b;
                    else if (op == "<=") result = a <= b;
                    else result = a >= b;
                } else {
                    const std::string a = left.toString();
                    const std::string b = right.toString();
                    if (op == "<") result = a < b;
                    else if (op == ">") result = a > b;
                    else if (op == "<=") result = a <= b;
                    else result = a >= b;
                }
                left = Value(result);
            }
            return left;
        }

        Value parseAdditive() {
            Value left = parseMultiplicative();
            while (isOp("+") || isOp("-")) {
                const std::string op = advance().text;
                Value right = parseMultiplicative();
                if (op == "+") {
                    if (left.isNumber() && right.isNumber()) left = Value(left.asDouble() + right.asDouble());
                    else left = Value(left.toString() + right.toString());
                } else {
                    left = Value(left.asDouble() - right.asDouble());
                }
            }
            return left;
        }

        Value parseMultiplicative() {
            Value left = parseUnary();
            while (isOp("*") || isOp("/") || isOp("%")) {
                const std::string op = advance().text;
                Value right = parseUnary();
                if (op == "*") left = Value(left.asDouble() * right.asDouble());
                else if (op == "%") left = Value(static_cast<long long>(left.asInt() % (right.asInt() == 0 ? 1 : right.asInt())));
                else left = Value(right.asDouble() == 0 ? 0 : left.asDouble() / right.asDouble());
            }
            return left;
        }

        Value parseUnary() {
            if (matchOp("!")) return Value(!parseUnary().truthy());
            if (matchWord("not")) return Value(!parseUnary().truthy());
            if (matchOp("-")) return Value(-parseUnary().asDouble());
            if (matchOp("+")) return Value(parseUnary().asDouble());
            return parsePostfix();
        }

        Value parsePostfix() {
            Value value = parsePrimary();
            while (true) {
                if (isOp(".") && peek(1).kind == Token::Kind::Identifier) {
                    advance();
                    const std::string name = advance().text;
                    value = access(value, Value(name));
                } else if (matchOp("[")) {
                    Value key = parseTernary();
                    expectOp("]");
                    value = access(value, key);
                } else {
                    break;
                }
            }
            return value;
        }

        Value parsePrimary() {
            Token token = advance();
            switch (token.kind) {
                case Token::Kind::Number: {
                    if (token.text.find('.') != std::string::npos || token.text.find('e') != std::string::npos ||
                        token.text.find('E') != std::string::npos)
                        return Value(std::stod(token.text));
                    return Value(static_cast<long long>(std::stoll(token.text)));
                }
                case Token::Kind::String: return Value(token.text);
                case Token::Kind::Variable: return scope_.isObject() && scope_.has(token.text) ? scope_[token.text] : Value();
                case Token::Kind::Identifier: {
                    if (token.text == "true") return Value(true);
                    if (token.text == "false") return Value(false);
                    if (token.text == "null") return Value();
                    if (isOp("(")) {
                        std::vector<Value> arguments = parseArguments();
                        return callFunction(token.text, arguments);
                    }
                    return Value(token.text);
                }
                case Token::Kind::Operator: {
                    if (token.text == "(") {
                        Value value = parseTernary();
                        expectOp(")");
                        return value;
                    }
                    if (token.text == "[") {
                        Value collection = Value::array();
                        while (!isOp("]") && peek().kind != Token::Kind::End) {
                            Value first = parseTernary();
                            if (matchOp("=>")) {
                                Value second = parseTernary();
                                collection[first.toString()] = second;
                            } else {
                                collection.push(first);
                            }
                            if (!matchOp(",")) break;
                        }
                        expectOp("]");
                        return collection;
                    }
                    return Value();
                }
                case Token::Kind::End: return Value();
            }
            return Value();
        }

        std::vector<Value> parseArguments() {
            std::vector<Value> arguments;
            expectOp("(");
            if (matchOp(")")) return arguments;
            while (true) {
                arguments.push_back(parseTernary());
                if (!matchOp(",")) break;
            }
            expectOp(")");
            return arguments;
        }

        static Value access(const Value& base, const Value& key) {
            if (base.isObject()) return base[key.toString()];
            if (base.isArray()) {
                long long index = key.isNumber() ? key.asInt() : 0;
                if (key.isString()) {
                    try { index = std::stoll(key.asString()); } catch (...) { index = 0; }
                }
                if (index < 0) return Value();
                return base[static_cast<std::size_t>(index)];
            }
            if (base.isString()) {
                const long long index = key.asInt();
                if (index >= 0 && static_cast<std::size_t>(index) < base.asString().size())
                    return Value(std::string(1, base.asString()[static_cast<std::size_t>(index)]));
            }
            return Value();
        }

        static Value callFunction(const std::string& name, const std::vector<Value>& arguments) {
            auto arg = [&](std::size_t index, Value fallback = Value()) {
                return index < arguments.size() ? arguments[index] : fallback;
            };
            if (name == "count") return Value(static_cast<long long>(arg(0).size()));
            if (name == "empty") return Value(arg(0).empty());
            if (name == "isset") return Value(!arg(0).isNull());
            if (name == "strlen") return Value(static_cast<long long>(arg(0).toString().size()));
            if (name == "strtoupper") return Value(Support::Str::upper(arg(0).toString()));
            if (name == "strtolower") return Value(Support::Str::lower(arg(0).toString()));
            if (name == "trim") return Value(Support::Str::trim(arg(0).toString()));
            if (name == "json_encode") return Value(arg(0).dump());
            if (name == "config") return Illuminate::config(arg(0).toString(), arg(1));
            if (name == "csrf_token") return Value(Illuminate::csrf_token());
            if (name == "url") return Value(Illuminate::url(arg(0).toString()));
            if (name == "route") return Value(Illuminate::route(arg(0).toString(), arg(1, Value::object())));
            if (name == "old") return Value(Illuminate::old(arg(0).toString(), arg(1)));
            if (name == "substr" && arguments.size() >= 2) {
                const std::string text = arg(0).toString();
                const long long start = arg(1).asInt();
                const long long position = start < 0 ? static_cast<long long>(text.size()) + start : start;
                if (position < 0 || position > static_cast<long long>(text.size())) return Value("");
                if (arguments.size() < 3) return Value(text.substr(static_cast<std::size_t>(position)));
                const long long length = arg(2).asInt();
                if (length <= 0) return Value("");
                return Value(text.substr(static_cast<std::size_t>(position),
                                         static_cast<std::size_t>(length)));
            }
            if (name == "request_path") return Value(Illuminate::request_path(arg(0).toString()));
            if (name == "auth_check") return Value(Illuminate::auth_check());
            if (name == "str_replace" && arguments.size() >= 3)
                return Value(Support::Str::replaceAll(arg(2).toString(), arg(0).toString(), arg(1).toString()));
            if (name == "implode" && arguments.size() >= 2) {
                std::string out;
                for (const auto& item : arg(1).items()) {
                    if (!out.empty()) out += arg(0).toString();
                    out += item.toString();
                }
                return Value(out);
            }
            return Value();
        }

        const Value& scope_;
        std::vector<Token> tokens_;
        std::size_t index_ = 0;
    };
};

}
