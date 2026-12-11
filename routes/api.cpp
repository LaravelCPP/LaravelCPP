#include "routes/routes.h"

#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Queue/Queue.h"
#include "Illuminate/Support/Value.h"
#include "app/Http/Controllers/Api/UserController.h"
#include "app/Http/Controllers/HomeController.h"

namespace Routes {

void registerApiRoutes(Illuminate::Application& app, Illuminate::Routing::Router& router) {
    using Illuminate::Http::Request;
    using Illuminate::Http::Response;
    using Illuminate::Support::Value;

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

    // Demo queue surface: push a job, inspect the queue size and results.
    // JWT-protected (auth:api) — these mutate/query application state.
    router.post("/jobs", [&app](Request& request) {
        auto queue = app.make<Illuminate::Queue::Queue>();
        queue->push(request.input("name", "log_post").toString(), request.all());
        Value payload = Value::object();
        payload["message"] = "Job pushed.";
        return Illuminate::Http::Response::json(payload, 201);
    })->middleware({"auth:api"})->name("api.jobs.push");

    router.get("/jobs", [&app](Request& request) {
        auto queue = app.make<Illuminate::Queue::Queue>();
        Value payload = Value::object();
        payload["size"] = queue->size();
        return Illuminate::Http::Response::json(payload, 200);
    })->middleware({"auth:api"})->name("api.jobs.size");

    router.get("/job-results", [&app](Request& request) {
        auto& database = *app.make<Illuminate::Database::Manager>();
        Value rows = database.query("job_results").orderBy("id", false).get();
        Value payload = Value::object();
        payload["data"] = rows;
        return Illuminate::Http::Response::json(payload, 200);
    })->middleware({"auth:api"})->name("api.jobs.results");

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
