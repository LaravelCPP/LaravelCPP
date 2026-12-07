#include "routes/routes.h"

#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "app/Http/Controllers/HomeController.h"
#include "app/Http/Controllers/LoginController.h"
#include "app/Http/Controllers/UserController.h"

namespace Routes {

void registerWebRoutes(Illuminate::Application& app, Illuminate::Routing::Router& router) {
    using Illuminate::Http::Request;
    using Illuminate::Http::Response;

    router.get("/", [&app](Request& request) {
        return app.make<App::Http::Controllers::HomeController>()->index(request);
    })->name("home");

    router.get("/login", [&app](Request& request) {
        return app.make<App::Http::Controllers::LoginController>()->showLogin(request);
    })->name("login");

    router.post("/login", [&app](Request& request) {
        return app.make<App::Http::Controllers::LoginController>()->login(request);
    })->name("login.attempt");

    router.post("/logout", [&app](Request& request) {
        return app.make<App::Http::Controllers::LoginController>()->logout(request);
    })->name("logout");

    router.get("/logout", [&app](Request& request) {
        return app.make<App::Http::Controllers::LoginController>()->logout(request);
    })->name("logout.get");

    router.get("/about", [&app](Request& request) {
        return app.make<App::Http::Controllers::HomeController>()->about(request);
    })->name("about");

    router.get("/dashboard", [&app](Request& request) {
        return app.make<App::Http::Controllers::HomeController>()->dashboard(request);
    })->middleware({"auth"})->name("dashboard");

    router.get("/users", [&app](Request& request) {
        return app.make<App::Http::Controllers::UserController>()->index(request);
    })->name("users.index");

    router.get("/users/create", [&app](Request& request) {
        return app.make<App::Http::Controllers::UserController>()->create(request);
    })->name("users.create");

    router.post("/users", [&app](Request& request) {
        return app.make<App::Http::Controllers::UserController>()->store(request);
    })->name("users.store");

    router.get("/users/{user}", [&app](Request& request) {
        return app.make<App::Http::Controllers::UserController>()->show(request);
    })->name("users.show");

    router.get("/users/{user}/edit", [&app](Request& request) {
        return app.make<App::Http::Controllers::UserController>()->edit(request);
    })->name("users.edit");

    router.put("/users/{user}", [&app](Request& request) {
        return app.make<App::Http::Controllers::UserController>()->update(request);
    })->name("users.update");

    router.delete_("/users/{user}", [&app](Request& request) {
        return app.make<App::Http::Controllers::UserController>()->destroy(request);
    })->name("users.destroy");
}

}
