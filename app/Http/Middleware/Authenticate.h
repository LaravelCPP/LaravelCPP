#pragma once
#include <string>
#include <vector>

#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/JsonResponse.h"
#include "Illuminate/Http/RedirectResponse.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"

namespace App::Http::Middleware {

class Authenticate : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        auto auth = Illuminate::app().make<Illuminate::Auth::AuthManager>();
        // params[0] = guard name (e.g. "api" for `auth:api`); empty -> default.
        const std::string guardName = params.empty() ? std::string() : params[0];
        auto guard = auth->guard(guardName);
        if (guard && guard->check(request)) return next(request);

        if (request.expectsJson()) {
            Illuminate::Support::Value payload = Illuminate::Support::Value::object();
            payload["message"] = "Unauthenticated.";
            return Illuminate::Http::JsonResponse(payload, 401);
        }
        return Illuminate::Http::RedirectResponse("/login");
    }
};

}
