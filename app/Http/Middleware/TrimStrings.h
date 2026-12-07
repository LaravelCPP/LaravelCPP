#pragma once
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"

namespace App::Http::Middleware {

class TrimStrings : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        trim(request.inputData());
        return next(request);
    }

private:
    static void trim(Illuminate::Support::Value& value) {
        if (value.isString()) {
            value = Illuminate::Support::Value(Illuminate::Support::Str::trim(value.asString()));
        } else if (value.isArray()) {
            for (auto& item : value.items()) trim(item);
        } else if (value.isObject()) {
            for (auto& entry : value.entries()) trim(entry.second);
        }
    }
};

}
