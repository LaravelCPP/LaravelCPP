#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"

namespace Illuminate::Database {

using Support::Value;

class QueryBuilder;

class Manager {
public:
    explicit Manager(std::string path) : path_(std::move(path)) { load(); }

    QueryBuilder query(const std::string& table);

    Value snapshot(const std::string& table) const {
        return tables_.has(table) && tables_[table].isArray() ? tables_[table] : Value::array();
    }

    Value& tableRef(const std::string& table) {
        if (!tables_.has(table) || !tables_[table].isArray()) tables_[table] = Value::array();
        return tables_[table];
    }

    long long nextId(const std::string& table) {
        const Value snapshotValue = snapshot(table);
        long long maximum = 0;
        for (const auto& row : snapshotValue.items())
            maximum = std::max(maximum, row.has("id") ? row["id"].asInt() : 0);
        return maximum + 1;
    }

    void persist() {
        std::filesystem::path file(path_);
        if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path());
        std::ofstream stream(path_);
        if (!stream) return;
        stream << tables_.dump(2);
    }

    bool hasTable(const std::string& table) const { return tables_.has(table) && tables_[table].isArray(); }

    void dropTable(const std::string& table) {
        tables_.remove(table);
        persist();
    }

    void reset() {
        tables_ = Value::object();
        persist();
    }

    std::vector<std::string> tables() const {
        std::vector<std::string> names;
        for (const auto& entry : tables_.entries()) names.push_back(entry.first);
        return names;
    }

    const std::string& path() const { return path_; }

private:
    void load() {
        std::ifstream stream(path_);
        if (!stream) return;
        std::stringstream buffer;
        buffer << stream.rdbuf();
        if (buffer.str().empty()) return;
        try {
            Value parsed = Value::parse(buffer.str());
            if (parsed.isObject()) tables_ = parsed;
        } catch (...) {
        }
    }

    std::string path_;
    Value tables_ = Value::object();
};

class QueryBuilder {
public:
    QueryBuilder(Manager& manager, std::string table) : manager_(manager), table_(std::move(table)) {}

    QueryBuilder& where(const std::string& column, Value value) const {
        conditions_.emplace_back(column, std::move(value));
        return const_cast<QueryBuilder&>(*this);
    }

    Value get() const {
        Value rows = Value::array();
        const Value snapshot = manager_.snapshot(table_);
        for (const auto& row : snapshot.items()) {
            bool matched = true;
            for (const auto& condition : conditions_) {
                if (!row.isObject() || !row.has(condition.first) || row[condition.first] != condition.second) {
                    matched = false;
                    break;
                }
            }
            if (matched) rows.push(row);
        }
        return rows;
    }

    Value first() const {
        const Value rows = get();
        if (rows.isArray() && !rows.items().empty()) return rows.items().front();
        return Value();
    }

    Value find(const Value& id) const { return where("id", id).first(); }

    long long count() const { return static_cast<long long>(get().size()); }

    Value create(Value attributes) {
        if (!attributes.isObject()) attributes = Value::object();
        if (!attributes.has("id") || attributes["id"].isNull()) attributes["id"] = manager_.nextId(table_);
        manager_.tableRef(table_).push(attributes);
        manager_.persist();
        return attributes;
    }

    bool updateById(const Value& id, Value attributes) {
        Value& rows = manager_.tableRef(table_);
        bool updated = false;
        for (auto& row : rows.items()) {
            if (row.has("id") && row["id"] == id) {
                if (attributes.isObject())
                    for (const auto& entry : attributes.entries()) row[entry.first] = entry.second;
                updated = true;
            }
        }
        if (updated) manager_.persist();
        return updated;
    }

    bool deleteById(const Value& id) {
        Value& rows = manager_.tableRef(table_);
        Value remaining = Value::array();
        bool deleted = false;
        for (const auto& row : rows.items()) {
            if (row.has("id") && row["id"] == id) deleted = true;
            else remaining.push(row);
        }
        if (deleted) {
            rows = remaining;
            manager_.persist();
        }
        return deleted;
    }

private:
    Manager& manager_;
    std::string table_;
    mutable std::vector<std::pair<std::string, Value>> conditions_;
};

inline QueryBuilder Manager::query(const std::string& table) { return QueryBuilder(*this, table); }

}
