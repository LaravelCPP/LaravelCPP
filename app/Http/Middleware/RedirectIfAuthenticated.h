#pragma once
#include <string>
#include <vector>

#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/RedirectResponse.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"

namespace App::Http::Middleware {

// Dependencies via constructor injection (container binding in AppServiceProvider).
class RedirectIfAuthenticated : public Illuminate::Contracts::Http::Middleware {
public:
    explicit RedirectIfAuthenticated(Illuminate::Auth::AuthManager& auth) : auth_(auth) {}

    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        if (auth_.check(request)) return Illuminate::Http::RedirectResponse("/");
        return next(request);
    }

private:
    Illuminate::Auth::AuthManager& auth_;
};

}
