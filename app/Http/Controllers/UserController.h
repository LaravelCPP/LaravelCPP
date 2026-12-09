#pragma once
#include <string>

#include "Controller.h"
#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Exceptions/HttpException.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"
#include "app/Http/Requests/StoreUserRequest.h"
#include "app/Models/User.h"

namespace App::Http::Controllers {

using Illuminate::Http::Request;
using Illuminate::Http::Response;
using Illuminate::Support::Value;

class UserController : public Controller {
public:
    Response index(Request& request) {
        Value data = Value::object();
        data["users"] = App::Models::User::all();
        data["title"] = "Users";
        if (request.session() && request.session()->has("errors")) data["errors"] = request.session()->get("errors");
        return renderView("users.index", data);
    }

    Response show(Request& request) {
        Value user = App::Models::User::find(request.route("user"));
        if (user.isNull()) throw Illuminate::Http::Exceptions::NotFoundHttpException("User not found.");
        Value data = Value::object();
        data["user"] = user;
        data["title"] = user["name"];
        return renderView("users.show", data);
    }

    Response create(Request& request) { return renderView("users.create", Value::object()); }

    Response store(Request& request) {
        App::Http::Requests::StoreUserRequest form{request};  // validates in ctor
        (void)form;
        Value payload = Value::object();
        payload["name"] = request.input("name").toString();
        payload["email"] = request.input("email").toString();
        payload["password"] = request.input("password").toString();
        payload["api_token"] = "token-" + Illuminate::Support::Str::random(24);
        App::Models::User::create(payload);
        return Response::redirect("/users");
    }

    Response edit(Request& request) { return show(request); }

    Response update(Request& request) {
        Value user = App::Models::User::find(request.route("user"));
        if (user.isNull()) throw Illuminate::Http::Exceptions::NotFoundHttpException("User not found.");
        Value changes = Value::object();
        if (!request.input("name").isNull()) changes["name"] = request.input("name");
        if (!request.input("email").isNull()) changes["email"] = request.input("email");
        App::Models::User::updateById(user["id"], changes);
        return Response::redirect("/users/" + user["id"].toString());
    }

    Response destroy(Request& request) {
        App::Models::User::destroy(request.route("user"));
        return Response::redirect("/users");
    }
};

}
