#pragma once
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Routing/Router.h"
#include "Illuminate/Support/ServiceProvider.h"
#include "routes/routes.h"

namespace App::Providers {

class RouteServiceProvider : public Illuminate::Support::ServiceProvider {
public:
    explicit RouteServiceProvider(Illuminate::Application& app) : Illuminate::Support::ServiceProvider(app) {}

    void boot() override {
        app_.router().group(
            Illuminate::Routing::GroupAttributes().withMiddleware({"web"}),
            [this](Illuminate::Routing::Router& router) { Routes::registerWebRoutes(app_, router); });

        app_.router().group(
            Illuminate::Routing::GroupAttributes().withPrefix("api").withMiddleware({"api"}),
            [this](Illuminate::Routing::Router& router) { Routes::registerApiRoutes(app_, router); });
    }
};

}
