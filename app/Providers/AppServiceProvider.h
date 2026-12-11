#pragma once
#include <fstream>
#include <memory>
#include <sstream>

#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Auth/SessionGuard.h"
#include "Illuminate/Cache/Cache.h"
#include "Illuminate/Cache/Repository.h"
#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Database/Connection.h"
#include "Illuminate/Database/Migrations/Migrator.h"
#include "Illuminate/Database/SqliteConnection.h"
#ifdef LARAVELCPP_HAVE_MYSQL
#include "Illuminate/Database/MySqlConnection.h"
#endif
#ifdef LARAVELCPP_HAVE_PGSQL
#include "Illuminate/Database/PgConnection.h"
#endif
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Jwt/Jwt.h"
#include "Illuminate/Jwt/JwkResolver.h"
#include "Illuminate/Jwt/JwkResolverCurl.h"
#include "Illuminate/Jwt/JwtGuard.h"
#include "Illuminate/Queue/Queue.h"
#include "Illuminate/Schedule/Schedule.h"
#include "Illuminate/Support/ClassString.h"
#include "Illuminate/Support/ServiceProvider.h"
#include "Illuminate/View/Factory.h"
#include "app/Http/Controllers/Api/UserController.h"
#include "app/Http/Controllers/HomeController.h"
#include "app/Http/Controllers/LoginController.h"
#include "app/Http/Controllers/UserController.h"
#include "app/Http/Middleware/AddQueuedCookiesToResponse.h"
#include "app/Http/Middleware/Authenticate.h"
#include "app/Http/Middleware/ConvertEmptyStringsToNull.h"
#include "app/Http/Middleware/EncryptCookies.h"
#include "app/Http/Middleware/HandleCors.h"
#include "app/Http/Middleware/PreventRequestsDuringMaintenance.h"
#include "app/Http/Middleware/RedirectIfAuthenticated.h"
#include "app/Http/Middleware/ShareErrorsFromSession.h"
#include "app/Http/Middleware/StartSession.h"
#include "app/Http/Middleware/SubstituteBindings.h"
#include "app/Http/Middleware/ThrottleRequests.h"
#include "app/Http/Middleware/TrimStrings.h"
#include "app/Http/Middleware/TrustProxies.h"
#include "app/Http/Middleware/ValidatePostSize.h"
#include "app/Http/Middleware/VerifyCsrfToken.h"
#include "app/Models/User.h"
#include "app/Services/GreetingService.h"
#include "Database/migrations/migrations.h"
#include "database/seeders/DatabaseSeeder.h"

namespace App::Providers {

class AppServiceProvider : public Illuminate::Support::ServiceProvider {
public:
    explicit AppServiceProvider(Illuminate::Application& app) : Illuminate::Support::ServiceProvider(app) {}

