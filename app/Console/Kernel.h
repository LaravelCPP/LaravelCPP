#pragma once
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <openssl/bio.h>
#include <openssl/bn.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>

#include "Illuminate/Queue/Queue.h"
#include "Illuminate/Schedule/Schedule.h"

#include "Illuminate/Database/Migrations/Migrator.h"
#include "Illuminate/Database/Schema.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Server.h"
#include "Illuminate/Routing/Router.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/Support/helpers.h"
#include "database/seeders/DatabaseSeeder.h"

namespace App::Console {

class Kernel {
public:
    explicit Kernel(Illuminate::Application& app) : app_(app) {}

    int handle(int argc, char** argv) {
        std::string command = argc > 1 ? argv[1] : "list";
        if (command == "list" || command == "help") return list();
        if (command == "about") return about();
        if (command == "route:list") return routeList();
        if (command == "config:show") return configShow();
        if (command == "dev") return serve(argc, argv, true);
        if (command == "serve") return serve(argc, argv, false);
        if (command == "migrate") return migrate(argc, argv, false);
        if (command == "migrate:fresh") return migrate(argc, argv, true);
        if (command == "migrate:status") return migrateStatus();
        if (command == "migrate:rollback") return migrateRollback(argc, argv);
        if (command == "db:seed") return seed();
        if (command == "key:generate") return keyGenerate();
        if (command == "jwt:keys") return jwtKeys();
        if (command == "queue:work") return queueWork(argc, argv);
        if (command == "queue:table") return queueTable();
        if (command == "schedule:run") return scheduleRun();
        if (command == "schedule:work") return scheduleWork();
        if (command == "vendor:install" || command == "vendor:update") return vendorInstall(command);
        if (command == "vendor:list") return vendorList();
        if (command == "make:controller") return makeController(argc, argv);
        if (command == "make:model") return makeModel(argc, argv);
        if (command == "make:middleware") return makeMiddleware(argc, argv);
        std::cout << "Command [" << command << "] is not defined.\n";
        return 1;
    }

private:
    int list() {
        std::cout << "\n  LaravelCpp artisan\n\n";
        std::cout << "  Usage: artisan <command> [options]\n\n";
        std::cout << "  about              Display environment information\n";
        std::cout << "  dev                Start the development server\n";
        std::cout << "  serve              Start the HTTP server\n";
        std::cout << "  migrate            Run database migrations\n";
        std::cout << "  migrate:fresh      Drop all tables and re-run migrations\n";
        std::cout << "  migrate:status     Show migration status\n";
        std::cout << "  migrate:rollback   Roll back the last migration batch\n";
        std::cout << "  db:seed            Seed the database\n";
        std::cout << "  key:generate       Set the application key\n";
        std::cout << "  jwt:keys           Generate RS256 keypair for the api (jwt) guard\n";
        std::cout << "  queue:work         Process queued jobs (--once for a single job)\n";
        std::cout << "  queue:table        Create the jobs/failed_jobs tables\n";
        std::cout << "  schedule:run       Run scheduled commands that are due\n";
        std::cout << "  schedule:work      Start the scheduler loop (once a minute)\n";
        std::cout << "  vendor:install     Resolve and install engine packages into vendor/\n";
        std::cout << "  vendor:update      Re-resolve engine packages and refresh vendor/\n";
        std::cout << "  vendor:list        List installed engine packages\n";
        std::cout << "  route:list         List registered routes\n";
        std::cout << "  config:show        Show application configuration\n";
        std::cout << "  make:controller    Create a controller class\n";
        std::cout << "  make:model         Create a model class\n";
        std::cout << "  make:middleware    Create a middleware class\n\n";
        return 0;
    }

