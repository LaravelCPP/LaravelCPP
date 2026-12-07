#pragma once
#include <string>

#include "Illuminate/Database/Connection.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Session/Store.h"
#include "Illuminate/Support/Value.h"

namespace Illuminate::Auth {
    using Illuminate::Http::Request;

using Support::Value;

class AuthManager {
public:
    explicit AuthManager(Database::Manager& database) : database_(database) {}

    Value user(Request& request) {
        if (request.session()) {
            Value id = request.session()->get("auth_user_id");
            if (!id.isNull() && !id.toString().empty()) {
                Value found = database_.query("users").where("id", id).first();
                if (!found.isNull()) return found;
            }
        }
        const std::string token = request.bearerToken();
        if (!token.empty()) {
            Value found = database_.query("users").where("api_token", token).first();
            if (!found.isNull()) return found;
        }
        return Value();
    }

    bool check(Request& request) { return !user(request).isNull(); }

    bool attempt(Request& request, const std::string& email, const std::string& password) {
        Value found = database_.query("users").where("email", email).first();
        if (found.isNull()) return false;
        if (found["password"].toString() != password) return false;
        login(request, found);
        return true;
    }

    void login(Request& request, const Value& user) {
        if (request.session()) request.session()->put("auth_user_id", user["id"]);
    }

    void logout(Request& request) {
        if (request.session()) request.session()->forget("auth_user_id");
    }

private:
    Database::Manager& database_;
};

}
