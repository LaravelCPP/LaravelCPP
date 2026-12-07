#pragma once
#include <string>
#include <vector>

#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/RedirectResponse.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"

namespace App::Http::Middleware {

class RedirectIfAuthenticated : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        auto auth = Illuminate::app().make<Illuminate::Auth::AuthManager>();
        if (auth->check(request)) return Illuminate::Http::RedirectResponse("/");
        return next(request);
    }
};

}
