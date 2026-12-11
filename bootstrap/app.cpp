#include "bootstrap/app.h"

#include <memory>

#include "Illuminate/Foundation/Application.h"
#include "app/Console/Kernel.h"
#include "app/Http/Kernel.h"
#include "bootstrap/providers.h"
#include "config/config.h"

namespace Bootstrap {

// Composition root: THE only place that creates the Application and sets the
// process-global instance (Application::setInstance). Everything downstream is
// wired by constructor injection through the container (AppServiceProvider);
// the global instance is only read by the sanctioned helper/facade layer
// (bootstrap/helpers.cpp, View Expression config(), Console Kernel basePath).
Illuminate::Application& bootstrap() {
    static std::unique_ptr<Illuminate::Application> application;

    application = std::make_unique<Illuminate::Application>();
    Illuminate::Application& app = *application;
    Illuminate::Application::setInstance(&app);

    app.loadEnvironmentFile(app.basePath(".env"));
    app.config().set("app", Config::loadAppConfig());
    app.config().set("database", Config::loadDatabaseConfig());
    app.config().set("auth", Config::loadAuthConfig());
    app.config().set("queue", Config::loadQueueConfig());

    app.container().singleton<Illuminate::Contracts::Http::Kernel>([&app](Illuminate::Container&) {
        return std::make_shared<App::Http::Kernel>(app);
    });

    app.container().bind<App::Console::Kernel>([&app](Illuminate::Container&) {
        return std::make_shared<App::Console::Kernel>(app);
    });

    app.setProviders(makeProviders(app));
    app.registerProviders();
    app.bootProviders();

    return app;
}

}
