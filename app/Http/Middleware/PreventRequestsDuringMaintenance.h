#pragma once
#include <filesystem>
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/helpers.h"

namespace App::Http::Middleware {

class PreventRequestsDuringMaintenance : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        if (!std::filesystem::exists(Illuminate::base_path("storage/framework/down"))) return next(request);
        Illuminate::Http::Response response("Service Unavailable", 503);
        response.headers["Content-Type"] = "text/plain";
        response.headers["Retry-After"] = "60";
        return response;
    }
};

}
