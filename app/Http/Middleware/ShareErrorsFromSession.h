#pragma once
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/View/Factory.h"

namespace App::Http::Middleware {

class ShareErrorsFromSession : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        auto factory = Illuminate::app().make<Illuminate::View::Factory>();
        Illuminate::Support::Value errors = Illuminate::Support::Value::object();
        Illuminate::Support::Value oldInput = Illuminate::Support::Value::object();
        if (request.session()) {
            errors = request.session()->get("errors", Illuminate::Support::Value::object());
            oldInput = request.session()->get("_old_input", Illuminate::Support::Value::object());
        }
        factory->share("errors", errors);
        factory->share("old", oldInput);
        return next(request);
    }
};

}
