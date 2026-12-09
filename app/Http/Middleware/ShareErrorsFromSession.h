#pragma once
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/View/Factory.h"

namespace App::Http::Middleware {

// Dependencies via constructor injection (container binding in AppServiceProvider).
class ShareErrorsFromSession : public Illuminate::Contracts::Http::Middleware {
public:
    explicit ShareErrorsFromSession(Illuminate::View::Factory& factory) : factory_(factory) {}

    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        Illuminate::Support::Value errors = Illuminate::Support::Value::object();
        Illuminate::Support::Value oldInput = Illuminate::Support::Value::object();
        if (request.session()) {
            errors = request.session()->get("errors", Illuminate::Support::Value::object());
            oldInput = request.session()->get("_old_input", Illuminate::Support::Value::object());
        }
        factory_.share("errors", errors);
        factory_.share("old", oldInput);
        return next(request);
    }

private:
    Illuminate::View::Factory& factory_;
};

}