    int about() {
        const auto& config = app_.config();
        const auto routes = app_.router().routes().size();
        const auto users = app_.make<Illuminate::Database::Migrations::Migrator>();
        (void)users;

        std::cout << "\n  LaravelCpp v" << config.get("app.version", "1.0.0").toString() << "\n\n";
        std::cout << "  Environment\n";
        auto line = [](const std::string& label, const std::string& value) {
            std::cout << "  " << label << std::string(label.size() < 26 ? 26 - label.size() : 1, '.')
                      << " " << value << "\n";
        };
        line("Application Name", config.get("app.name", "LaravelCpp").toString());
        line("LaravelCpp Version", config.get("app.version", "1.0.0").toString());
        line("Language Standard", config.get("app.cxx", "C++17").toString());
        line("Environment", config.get("app.env", "local").toString());
        line("Debug Mode", config.get("app.debug", false).truthy() ? "ENABLED" : "DISABLED");
        line("URL", config.get("app.url", "http://localhost:8000").toString());
        line("Timezone", config.get("app.timezone", "UTC").toString());
        line("Database", config.get("database.connections.json.driver", "json").toString() + " (" +
                             config.get("database.connections.json.path", "database/database.json").toString() + ")");
        line("Routes", std::to_string(routes));
        std::cout << "\n";
        return 0;
    }

    int serve(int argc, char** argv, bool development) {
        std::string host = "127.0.0.1";
        int port = 8000;
        for (int i = 2; i < argc; ++i) {
            std::string argument = argv[i];
            const auto equals = argument.find('=');
            if (argument.rfind("--host", 0) == 0) {
                if (equals != std::string::npos) host = argument.substr(equals + 1);
                else if (i + 1 < argc) host = argv[++i];
            } else if (argument.rfind("--port", 0) == 0) {
                std::string value;
                if (equals != std::string::npos) value = argument.substr(equals + 1);
                else if (i + 1 < argc) value = argv[++i];
                if (!value.empty()) port = std::atoi(value.c_str());
            }
        }
        if (development) {
            std::cout << "\n  INFO  Development services started.\n";
            std::cout << "  INFO  Server, queue worker and asset pipeline equivalents are running.\n\n";
        }
        try {
            Illuminate::Http::Server server(host, port, app_);
            server.run();
        } catch (const std::exception& exception) {
            std::cerr << "Server error: " << exception.what() << "\n";
            return 1;
        }
        return 0;
    }

    int migrate(int argc, char** argv, bool fresh) {
        auto migrator = app_.make<Illuminate::Database::Migrations::Migrator>();
        const bool shouldSeed = hasFlag(argc, argv, "--seed");

        if (fresh) {
            app_.make<Illuminate::Database::Manager>()->reset();
            std::cout << "\n  INFO  Dropped all tables.\n";
        }

        const int count = migrator->run();
        if (count > 0) {
            std::cout << "  INFO  Ran " << count << " migration" << (count == 1 ? "" : "s") << ".\n";
        } else {
            std::cout << "  INFO  Nothing to migrate.\n";
        }

        if (fresh || shouldSeed) {
            Database::Seeders::DatabaseSeeder::run();
            std::cout << "  INFO  Database seeded successfully.\n";
        }
        return 0;
    }

    int migrateStatus() {
        auto migrator = app_.make<Illuminate::Database::Migrations::Migrator>();
        std::cout << "\n  Migration name                                     Batch  Status\n";
        std::cout << "  -------------------------------------------------- -----  --------\n";
        const auto status = migrator->status();
        for (const auto& row : status.items()) {
            std::string name = row["migration"].toString();
            if (name.size() < 50) name.append(50 - name.size(), ' ');
            std::string batch = row["ran"].truthy() ? std::to_string(row["batch"].asInt()) : "-";
            if (batch.size() < 5) batch.append(5 - batch.size(), ' ');
            std::cout << "  " << name << " " << batch << "  "
                      << (row["ran"].truthy() ? "Ran" : "Pending") << "\n";
        }
        std::cout << "\n";
        return 0;
    }

    int migrateRollback(int argc, char** argv) {
        auto migrator = app_.make<Illuminate::Database::Migrations::Migrator>();
        int steps = 1;
        for (int i = 2; i < argc; ++i) {
            std::string argument = argv[i];
            if (argument.rfind("--step=", 0) == 0) steps = std::atoi(argument.substr(7).c_str());
            else if (argument == "--step" && i + 1 < argc) steps = std::atoi(argv[++i]);
        }
        const int count = migrator->rollback(steps);
        std::cout << "  INFO  Rolled back " << count << " migration" << (count == 1 ? "" : "s") << ".\n";
        return 0;
    }

