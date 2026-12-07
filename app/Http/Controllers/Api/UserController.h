#pragma once
#include "../Controller.h"
#include "Illuminate/Http/Exceptions/HttpException.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Support/Value.h"
#include "app/Http/Requests/StoreUserRequest.h"
#include "app/Models/User.h"

namespace App::Http::Controllers::Api {

using Illuminate::Http::Request;
using Illuminate::Http::Response;
using Illuminate::Support::Value;

class UserController : public Controller {
public:
    Response index(Request& request) {
        const Value all = App::Models::User::all();
        Value payload = Value::object();
        Value rows = Value::array();
        for (const auto& row : all.items()) rows.push(App::Models::User::present(row));
        payload["data"] = rows;
        return success(payload);
    }

    Response show(Request& request) {
        Value user = App::Models::User::find(request.route("user"));
        if (user.isNull()) throw Illuminate::Http::Exceptions::NotFoundHttpException("User not found.");
        Value payload = Value::object();
        payload["data"] = App::Models::User::present(user);
        return success(payload);
    }

    Response store(Request& request) {
        App::Http::Requests::StoreUserRequest::validate(request);
        Value payload = Value::object();
        payload["name"] = request.input("name").toString();
        payload["email"] = request.input("email").toString();
        payload["password"] = request.input("password").toString();
        payload["api_token"] = "token-" + Illuminate::Support::Str::random(24);
        Value created = App::Models::User::create(payload);
        Value response = Value::object();
        response["data"] = App::Models::User::present(created);
        return createdResponse(response);
    }

    Response update(Request& request) {
        Value user = App::Models::User::find(request.route("user"));
        if (user.isNull()) throw Illuminate::Http::Exceptions::NotFoundHttpException("User not found.");
        Value changes = Value::object();
        if (!request.input("name").isNull()) changes["name"] = request.input("name");
        if (!request.input("email").isNull()) changes["email"] = request.input("email");
        Value updated = App::Models::User::updateById(user["id"], changes);
        Value payload = Value::object();
        payload["data"] = App::Models::User::present(updated);
        return success(payload);
    }

    Response destroy(Request& request) {
        App::Models::User::destroy(request.route("user"));
        return noContent();
    }

private:
    Response createdResponse(const Value& data) { return Response::json(data, 201); }
};

}
