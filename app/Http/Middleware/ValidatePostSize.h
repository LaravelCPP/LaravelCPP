#pragma once
#include <cstdlib>
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"

namespace App::Http::Middleware {

class ValidatePostSize : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        const std::string length = request.header("content-length");
        if (!length.empty() && std::atoll(length.c_str()) > 8388608) {
            Illuminate::Http::Response response("Payload Too Large", 413);
            response.headers["Content-Type"] = "text/plain";
            return response;
        }
        return next(request);
    }
};

}
