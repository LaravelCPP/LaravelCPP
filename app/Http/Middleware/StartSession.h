#pragma once
#include <memory>
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Http/Session/Store.h"
#include "Illuminate/Support/helpers.h"

namespace App::Http::Middleware {

class StartSession : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        std::string id = request.cookie("mini_laravel_session");
        if (!Illuminate::Http::Session::Store::validId(id)) id = Illuminate::Http::Session::Store::generateId();
        auto session = std::make_shared<Illuminate::Http::Session::Store>(
            id, Illuminate::base_path("storage/framework/sessions"));
        session->load();
        session->token();
        request.setSession(session);

        Illuminate::Http::Response response = next(request);
        session->save();
        response.headers["Set-Cookie"] = "mini_laravel_session=" + id + "; Path=/; HttpOnly";
        return response;
    }
};

}
