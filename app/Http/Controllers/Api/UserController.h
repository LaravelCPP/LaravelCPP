#pragma once
#include <fstream>
#include <sstream>

#include "../Controller.h"
#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Database/Connection.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Hashing/Hash.h"
#include "Illuminate/Http/Exceptions/HttpException.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Jwt/Jwt.h"
#include "Illuminate/Jwt/RefreshToken.h"
#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/Support/helpers.h"
#include "app/Http/Requests/StoreUserRequest.h"
#include "app/Models/User.h"

namespace App::Http::Controllers::Api {

using Illuminate::Http::Request;
using Illuminate::Http::Response;
using Illuminate::Support::Value;

class UserController : public Controller {
public:
    // Dependencies via constructor injection (container binding in AppServiceProvider).
    // The Illuminate::config()/base_path() free helpers used below are the
    // sanctioned helper layer (Laravel-style); the service locator is not.
    explicit UserController(Illuminate::Database::Manager& database,
                            Illuminate::Auth::AuthManager& auth)
        : database_(database), auth_(auth) {}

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
        // ?with=posts[,other] — eager-load declared relations onto the row.
        std::vector<std::string> eager;
        const std::string with = request.query("with").toString();
        if (!with.empty())
            for (const auto& name : Illuminate::Support::Str::split(with, ','))
                eager.push_back(Illuminate::Support::Str::trim(name));
        if (!eager.empty()) {
            // with() operates on a row array — wrap, eager-load, unwrap.
            Value list = Value::array();
            list.push(user);
            list = App::Models::User::with(list, eager);
            if (list.isArray() && !list.items().empty()) user = list.items().front();
        }
        Value payload = Value::object();
        payload["data"] = App::Models::User::present(user);
        return success(payload);
    }

    Response store(Request& request) {
        App::Http::Requests::StoreUserRequest form{request};  // validates in ctor
        (void)form;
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

    // POST /api/login — validate credentials, mint an RS256 access + refresh pair.
    Response login(Request& request) {
        const std::string email = request.input("email").toString();
        const std::string password = request.input("password").toString();
        auto deny = []() {
            Value body = Value::object();
            body["message"] = "Invalid credentials.";
            return Response::json(body, 401);
        };
        if (email.empty() || password.empty()) return deny();

        auto& database = database_;
        Value user = database.query("users").where("email", email).first();
        if (user.isNull() || !Illuminate::Hashing::check(password, user["password"].toString())) {
            // OWASP V2.1.7: generic error — no user-enumeration via response body.
            return deny();
        }

        Illuminate::Jwt::RefreshService service = makeRefreshService();
        const std::string sid = Illuminate::Support::Str::random(16);  // fresh family per login
        Illuminate::Jwt::TokenPair pair = service.issue(
            user["id"].toString(), sid, refreshVerifyOptions());

        Value data = Value::object();
        data["token"] = pair.accessToken;
        data["refresh_token"] = pair.refreshToken;
        data["token_type"] = "Bearer";
        data["expires_in"] = Illuminate::config("auth.jwt.ttl", 900).asInt();
        data["user"] = App::Models::User::present(user);
        return success(data);
    }

    // POST /api/refresh — rotate the refresh token family (OWASP: rotation +
    // reuse detection; presenting a consumed refresh burns the whole family).
    Response refresh(Request& request) {
        const std::string refreshToken = request.input("refresh_token").toString();
        Value body = Value::object();
        if (refreshToken.empty()) {
            body["message"] = "The refresh_token field is required.";
            return Response::json(body, 422);
        }
        Illuminate::Jwt::RefreshService service = makeRefreshService();
        try {
            Illuminate::Jwt::TokenPair pair = service.rotate(refreshToken, refreshVerifyOptions());
            Value data = Value::object();
            data["token"] = pair.accessToken;
            data["refresh_token"] = pair.refreshToken;
            data["token_type"] = "Bearer";
            data["expires_in"] = Illuminate::config("auth.jwt.ttl", 900).asInt();
            return success(data);
        } catch (const Illuminate::Jwt::JwtException& e) {
            body["message"] = e.what();
            return Response::json(body, 401);
        }
    }

    // GET /api/me — protected by auth:api (JwtGuard). Returns the resolved user.
    Response me(Request& request) {
        auto guard = auth_.guard("api");
        Value user = guard ? guard->user(request) : Value();
        if (user.isNull()) {
            Value body = Value::object();
            body["message"] = "Unauthenticated.";
            return Response::json(body, 401);
        }
        Value data = Value::object();
        data["data"] = App::Models::User::present(user);
        return success(data);
    }

private:
    Response createdResponse(const Value& data) { return Response::json(data, 201); }

    Illuminate::Database::Manager& database_;
    Illuminate::Auth::AuthManager& auth_;

    static std::string readJwtPrivateKey() {
        const auto keys = Illuminate::config("auth.jwt.keys");
        const std::string direct = keys["private"].toString();
        if (!direct.empty()) return direct;
        const std::string rel = keys["private_file"].toString();
        if (rel.empty()) return "";
        std::ifstream stream(Illuminate::base_path(rel), std::ios::binary);
        if (!stream) return "";
        std::ostringstream ss;
        ss << stream.rdbuf();
        return ss.str();
    }

    static std::string readJwtPublicKey() {
        const auto keys = Illuminate::config("auth.jwt.keys");
        const std::string direct = keys["public"].toString();
        if (!direct.empty()) return direct;
        const std::string rel = keys["public_file"].toString();
        if (rel.empty()) return "";
        std::ifstream stream(Illuminate::base_path(rel), std::ios::binary);
        if (!stream) return "";
        std::ostringstream ss;
        ss << stream.rdbuf();
        return ss.str();
    }

    // Refresh tokens live up to refresh_ttl (7d), so their VerifyOptions must
    // allow that lifetime — the access-token cap (900s) would reject them.
    static Illuminate::Jwt::VerifyOptions refreshVerifyOptions() {
        Illuminate::Jwt::VerifyOptions opts;
        opts.issuer = Illuminate::config("auth.jwt.iss").toString();
        opts.audience = Illuminate::config("auth.jwt.aud").toString();
        opts.maxLifetime = Illuminate::config("auth.jwt.refresh_ttl", 604800).asInt();
        return opts;
    }

    // shortcut: PEM re-read + key parse per request — fine for dev; hoist to a
    //   container singleton if profiling shows it matters.
    static Illuminate::Jwt::RefreshService makeRefreshService() {
        static Illuminate::Jwt::CacheRefreshTokenStore store;  // stateless facade over Cache
        const auto jwtCfg = Illuminate::config("auth.jwt");
        return Illuminate::Jwt::RefreshService(
            Illuminate::Jwt::JwtBuilder(readJwtPrivateKey()),
            Illuminate::Jwt::JwtParser(readJwtPublicKey()),
            store,
            jwtCfg["refresh_ttl"].asInt());
    }
};

}
