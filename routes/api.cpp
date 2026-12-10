#include "routes/routes.h"

#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "app/Http/Controllers/Api/UserController.h"
#include "app/Http/Controllers/HomeController.h"

namespace Routes {

void registerApiRoutes(Illuminate::Application& app, Illuminate::Routing::Router& router) {
    using Illuminate::Http::Request;
    using Illuminate::Http::Response;

    router.get("/health", [&app](Request& request) {
        return app.make<App::Http::Controllers::HomeController>()->health(request);
    })->name("api.health");

    router.get("/users", [&app](Request& request) {
        return app.make<App::Http::Controllers::Api::UserController>()->index(request);
    })->name("api.users.index");

    // Stateless JWT login: validate credentials, mint an RS256 token.
    router.post("/login", [&app](Request& request) {
        return app.make<App::Http::Controllers::Api::UserController>()->login(request);
    })->name("api.login");

    // Refresh token rotation (reuse of a consumed refresh burns the family).
    router.post("/refresh", [&app](Request& request) {
        return app.make<App::Http::Controllers::Api::UserController>()->refresh(request);
    })->name("api.refresh");

    // Authenticated endpoint: JwtGuard resolves the bearer token -> user.
    router.get("/me", [&app](Request& request) {
        return app.make<App::Http::Controllers::Api::UserController>()->me(request);
    })->middleware({"auth:api"})->name("api.me");

    router.post("/users", [&app](Request& request) {
        return app.make<App::Http::Controllers::Api::UserController>()->store(request);
    })->name("api.users.store");

    router.get("/users/{user}", [&app](Request& request) {
        return app.make<App::Http::Controllers::Api::UserController>()->show(request);
    })->middleware({"auth:api"})->name("api.users.show");

    router.put("/users/{user}", [&app](Request& request) {
        return app.make<App::Http::Controllers::Api::UserController>()->update(request);
    })->middleware({"auth:api"})->name("api.users.update");

    router.delete_("/users/{user}", [&app](Request& request) {
        return app.make<App::Http::Controllers::Api::UserController>()->destroy(request);
    })->middleware({"auth:api"})->name("api.users.destroy");
}

}