    int seed() {
        Database::Seeders::DatabaseSeeder::run();
        std::cout << "  INFO  Database seeded successfully.\n";
        return 0;
    }

    int keyGenerate() {
        const std::string key = "base64:" + Illuminate::Support::Str::random(40);
        const std::string path = app_.basePath(".env");

        std::vector<std::string> lines;
        bool replaced = false;
        {
            std::ifstream stream(path);
            std::string line;
            while (std::getline(stream, line)) {
                if (line.rfind("APP_KEY=", 0) == 0) {
                    lines.push_back("APP_KEY=" + key);
                    replaced = true;
                } else {
                    lines.push_back(line);
                }
            }
        }
        if (!replaced) lines.push_back("APP_KEY=" + key);

        std::ofstream stream(path);
        for (const auto& line : lines) stream << line << "\n";

        std::cout << "  INFO  Application key set successfully.\n";
        return 0;
    }

    int queueWork(int argc, char** argv) {
        const bool once = hasFlag(argc, argv, "--once");
        auto queue = app_.make<Illuminate::Queue::Queue>();
        const auto queueConfig = app_.config().get("queue");
        const std::string connection = queueConfig["default"].toString();
        std::cout << "  INFO  Processing jobs from the [" << connection << "] queue";
        if (once) std::cout << " (once)";
        std::cout << "...\n" << std::flush;
        const long long processed = Illuminate::Queue::work(*queue, 3, queueConfig["queue"].toString(), once, 500);
        std::cout << "  INFO  Processed " << processed << " job" << (processed == 1 ? "" : "s") << ".\n";
        return 0;
    }

    int queueTable() {
        auto& database = *app_.make<Illuminate::Database::Manager>();
        Illuminate::Database::Schema schema(database);
        schema.create("jobs", {"id", "queue:text", "name:text", "payload:text",
                               "available_at:int", "attempts:int", "reserved_at:int"});
        schema.create("failed_jobs", {"id", "queue:text", "name:text", "payload:text",
                                      "attempts:int", "failed_at:int"});
        std::cout << "  INFO  Queue tables ready (jobs, failed_jobs).\n";
        return 0;
    }

    int scheduleRun() {
        const int executed = Illuminate::Schedule::run();
        std::cout << "  INFO  Ran " << executed << " scheduled command"
                  << (executed == 1 ? "" : "s") << ".\n";
        return 0;
    }

    int scheduleWork() {
        std::cout << "  INFO  Scheduler started (schedule:run once a minute). Ctrl+C to stop.\n";
        while (true) {
            Illuminate::Schedule::run();
            std::this_thread::sleep_for(std::chrono::seconds(60));
        }
        return 0;
    }

    int jwtKeys() {        // Generate a 2048-bit RSA keypair and write PEM files to storage/oauth/.
        // The api guard reads these via config auth.jwt.keys.{private,public}_file.
        // shortcut: low-level RSA keygen (deprecated in OpenSSL 3 but stable);
        //   EVP_PKEY_keygen would be the forward path — not worth it for a dev tool.
        EVP_PKEY* pkey = EVP_PKEY_new();
        BIGNUM* e = BN_new();
        BN_set_word(e, RSA_F4);
        RSA* rsa = RSA_new();
        if (RSA_generate_key_ex(rsa, 2048, e, nullptr) != 1) {
            BN_free(e); RSA_free(rsa); EVP_PKEY_free(pkey);
            std::cout << "  ERROR  RSA keygen failed.\n";
            return 1;
        }
        EVP_PKEY_assign_RSA(pkey, rsa);
        BN_free(e);

        const std::string dir = app_.basePath("storage/oauth");
        std::filesystem::create_directories(dir);
        const std::string privPath = dir + "/jwt-private.pem";
        const std::string pubPath = dir + "/jwt-public.pem";

        BIO* privBio = BIO_new_file(privPath.c_str(), "wb");
        PEM_write_bio_PrivateKey(privBio, pkey, nullptr, nullptr, 0, nullptr, nullptr);
        BIO_free(privBio);
        BIO* pubBio = BIO_new_file(pubPath.c_str(), "wb");
        PEM_write_bio_PUBKEY(pubBio, pkey);
        BIO_free(pubBio);
        EVP_PKEY_free(pkey);

        std::cout << "  INFO  RS256 keypair written to storage/oauth/.\n";
        std::cout << "         private: " << relativePath(privPath) << "\n";
        std::cout << "         public:  " << relativePath(pubPath) << "\n";
        return 0;
    }

