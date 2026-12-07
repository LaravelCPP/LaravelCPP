#pragma once
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "Illuminate/Database/Connection.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/Support/helpers.h"

namespace Illuminate::Validation {
    using Illuminate::Http::Request;
    using Illuminate::Http::Response;

using Support::Value;

class ValidationException : public std::runtime_error {
public:
    explicit ValidationException(Value errors)
        : std::runtime_error("The given data was invalid."), errors_(std::move(errors)) {}
    const Value& errors() const { return errors_; }

private:
    Value errors_;
};

class Validator {
public:
    static void validate(Request& request, const std::map<std::string, std::string>& rules) {
        Value errors = validateData(request.all(), rules);
        if (errors.size() > 0) throw ValidationException(errors);
    }

    static Value validateData(const Value& data, const std::map<std::string, std::string>& rules) {
        Value errors = Value::object();
        for (const auto& entry : rules) {
            const std::string& field = entry.first;
            const Value value = data.isObject() && data.has(field) ? data[field] : Value();
            const auto checks = splitRules(entry.second);
            bool required = hasRule(checks, "required");
            const bool present = !value.isNull() && !(value.isString() && value.asString().empty());
            if (!present) {
                if (required) addError(errors, field, "The " + field + " field is required.");
                continue;
            }
            for (const auto& check : checks) {
                if (check == "required") continue;
                if (check == "string" && !value.isString()) addError(errors, field, "The " + field + " must be a string.");
                if (check == "integer" && !value.isInt()) addError(errors, field, "The " + field + " must be an integer.");
                if (check == "email" && !looksLikeEmail(value.toString()))
                    addError(errors, field, "The " + field + " must be a valid email address.");
                if (check.rfind("min:", 0) == 0) {
                    const long long minimum = std::stoll(check.substr(4));
                    if (static_cast<long long>(value.toString().size()) < minimum)
                        addError(errors, field, "The " + field + " must be at least " + std::to_string(minimum) + " characters.");
                }
                if (check.rfind("max:", 0) == 0) {
                    const long long maximum = std::stoll(check.substr(4));
                    if (static_cast<long long>(value.toString().size()) > maximum)
                        addError(errors, field, "The " + field + " may not be greater than " + std::to_string(maximum) + " characters.");
                }
                if (check.rfind("unique:", 0) == 0) {
                    const std::string spec = check.substr(7);
                    std::string table = spec;
                    std::string column = field;
                    const auto comma = spec.find(',');
                    if (comma != std::string::npos) {
                        table = spec.substr(0, comma);
                        column = spec.substr(comma + 1);
                    }
                    if (Illuminate::db().query(table).where(column, value).count() > 0)
                        addError(errors, field, "The " + field + " has already been taken.");
                }
            }
        }
        return errors;
    }

private:
    static std::vector<std::string> splitRules(const std::string& rules) {
        std::vector<std::string> checks;
        std::string current;
        for (char c : rules) {
            if (c == '|') {
                checks.push_back(current);
                current.clear();
            } else {
                current += c;
            }
        }
        if (!current.empty()) checks.push_back(current);
        return checks;
    }

    static bool hasRule(const std::vector<std::string>& checks, const std::string& rule) {
        for (const auto& check : checks) if (check == rule) return true;
        return false;
    }

    static void addError(Value& errors, const std::string& field, const std::string& message) {
        Value list = errors.has(field) ? errors[field] : Value::array();
        list.push(message);
        errors[field] = list;
    }

    static bool looksLikeEmail(const std::string& value) {
        const auto at = value.find('@');
        if (at == std::string::npos || at == 0) return false;
        const auto dot = value.find('.', at);
        return dot != std::string::npos && dot + 1 < value.size();
    }
};

}
