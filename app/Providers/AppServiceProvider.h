#pragma once
#include <memory>

#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Cache/Cache.h"
#include "Illuminate/Cache/Repository.h"
#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Database/Connection.h"
#include "Illuminate/Database/Migrations/Migrator.h"
#include "Illuminate/Foundation/Application.h"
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
            const std::string path = app_.config()
                .get("database.connections.json.path", "database/database.json").toString();
            return std::make_shared<Illuminate::Database::Manager>(app_.basePath(path));
        });

        container.singleton<Illuminate::Database::Migrations::Migrator>([this](Illuminate::Container& container) {
            return std::make_shared<Illuminate::Database::Migrations::Migrator>(
                *container.make<Illuminate::Database::Manager>(), ::Database::Migrations::registry());
        });

        container.singleton<Illuminate::View::Factory>([this](Illuminate::Container&) {
            return std::make_shared<Illuminate::View::Factory>(app_.basePath("resources/views"));
        });

        container.bind<Illuminate::Auth::AuthManager>([this](Illuminate::Container& container) {
            return std::make_shared<Illuminate::Auth::AuthManager>(
                *container.make<Illuminate::Database::Manager>());
        });

        // Cache: FileStore by default (persists across restarts). ArrayStore for tests.
        Illuminate::Cache::setStore(std::make_shared<Illuminate::Cache::FileStore>(
            app_.basePath("storage/framework/cache/data")));

        container.singleton<App::Services::GreetingService>([](Illuminate::Container&) {
            return std::make_shared<App::Services::GreetingService>();
        });

        container.bind<App::Http::Controllers::HomeController>([this](Illuminate::Container& container) {
            return std::make_shared<App::Http::Controllers::HomeController>(
                container.make<App::Services::GreetingService>());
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
        bindMiddleware<App::Http::Middleware::ShareErrorsFromSession>(container);
        bindMiddleware<App::Http::Middleware::VerifyCsrfToken>(container);
        bindMiddleware<App::Http::Middleware::SubstituteBindings>(container);
        bindMiddleware<App::Http::Middleware::ThrottleRequests>(container);
        bindMiddleware<App::Http::Middleware::Authenticate>(container);
        bindMiddleware<App::Http::Middleware::RedirectIfAuthenticated>(container);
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
};

}