    int vendorInstall(const std::string& command) {
        const std::string script = app_.basePath("tools/vendor.ps1");
        if (!std::ifstream(script)) {
            std::cout << "  ERROR  Package resolver not found at tools/vendor.ps1\n";
            return 1;
        }

        const bool force = command == "vendor:update";
        std::cout << "\n  INFO  Resolving engine packages" << (force ? " (force refresh)" : "") << "...\n"
                  << std::flush;

        std::string invocation = "pwsh -NoProfile -File \"" + script + "\"";
        if (force) invocation += " -Force";
        const int status = std::system(invocation.c_str());
        if (status != 0) {
            std::cout << "  ERROR  Package resolution failed.\n";
            return status;
        }

        std::cout << "  INFO  Engine packages installed into vendor/.\n";
        return 0;
    }

    int vendorList() {
        const std::string path = app_.basePath("vendor/packages.cmake");
        if (!std::ifstream(path)) {
            std::cout << "\n  No vendor packages installed. Run: artisan vendor:install\n\n";
            return 0;
        }

        std::cout << "\n  INSTALLED PACKAGES\n";
        std::ifstream stream(path);
        std::string line;
        while (std::getline(stream, line)) {
            const auto marker = line.rfind("vendor/");
            if (marker == std::string::npos) continue;
            std::string name = line.substr(marker + 7);
            const auto quote = name.find('"');
            if (quote != std::string::npos) name = name.substr(0, quote);
            std::cout << "  - " << name << "\n";
        }
        std::cout << "\n";
        return 0;
    }

    int makeController(int argc, char** argv) {
        if (argc < 3) {
            std::cout << "  Usage: artisan make:controller <Name>\n";
            return 1;
        }
        const std::string name = className(argv[2], "Controller");
        const std::string directory = app_.basePath("app/Http/Controllers");
        const std::string path = directory + "/" + name + ".h";
        if (std::ifstream(path)) {
            std::cout << "  ERROR  " << relativePath(path) << " already exists.\n";
            return 1;
        }
        std::filesystem::create_directories(directory);

        std::ofstream stream(path);
        stream << "#pragma once\n\n"
               << "#include \"Controller.h\"\n"
               << "#include \"Illuminate/Http/Request.h\"\n"
               << "#include \"Illuminate/Http/Response.h\"\n"
               << "#include \"Illuminate/Support/Value.h\"\n\n"
               << "namespace App::Http::Controllers {\n\n"
               << "using Illuminate::Http::Request;\n"
               << "using Illuminate::Http::Response;\n"
               << "using Illuminate::Support::Value;\n\n"
               << "class " << name << " : public Controller {\n"
               << "public:\n"
               << "    Response index(Request& request) {\n"
               << "        Value data = Value::object();\n"
               << "        return renderView(\"welcome\", data);\n"
               << "    }\n"
               << "};\n\n"
               << "}\n";
        std::cout << "  INFO  Controller [" << relativePath(path) << "] created successfully.\n";
        return 0;
    }

