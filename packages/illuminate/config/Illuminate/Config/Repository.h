#pragma once
#include <string>
#include <vector>

#include "Illuminate/Support/Value.h"

namespace Illuminate::Config {

class Repository {
public:
    void set(const std::string& key, Support::Value value) {
        const auto parts = split(key);
        Support::Value* cursor = &items_;
        for (std::size_t i = 0; i + 1 < parts.size(); ++i) cursor = &((*cursor)[parts[i]]);
        (*cursor)[parts.back()] = std::move(value);
    }

    Support::Value get(const std::string& key, Support::Value fallback = Support::Value()) const {
        const Support::Value* cursor = &items_;
        for (const auto& part : split(key)) {
            if (!cursor->isObject() || !cursor->has(part)) return fallback;
            cursor = &(*cursor)[part];
        }
        return *cursor;
    }

    bool has(const std::string& key) const {
        const Support::Value* cursor = &items_;
        for (const auto& part : split(key)) {
            if (!cursor->isObject() || !cursor->has(part)) return false;
            cursor = &(*cursor)[part];
        }
        return true;
    }

    const Support::Value& all() const { return items_; }

private:
    static std::vector<std::string> split(const std::string& key) {
        std::vector<std::string> parts;
        std::string part;
        for (char c : key) {
            if (c == '.') {
                parts.push_back(part);
                part.clear();
            } else {
                part += c;
            }
        }
        parts.push_back(part);
        return parts;
    }

    Support::Value items_ = Support::Value::object();
};

}
