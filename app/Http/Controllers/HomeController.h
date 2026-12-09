#pragma once
#include <memory>
#include <string>

#include "Controller.h"
#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Routing/Router.h"
#include "Illuminate/Support/Value.h"
#include "app/Models/User.h"
#include "app/Services/GreetingService.h"

namespace App::Http::Controllers {

// Dependencies via constructor injection (container binding in AppServiceProvider).
class HomeController : public Controller {
public:
    explicit HomeController(std::shared_ptr<App::Services::GreetingService> greeter,
                            Illuminate::Routing::Router& router,
                            Illuminate::Auth::AuthManager& auth)
        : greeter_(std::move(greeter)), router_(router), auth_(auth) {}

    Response index(Request& request) {
        Value data = Value::object();
        data["message"] = greeter_->greet("developer");
        data["users"] = App::Models::User::all();
        data["userCount"] = App::Models::User::count();
        data["routeCount"] = static_cast<long long>(router_.routes().size());
        data["title"] = "Welcome";
        return renderView("welcome", data);
    }

    Response about(Request& request) {
        return renderView("about", Value::object());
    }

    Response dashboard(Request& request) {
        Value data = Value::object();
        data["title"] = "Dashboard";
        data["user"] = auth_.user(request);
        data["userCount"] = App::Models::User::count();
        data["routeCount"] = static_cast<long long>(router_.routes().size());
        return renderView("dashboard", data);
    }

    Response health(Request& request) {
        Value payload = Value::object();
        payload["status"] = "ok";
        payload["framework"] = "Laravel-style C++";
        return success(payload);
    }

private:
    std::shared_ptr<App::Services::GreetingService> greeter_;
    Illuminate::Routing::Router& router_;
    Illuminate::Auth::AuthManager& auth_;
};

}
