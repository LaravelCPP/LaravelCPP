#pragma once
#include <string>
#include <vector>

#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/JsonResponse.h"
#include "Illuminate/Http/RedirectResponse.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"

namespace App::Http::Middleware {

// Dependencies via constructor injection (container binding in AppServiceProvider).
class Authenticate : public Illuminate::Contracts::Http::Middleware {
public:
    explicit Authenticate(Illuminate::Auth::AuthManager& auth) : auth_(auth) {}

    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        // params[0] = guard name (e.g. "api" for `auth:api`); empty -> default.
        const std::string guardName = params.empty() ? std::string() : params[0];
        auto guard = auth_.guard(guardName);
        if (guard && guard->check(request)) return next(request);

        if (request.expectsJson()) {
            Illuminate::Support::Value payload = Illuminate::Support::Value::object();
            payload["message"] = "Unauthenticated.";
            return Illuminate::Http::JsonResponse(payload, 401);
        }
        return Illuminate::Http::RedirectResponse("/login");
    }

private:
    Illuminate::Auth::AuthManager& auth_;
};

}