    void registerProvider() override {
        auto& container = app_.container();

        container.singleton<Illuminate::Database::Manager>([this](Illuminate::Container&) {
            // Driver selection via config: DB_CONNECTION = json (default) | sqlite.
            const auto databaseConfig = app_.config().get("database");
            const std::string driver = databaseConfig["default"].toString();
            if (driver == "sqlite") {
#ifdef LARAVELCPP_HAVE_SQLITE
                const std::string path = databaseConfig["connections"]["sqlite"]["database"]
                                             .toString();
                return std::make_shared<Illuminate::Database::Manager>(
                    std::make_unique<Illuminate::Database::SqliteConnection>(
                        app_.basePath(path)));
#else
                throw std::runtime_error("DB_CONNECTION=sqlite but this build has no sqlite3 driver.");
#endif
            }
            if (driver == "mysql") {
#ifdef LARAVELCPP_HAVE_MYSQL
                Illuminate::Database::MySqlConnection::Options options;
                const auto connection = databaseConfig["connections"]["mysql"];
                options.host = connection["host"].toString();
                options.port = static_cast<int>(connection["port"].asInt());
                options.database = connection["database"].toString();
                options.username = connection["username"].toString();
                options.password = connection["password"].toString();
                return std::make_shared<Illuminate::Database::Manager>(
                    std::make_unique<Illuminate::Database::MySqlConnection>(options));
#else
                throw std::runtime_error("DB_CONNECTION=mysql but this build has no MySQL driver.");
#endif
            }
            if (driver == "pgsql") {
#ifdef LARAVELCPP_HAVE_PGSQL
                Illuminate::Database::PgConnection::Options options;
                const auto connection = databaseConfig["connections"]["pgsql"];
                options.host = connection["host"].toString();
                options.port = static_cast<int>(connection["port"].asInt());
                options.database = connection["database"].toString();
                options.username = connection["username"].toString();
                options.password = connection["password"].toString();
                return std::make_shared<Illuminate::Database::Manager>(
                    std::make_unique<Illuminate::Database::PgConnection>(options));
#else
                throw std::runtime_error("DB_CONNECTION=pgsql but this build has no PostgreSQL driver.");
#endif
            }
            const std::string path = databaseConfig["connections"]["json"]["path"].toString();
            return std::make_shared<Illuminate::Database::Manager>(
                std::make_unique<Illuminate::Database::JsonConnection>(app_.basePath(path)));
        });

        container.singleton<Illuminate::Database::Migrations::Migrator>([this](Illuminate::Container& container) {
            return std::make_shared<Illuminate::Database::Migrations::Migrator>(
                *container.make<Illuminate::Database::Manager>(), ::Database::Migrations::registry());
        });

        container.singleton<Illuminate::View::Factory>([this](Illuminate::Container&) {
            return std::make_shared<Illuminate::View::Factory>(app_.basePath("resources/views"));
        });

        container.singleton<Illuminate::Auth::AuthManager>([this](Illuminate::Container& container) {
            auto manager = std::make_shared<Illuminate::Auth::AuthManager>();

            // web guard — session-backed (the v1.1.0 AuthManager logic, now SessionGuard).
            auto database = container.make<Illuminate::Database::Manager>();
            auto session = std::make_shared<Illuminate::Auth::SessionGuard>(*database);
            manager->addGuard("web", session);

            // api guard — stateless JWT. Registered only when a key/JWKS is
            // configured; otherwise requests to auth:api simply 401.
            // NOTE: singleton = guards built once per process; regenerate keys
            // (artisan jwt:keys) then restart the server to pick them up.
            const auto auth = app_.config().get("auth");
            const std::string alg = auth["jwt"]["alg"].toString();
            Illuminate::Jwt::VerifyOptions opts;
            opts.issuer = auth["jwt"]["iss"].toString();
            opts.audience = auth["jwt"]["aud"].toString();
            opts.maxLifetime = auth["jwt"]["max_lifetime"].asInt();
            opts.clockSkew = auth["jwt"]["clock_skew"].asInt();

            const std::string privPem = resolveKeyPem(auth["jwt"]["keys"]["private"],
                                                     auth["jwt"]["keys"]["private_file"]);
            const std::string pubPem = resolveKeyPem(auth["jwt"]["keys"]["public"],
                                                    auth["jwt"]["keys"]["public_file"]);
            const std::string jwksUrl = auth["jwt"]["jwks"]["url"].toString();

            std::shared_ptr<Illuminate::Auth::Guard> apiGuard;
            if (!jwksUrl.empty()) {
                // Remote JWKS path.
#ifdef LARAVELCPP_HAVE_CURL
                auto fetcher = std::make_shared<Illuminate::Jwt::CurlJwksFetcher>();
                Illuminate::Jwt::JwkResolver::Fetcher fetchFn =
                    [fetcher](const std::string& url) { return (*fetcher)(url); };
                auto resolver = std::make_shared<Illuminate::Jwt::JwkResolver>(
                    jwksUrl, fetchFn, auth["jwt"]["jwks"]["ttl"].asInt());
                Illuminate::Jwt::JwtParser parser(
                    [resolver](const std::string& kid) -> const Illuminate::Support::Value& {
                        return resolver->jwks().lookup(kid);
                    });
                apiGuard = std::make_shared<Illuminate::Auth::JwtGuard>(*database, std::move(parser), "users", opts);
#else
                std::cerr << "WARN: JWT_JWKS_URL set but libcurl not linked; api guard disabled.\n";
#endif
            } else if (!pubPem.empty()) {
                // Local PEM verify path (dev keypair from `artisan jwt:keys`).
                Illuminate::Jwt::JwtParser parser(pubPem);
                apiGuard = std::make_shared<Illuminate::Auth::JwtGuard>(*database, std::move(parser), "users", opts);
            }
            if (apiGuard) manager->addGuard("api", apiGuard);

            manager->setDefaultGuard(auth["default"].toString());
            return manager;
        });

        // Controllers: constructor injection (Laravel-style container wiring —
        // the service locator Illuminate::app() is NOT used by controllers).
        container.bind<App::Http::Controllers::LoginController>([this](Illuminate::Container& container) {
            return std::make_shared<App::Http::Controllers::LoginController>(
                *container.make<Illuminate::Auth::AuthManager>());
        });

        container.bind<App::Http::Controllers::HomeController>([this](Illuminate::Container& container) {
            return std::make_shared<App::Http::Controllers::HomeController>(
                container.make<App::Services::GreetingService>(),
                app_.router(),
                *container.make<Illuminate::Auth::AuthManager>());
        });

        container.bind<App::Http::Controllers::Api::UserController>([this](Illuminate::Container& container) {
            return std::make_shared<App::Http::Controllers::Api::UserController>(
                *container.make<Illuminate::Database::Manager>(),
                *container.make<Illuminate::Auth::AuthManager>());
        });

        // Cache: FileStore by default (persists across restarts). ArrayStore for tests.
        Illuminate::Cache::setStore(std::make_shared<Illuminate::Cache::FileStore>(
            app_.basePath("storage/framework/cache/data")));

        container.singleton<App::Services::GreetingService>([](Illuminate::Container&) {
            return std::make_shared<App::Services::GreetingService>();
        });

        // Queue: sync (default, inline) or database (persisted through the
        // active database connection — works on every engine driver).
        container.singleton<Illuminate::Queue::Queue>([this](Illuminate::Container& c) {
            const auto queueConfig = app_.config().get("queue");
            const std::string connection = queueConfig["default"].toString();
            const std::string defaultQueue = queueConfig["queue"].toString();
            if (connection == "database")
                return std::shared_ptr<Illuminate::Queue::Queue>(
                    std::make_shared<Illuminate::Queue::DatabaseQueue>(
                        *c.make<Illuminate::Database::Manager>(), defaultQueue));
            return std::shared_ptr<Illuminate::Queue::Queue>(
                std::make_shared<Illuminate::Queue::SyncQueue>());
        });

        // Demo handler: writes a row per processed job (end-to-end proof for
        // POST /api/jobs -> artisan queue:work -> GET /api/job-results).
        Illuminate::Queue::registerHandler("log_post", [this](Illuminate::Support::Value& payload) {
            Illuminate::Support::Value row = Illuminate::Support::Value::object();
            row["note"] = payload.has("note") ? payload["note"].toString() : "";
            row["created_at"] = Illuminate::Queue::nowUnix();
            app_.make<Illuminate::Database::Manager>()->query("job_results").create(row);
        });

        // Demo scheduled command (artisan schedule:run proof): queues a tick.
        Illuminate::Schedule::Schedule::command("demo:queue-tick")
            .everyMinute()
            .run([this] {
                auto queue = app_.container().make<Illuminate::Queue::Queue>();
                queue->push("log_post", [] {
                    Illuminate::Support::Value payload = Illuminate::Support::Value::object();
                    payload["note"] = "scheduled tick";
                    return payload;
                }());
            });

        bindMiddleware<App::Http::Middleware::TrustProxies>(container);
        bindMiddleware<App::Http::Middleware::HandleCors>(container);
        bindMiddleware<App::Http::Middleware::PreventRequestsDuringMaintenance>(container);
        bindMiddleware<App::Http::Middleware::ValidatePostSize>(container);
        bindMiddleware<App::Http::Middleware::TrimStrings>(container);
        bindMiddleware<App::Http::Middleware::ConvertEmptyStringsToNull>(container);
        bindMiddleware<App::Http::Middleware::EncryptCookies>(container);
        bindMiddleware<App::Http::Middleware::AddQueuedCookiesToResponse>(container);
        bindMiddleware<App::Http::Middleware::StartSession>(container);
        // Dep-aware middleware: constructor injection (no service locator).
        bindMiddleware<App::Http::Middleware::ShareErrorsFromSession>(container, [](Illuminate::Container& c) {
            return std::make_shared<App::Http::Middleware::ShareErrorsFromSession>(*c.make<Illuminate::View::Factory>());
        });
        bindMiddleware<App::Http::Middleware::VerifyCsrfToken>(container);
        bindMiddleware<App::Http::Middleware::SubstituteBindings>(container);
        bindMiddleware<App::Http::Middleware::ThrottleRequests>(container, [](Illuminate::Container& c) {
            return std::make_shared<App::Http::Middleware::ThrottleRequests>(*c.make<Illuminate::Auth::AuthManager>());
        });
        bindMiddleware<App::Http::Middleware::Authenticate>(container, [](Illuminate::Container& c) {
            return std::make_shared<App::Http::Middleware::Authenticate>(*c.make<Illuminate::Auth::AuthManager>());
        });
        bindMiddleware<App::Http::Middleware::RedirectIfAuthenticated>(container, [](Illuminate::Container& c) {
            return std::make_shared<App::Http::Middleware::RedirectIfAuthenticated>(*c.make<Illuminate::Auth::AuthManager>());
        });
    }

