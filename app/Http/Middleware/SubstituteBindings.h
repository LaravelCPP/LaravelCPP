#pragma once
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Exceptions/HttpException.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"
#include "app/Models/User.h"

namespace App::Http::Middleware {

class SubstituteBindings : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        if (request.routeParams().has("user")) {
            Illuminate::Support::Value user = App::Models::User::find(request.route("user"));
            if (user.isNull()) throw Illuminate::Http::Exceptions::NotFoundHttpException("User not found.");
            request.attributes()["user"] = user;
        }
        return next(request);
    }
};

}
