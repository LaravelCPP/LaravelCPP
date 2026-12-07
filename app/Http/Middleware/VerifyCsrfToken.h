#pragma once
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"

namespace App::Http::Middleware {

class VerifyCsrfToken : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        if (request.isMethod("GET") || request.isMethod("HEAD") || request.isMethod("OPTIONS")) return next(request);
        auto session = request.session();
        if (!session) return next(request);

        std::string token = request.input("_token").toString();
        if (token.empty()) token = request.header("x-csrf-token");
        if (token.empty()) token = request.header("x-xsrf-token");

        if (token != session->token()) {
            if (request.expectsJson()) {
                Illuminate::Support::Value payload = Illuminate::Support::Value::object();
                payload["message"] = "CSRF token mismatch.";
                return Illuminate::Http::Response::json(payload, 419);
            }
            return Illuminate::Http::Response::html("<h1>419 Page Expired</h1>", 419);
        }
        return next(request);
    }
};

}
