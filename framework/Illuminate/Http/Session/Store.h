#pragma once
#include <cctype>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"

namespace Illuminate::Http::Session {

using Support::Value;

class Store {
public:
    Store(std::string id, std::string directory) : id_(std::move(id)), directory_(std::move(directory)) {}

    static std::string generateId() { return Support::Str::random(40); }

    static bool validId(const std::string& id) {
        if (id.size() != 40) return false;
        for (char c : id)
            if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
        return true;
    }

    const std::string& id() const { return id_; }

    std::string path() const { return directory_ + "/" + id_ + ".json"; }

    void load() {
        std::ifstream stream(path());
        if (!stream) return;
        std::stringstream buffer;
        buffer << stream.rdbuf();
        if (buffer.str().empty()) return;
        try {
            Value parsed = Value::parse(buffer.str());
            if (parsed.isObject()) data_ = parsed;
        } catch (...) {
        }
    }

    void save() {
        std::filesystem::create_directories(directory_);
        std::ofstream stream(path());
        if (!stream) return;
        stream << data_.dump(4);
    }

    Value get(const std::string& key, const Value& fallback = Value()) const {
        return data_.has(key) ? data_[key] : fallback;
    }

    void put(const std::string& key, Value value) { data_[key] = std::move(value); }
    bool has(const std::string& key) const { return data_.has(key); }
    void forget(const std::string& key) { data_.remove(key); }
    void flush() { data_ = Value::object(); }

    void flash(const std::string& key, Value value) {
        put(key, std::move(value));
        Value keys = data_["_flash"].isArray() ? data_["_flash"] : Value::array();
        keys.push(key);
        data_["_flash"] = keys;
    }

    bool hasFlash(const std::string& key) const {
        if (!data_["_flash"].isArray()) return false;
        return data_["_flash"].contains(key);
    }

    std::string token() {
        std::string existing = get("_token").asString();
        if (!existing.empty()) return existing;
        existing = Support::Str::random(40);
        put("_token", existing);
        return existing;
    }

    std::string regenerateToken() {
        std::string fresh = Support::Str::random(40);
        put("_token", fresh);
        return fresh;
    }

    const Value& data() const { return data_; }

private:
    std::string id_;
    std::string directory_;
    Value data_ = Value::object();
};

}
