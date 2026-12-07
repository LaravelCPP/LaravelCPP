#pragma once
#include <memory>
#include <string>
#include <vector>

#include "Illuminate/Database/Connection.h"
#include "Illuminate/Database/Migrations/Migrator.h"

namespace Database::Migrations {

using Illuminate::Database::Manager;
using Illuminate::Database::Migrations::Factory;
using Illuminate::Database::Migrations::Migration;

class CreateUsersTable : public Migration {
public:
    std::string name() const override { return "0001_01_01_000000_create_users_table"; }
    void up(Manager& database) override {
        database.tableRef("users");
        database.tableRef("password_reset_tokens");
        database.tableRef("sessions");
    }
    void down(Manager& database) override {
        database.dropTable("password_reset_tokens");
        database.dropTable("sessions");
        database.dropTable("users");
    }
};

class CreateCacheTable : public Migration {
public:
    std::string name() const override { return "0001_01_01_000001_create_cache_table"; }
    void up(Manager& database) override {
        database.tableRef("cache");
        database.tableRef("cache_locks");
    }
    void down(Manager& database) override {
        database.dropTable("cache_locks");
        database.dropTable("cache");
    }
};

class CreateJobsTable : public Migration {
public:
    std::string name() const override { return "0001_01_01_000002_create_jobs_table"; }
    void up(Manager& database) override {
        database.tableRef("jobs");
        database.tableRef("job_batches");
        database.tableRef("failed_jobs");
    }
    void down(Manager& database) override {
        database.dropTable("job_batches");
        database.dropTable("failed_jobs");
        database.dropTable("jobs");
    }
};

inline std::vector<Factory> registry() {
    std::vector<Factory> migrations;
    migrations.push_back([] { return std::make_shared<CreateUsersTable>(); });
    migrations.push_back([] { return std::make_shared<CreateCacheTable>(); });
    migrations.push_back([] { return std::make_shared<CreateJobsTable>(); });
    return migrations;
}

}
