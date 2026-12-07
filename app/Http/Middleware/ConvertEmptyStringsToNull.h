#pragma once
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"

namespace App::Http::Middleware {

class ConvertEmptyStringsToNull : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        convert(request.inputData());
        return next(request);
    }

private:
    static void convert(Illuminate::Support::Value& value) {
        if (value.isString() && value.asString().empty()) {
            value = Illuminate::Support::Value();
        } else if (value.isArray()) {
            for (auto& item : value.items()) convert(item);
        } else if (value.isObject()) {
            for (auto& entry : value.entries()) convert(entry.second);
        }
    }
};

}
