#pragma once
// ThrottleRequests middleware — OWASP ASVS V2.2.1 brute-force defense.
// Built on illuminate/cache RateLimiter (was file-based manual, now atomic via Cache).
#include <string>
#include <vector>

#include "Illuminate/Cache/Cache.h"
#include "Illuminate/Cache/RateLimiter.h"
#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"

namespace App::Http::Middleware {

// Dependencies via constructor injection (container binding in AppServiceProvider).
class ThrottleRequests : public Illuminate::Contracts::Http::Middleware {
public:
    explicit ThrottleRequests(Illuminate::Auth::AuthManager& auth) : auth_(auth) {}

    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                       const std::vector<std::string>& params = {}) override {
        int maxAttempts = params.size() > 0 ? std::atoi(params[0].c_str()) : 60;
        if (maxAttempts <= 0) maxAttempts = 60;
        int decaySeconds = params.size() > 1 ? std::atoi(params[1].c_str()) : 60;
        if (decaySeconds <= 0) decaySeconds = 60;

        // Key by IP + path. Authenticated user id takes priority (per-user throttle).
        std::string throttleKey = request.ip() + "|" + request.path();
        if (auth_.check(request)) {
            Illuminate::Support::Value user = auth_.user(request);
            if (!user.isNull() && user.has("id"))
                throttleKey = "user:" + user["id"].toString() + "|" + request.path();
        }

        Illuminate::Cache::RateLimiter limiter(Illuminate::Cache::defaultStore());
        if (limiter.tooManyAttempts(throttleKey, maxAttempts)) {
            Illuminate::Http::Response response("Too Many Requests", 429);
            response.headers["Retry-After"] = std::to_string(decaySeconds);
            response.headers["X-RateLimit-Limit"] = std::to_string(maxAttempts);
            response.headers["X-RateLimit-Remaining"] = "0";
            return response;
        }

        int remaining = limiter.hit(throttleKey, decaySeconds, maxAttempts);
        Illuminate::Http::Response response = next(request);
        response.headers["X-RateLimit-Limit"] = std::to_string(maxAttempts);
        response.headers["X-RateLimit-Remaining"] = std::to_string(remaining);
        return response;
    }

private:
    Illuminate::Auth::AuthManager& auth_;
};

}  // namespace App::Http::Middleware
