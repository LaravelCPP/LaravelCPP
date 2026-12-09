#pragma once
#include "Controller.h"
#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Support/Value.h"

namespace App::Http::Controllers {

using Illuminate::Http::Request;
using Illuminate::Http::Response;
using Illuminate::Support::Value;

// Dependencies via constructor injection (container binding in AppServiceProvider).
class LoginController : public Controller {
public:
    explicit LoginController(Illuminate::Auth::AuthManager& auth) : auth_(auth) {}

    Response showLogin(Request& request) {
        Value data = Value::object();
        if (request.session() && request.session()->has("error"))
            data["error"] = request.session()->get("error");
        return renderView("auth.login", data);
    }

    Response login(Request& request) {
        if (auth_.attempt(request, request.input("email").toString(), request.input("password").toString()))
            return Response::redirect("/");
        if (request.session()) request.session()->flash("error", "These credentials do not match our records.");
        return Response::redirect("/login");
    }

    Response logout(Request& request) {
        auth_.logout(request);
        return Response::redirect("/");
    }

private:
    Illuminate::Auth::AuthManager& auth_;
};

}
