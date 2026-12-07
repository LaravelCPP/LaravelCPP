#pragma once
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"

namespace App::Http::Middleware {

class HandleCors : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        if (request.isMethod("OPTIONS")) {
            Illuminate::Http::Response response = Illuminate::Http::Response::noContent();
            decorate(response);
            return response;
        }
        Illuminate::Http::Response response = next(request);
        decorate(response);
        return response;
    }

private:
    static void decorate(Illuminate::Http::Response& response) {
        response.headers["Access-Control-Allow-Origin"] = "*";
        response.headers["Access-Control-Allow-Methods"] = "GET, POST, PUT, PATCH, DELETE, OPTIONS";
        response.headers["Access-Control-Allow-Headers"] = "Content-Type, Authorization, X-CSRF-TOKEN";
    }
};

}