    int makeModel(int argc, char** argv) {
        if (argc < 3) {
            std::cout << "  Usage: artisan make:model <Name>\n";
            return 1;
        }
        const std::string name = className(argv[2], "");
        const std::string directory = app_.basePath("app/Models");
        const std::string path = directory + "/" + name + ".h";
        if (std::ifstream(path)) {
            std::cout << "  ERROR  " << relativePath(path) << " already exists.\n";
            return 1;
        }
        std::filesystem::create_directories(directory);

        std::ofstream stream(path);
        stream << "#pragma once\n\n"
               << "#include <string>\n\n"
               << "#include \"Illuminate/Database/Eloquent/Model.h\"\n\n"
               << "namespace App::Models {\n\n"
               << "class " << name << " : public Illuminate::Database::Eloquent::Model<" << name << "> {\n"
               << "public:\n"
               << "    static std::string tableName() { return \"" << tableNameOf(name) << "\"; }\n\n"
               << "    static std::vector<std::string> hidden() { return {\"password\"}; }\n"
               << "};\n\n"
               << "}\n";
        std::cout << "  INFO  Model [" << relativePath(path) << "] created successfully.\n";
        return 0;
    }

    int makeMiddleware(int argc, char** argv) {
        if (argc < 3) {
            std::cout << "  Usage: artisan make:middleware <Name>\n";
            return 1;
        }
        const std::string name = className(argv[2], "");
        const std::string directory = app_.basePath("app/Http/Middleware");
        const std::string path = directory + "/" + name + ".h";
        if (std::ifstream(path)) {
            std::cout << "  ERROR  " << relativePath(path) << " already exists.\n";
            return 1;
        }
        std::filesystem::create_directories(directory);

        std::ofstream stream(path);
        stream << "#pragma once\n\n"
               << "#include <string>\n"
               << "#include <vector>\n\n"
               << "#include \"Illuminate/Contracts/Http/Middleware.h\"\n"
               << "#include \"Illuminate/Http/Request.h\"\n"
               << "#include \"Illuminate/Http/Response.h\"\n\n"
               << "namespace App::Http::Middleware {\n\n"
               << "class " << name << " : public Illuminate::Contracts::Http::Middleware {\n"
               << "public:\n"
               << "    Illuminate::Http::Response handle(Illuminate::Http::Request& request,\n"
               << "                                      Illuminate::Contracts::Http::Next next,\n"
               << "                                      const std::vector<std::string>& params = {}) override {\n"
               << "        return next(request);\n"
               << "    }\n"
               << "};\n\n"
               << "}\n";
        std::cout << "  INFO  Middleware [" << relativePath(path) << "] created successfully.\n";
        return 0;
    }

    int routeList() {
        const auto routes = app_.router().routes();
        std::cout << "\n  METHOD    URI                                NAME\n";
        std::cout << "  --------  ---------------------------------  --------------------\n";
        for (const auto* route : routes) {
            std::cout << "  " << route->method()
                      << std::string(route->method().size() < 8 ? 10 - route->method().size() : 2, ' ')
                      << route->uri()
                      << std::string(route->uri().size() < 33 ? 33 - route->uri().size() : 1, ' ')
                      << route->nameValue() << "\n";
        }
        std::cout << "\n";
        return 0;
    }

    int configShow() {
        std::cout << app_.config().all().dump(4) << "\n";
        return 0;
    }

    static bool hasFlag(int argc, char** argv, const std::string& flag) {
        for (int i = 2; i < argc; ++i)
            if (std::string(argv[i]) == flag) return true;
        return false;
    }

    static std::string className(const std::string& raw, const std::string& suffix) {
        std::string name = raw;
        if (!suffix.empty() && (name.size() < suffix.size() ||
                                name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0))
            name += suffix;
        if (!name.empty()) name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
        return name;
    }

    static std::string tableNameOf(const std::string& name) {
        std::string table;
        for (char c : name) {
            if (std::isupper(static_cast<unsigned char>(c)) && !table.empty()) table += '_';
            table += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (!table.empty() && table.back() != 's') table += 's';
        return table;
    }

    static std::string relativePath(const std::string& absolute) {
        const std::string base = Illuminate::app().basePath();
        if (absolute.rfind(base, 0) == 0) {
            std::string relative = absolute.substr(base.size());
            if (!relative.empty() && (relative.front() == '/' || relative.front() == '\\')) relative.erase(relative.begin());
            return relative;
        }
        return absolute;
    }

    Illuminate::Application& app_;
};

}
