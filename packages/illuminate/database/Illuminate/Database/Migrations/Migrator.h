#pragma once
#include <algorithm>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "Illuminate/Database/Connection.h"
#include "Illuminate/Support/Value.h"

namespace Illuminate::Database::Migrations {

using Support::Value;

class Migration {
public:
    virtual ~Migration() = default;
    virtual std::string name() const = 0;
    virtual void up(Manager& database) = 0;
    virtual void down(Manager& database) {}
};

using Factory = std::function<std::shared_ptr<Migration>()>;

class Migrator {
public:
    Migrator(Manager& database, std::vector<Factory> migrations)
        : database_(database), migrations_(std::move(migrations)) {}

    static constexpr const char* Repository = "migrations";

    Value repository() const { return database_.snapshot(Repository); }

    std::vector<std::string> ran() const {
        std::vector<std::string> names;
        const Value rows = repository();
        for (const auto& row : rows.items()) names.push_back(row["migration"].toString());
        return names;
    }

    std::vector<std::string> pending() const {
        const std::set<std::string> completed = ranSet();
        std::vector<std::string> names;
        for (const auto& factory : migrations_) {
            auto migration = factory();
            if (!completed.count(migration->name())) names.push_back(migration->name());
        }
        return names;
    }

    int run() {
        const std::set<std::string> completed = ranSet();
        const long long batch = nextBatch();
        int count = 0;
        for (const auto& factory : migrations_) {
            auto migration = factory();
            if (completed.count(migration->name())) continue;
            migration->up(database_);

            Value row = Value::object();
            row["migration"] = migration->name();
            row["batch"] = batch;
            database_.tableRef(Repository).push(row);
            ++count;
        }
        if (count > 0) database_.persist();
        return count;
    }

    int rollback(int steps = 1) {
        Value rows = repository();
        std::vector<long long> batches;
        for (const auto& row : rows.items()) {
            const long long batch = row["batch"].asInt();
            if (std::find(batches.begin(), batches.end(), batch) == batches.end()) batches.push_back(batch);
        }
        std::sort(batches.begin(), batches.end(), std::greater<long long>());
        if (static_cast<int>(batches.size()) > steps) batches.resize(static_cast<std::size_t>(steps));

        int count = 0;
        for (const auto& row : rows.items()) {
            if (std::find(batches.begin(), batches.end(), row["batch"].asInt()) == batches.end()) continue;
            auto migration = find(row["migration"].toString());
            if (!migration) continue;
            migration->down(database_);
            ++count;
        }

        Value remaining = Value::array();
        for (const auto& row : rows.items()) {
            if (std::find(batches.begin(), batches.end(), row["batch"].asInt()) != batches.end()) continue;
            remaining.push(row);
        }
        database_.tableRef(Repository) = remaining;
        database_.persist();
        return count;
    }

    Value status() const {
        const std::set<std::string> completed = ranSet();
        Value rows = Value::array();
        for (const auto& factory : migrations_) {
            auto migration = factory();
            Value row = Value::object();
            row["migration"] = migration->name();
            row["ran"] = completed.count(migration->name()) > 0;
            row["batch"] = batchOf(migration->name());
            rows.push(row);
        }
        return rows;
    }

    std::vector<std::string> names() const {
        std::vector<std::string> result;
        for (const auto& factory : migrations_) result.push_back(factory()->name());
        return result;
    }

private:
    std::set<std::string> ranSet() const {
        std::set<std::string> names;
        for (const auto& name : ran()) names.insert(name);
        return names;
    }

    long long nextBatch() const {
        const Value rows = repository();
        long long maximum = 0;
        for (const auto& row : rows.items())
            maximum = std::max(maximum, row["batch"].asInt());
        return maximum + 1;
    }

    long long batchOf(const std::string& name) const {
        const Value rows = repository();
        for (const auto& row : rows.items())
            if (row["migration"].toString() == name) return row["batch"].asInt();
        return 0;
    }

    std::shared_ptr<Migration> find(const std::string& name) const {
        for (const auto& factory : migrations_) {
            auto migration = factory();
            if (migration->name() == name) return migration;
        }
        return nullptr;
    }

    Manager& database_;
    std::vector<Factory> migrations_;
};

}
