#pragma once
#include <map>
#include <string>

#include "Illuminate/Http/Request.h"
#include "Illuminate/Validation/Validator.h"

namespace App::Http::Requests {

class StoreUserRequest {
public:
    static void validate(Illuminate::Http::Request& request) {
        Illuminate::Validation::Validator::validate(request, rules());
    }

    static std::map<std::string, std::string> rules() {
        return {
            {"name", "required|string|min:3|max:80"},
            {"email", "required|email|unique:users,email"},
            {"password", "required|string|min:6"},
        };
    }
};

}
