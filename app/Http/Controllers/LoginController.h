#pragma once
#include "Controller.h"
#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Support/Value.h"

namespace App::Http::Controllers {

using Illuminate::Http::Request;
using Illuminate::Http::Response;
using Illuminate::Support::Value;

class LoginController : public Controller {
public:
    Response showLogin(Request& request) {
        Value data = Value::object();
        if (request.session() && request.session()->has("error"))
            data["error"] = request.session()->get("error");
        return renderView("auth.login", data);
    }

    Response login(Request& request) {
        auto auth = Illuminate::app().make<Illuminate::Auth::AuthManager>();
        if (auth->attempt(request, request.input("email").toString(), request.input("password").toString()))
            return Response::redirect("/");
        if (request.session()) request.session()->flash("error", "These credentials do not match our records.");
        return Response::redirect("/login");
    }

    Response logout(Request& request) {
        auto auth = Illuminate::app().make<Illuminate::Auth::AuthManager>();
        auth->logout(request);
        return Response::redirect("/");
    }
};

}