    void boot() override {
        auto database = app_.make<Illuminate::Database::Manager>();
        if (database->hasTable("migrations")) return;

        auto migrator = app_.make<Illuminate::Database::Migrations::Migrator>();
        migrator->run();
        Database::Seeders::DatabaseSeeder::run();
    }

private:
    template <class T>
    static void bindMiddleware(Illuminate::Container& container) {
        container.singleton(Illuminate::Support::classString<T>(), [](Illuminate::Container&) -> std::any {
            return std::shared_ptr<Illuminate::Contracts::Http::Middleware>(std::make_shared<T>());
        });
    }

    // Dep-aware variant: `make` receives the Container and constructs T with its
    // dependencies (constructor injection instead of the service locator).
    template <class T, class Make>
    static void bindMiddleware(Illuminate::Container& container, Make make) {
        container.singleton(Illuminate::Support::classString<T>(),
            [make = std::move(make)](Illuminate::Container& c) -> std::any {
                return std::shared_ptr<Illuminate::Contracts::Http::Middleware>(make(c));
            });
    }

    // Resolve a JWT PEM key: prefer an env-provided string, else read the file
    // at the configured relative path (resolved against the project base).
    std::string resolveKeyPem(const Illuminate::Support::Value& envValue,
                              const Illuminate::Support::Value& fileValue) const {
        const std::string direct = envValue.toString();
        if (!direct.empty()) return direct;
        const std::string rel = fileValue.toString();
        if (rel.empty()) return "";
        std::ifstream stream(app_.basePath(rel), std::ios::binary);
        if (!stream) return "";
        std::ostringstream ss;
        ss << stream.rdbuf();
        return ss.str();
    }
};

}
