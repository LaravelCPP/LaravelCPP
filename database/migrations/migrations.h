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

// Column specs may carry type suffixes ("score:real") — used by SQL drivers.

class CreateUsersTable : public Migration {
public:
    std::string name() const override { return "0001_01_01_000000_create_users_table"; }
    void up(Manager& database) override {
        Schema schema(database);
        schema.create("users", {"id", "name:text", "email:text", "password:text",
                                "api_token:text", "created_at:text"});
        schema.create("password_reset_tokens", {"id", "email:text", "token:text"});
        schema.create("sessions", {"id"});
    }
    void down(Manager& database) override {
        Schema schema(database);
        schema.dropTableIfExists("password_reset_tokens");
        schema.dropTableIfExists("sessions");
        schema.dropTableIfExists("users");
    }
};

class CreateCacheTable : public Migration {
public:
    std::string name() const override { return "0001_01_01_000001_create_cache_table"; }
    void up(Manager& database) override {
        Schema schema(database);
        schema.create("cache", {"id", "key:text", "value:text"});
        schema.create("cache_locks", {"id", "key:text"});
    }
    void down(Manager& database) override {
        Schema schema(database);
        schema.dropTableIfExists("cache_locks");
        schema.dropTableIfExists("cache");
    }
};

class CreateJobsTable : public Migration {
public:
    std::string name() const override { return "0001_01_01_000002_create_jobs_table"; }
    void up(Manager& database) override {
        Schema schema(database);
        // Queue storage (DatabaseQueue): the connection seam makes these work
        // on every engine.
        schema.create("jobs", {"id", "queue:text", "name:text", "payload:text",
                                "available_at:int", "attempts:int", "reserved_at:int"});
        schema.create("failed_jobs", {"id", "queue:text", "name:text", "payload:text",
                                      "attempts:int", "failed_at:int"});
        schema.create("job_batches", {"id"});
        // Demo handler output table (POST /api/jobs -> queue:work -> results).
        schema.create("job_results", {"id", "note:text", "created_at:int"});
    }
    void down(Manager& database) override {
        Schema schema(database);
        schema.dropTableIfExists("job_results");
        schema.dropTableIfExists("job_batches");
        schema.dropTableIfExists("failed_jobs");
        schema.dropTableIfExists("jobs");
    }
};

// First SchemaBuilder-backed migration with typed columns.
class CreatePostsTable : public Migration {
public:
    std::string name() const override { return "0001_01_01_000003_create_posts_table"; }
    void up(Manager& database) override {
        Schema schema(database);
        schema.create("posts", {"id", "user_id:int", "title:text", "body:text"});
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
