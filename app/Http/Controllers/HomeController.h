#pragma once
#include <memory>
#include <string>

#include "Controller.h"
#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Support/Value.h"
#include "app/Models/User.h"
#include "app/Services/GreetingService.h"

namespace App::Http::Controllers {

class HomeController : public Controller {
public:
    explicit HomeController(std::shared_ptr<App::Services::GreetingService> greeter)
        : greeter_(std::move(greeter)) {}

    Response index(Request& request) {
        Value data = Value::object();
        data["message"] = greeter_->greet("developer");
        data["users"] = App::Models::User::all();
        data["userCount"] = App::Models::User::count();
        data["routeCount"] = static_cast<long long>(Illuminate::app().router().routes().size());
        data["title"] = "Welcome";
        return renderView("welcome", data);
    }

    Response about(Request& request) {
        return renderView("about", Value::object());
    }

    Response dashboard(Request& request) {
        Value data = Value::object();
        data["title"] = "Dashboard";
        data["user"] = Illuminate::app().make<Illuminate::Auth::AuthManager>()->user(request);
        data["userCount"] = App::Models::User::count();
        data["routeCount"] = static_cast<long long>(Illuminate::app().router().routes().size());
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
};

}
