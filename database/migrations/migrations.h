#pragma once
#include <memory>
#include <string>
#include <vector>

#include "Illuminate/Database/Connection.h"
#include "Illuminate/Database/Migrations/Migrator.h"
#include "Illuminate/Database/Schema.h"

namespace Database::Migrations {

using Illuminate::Database::Manager;
using Illuminate::Database::Schema;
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

// First SchemaBuilder-backed migration: declares columns (metadata) instead of
// the old tableRef() no-op — hasColumn/alter operations now work on `posts`.
class CreatePostsTable : public Migration {
public:
    std::string name() const override { return "0001_01_01_000003_create_posts_table"; }
    void up(Manager& database) override {
        Schema schema(database);
        schema.create("posts", {"id", "user_id", "title", "body"});
    }
    void down(Manager& database) override {
        Schema schema(database);
        schema.dropTableIfExists("posts");
    }
};

inline std::vector<Factory> registry() {
    std::vector<Factory> migrations;
    migrations.push_back([] { return std::make_shared<CreateUsersTable>(); });
    migrations.push_back([] { return std::make_shared<CreateCacheTable>(); });
    migrations.push_back([] { return std::make_shared<CreateJobsTable>(); });
    migrations.push_back([] { return std::make_shared<CreatePostsTable>(); });
    return migrations;
}

}
