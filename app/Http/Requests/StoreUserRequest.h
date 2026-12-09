#pragma once
#include <map>
#include <string>

#include "Illuminate/Http/Request.h"
#include "Illuminate/Validation/FormRequest.h"

namespace App::Http::Requests {

// FormRequest (CRTP): rules via RULES macro, authorize via AUTHORIZED.
// Construction validates — `StoreUserRequest form{request};` throws
// ValidationException (422) or AuthorizationException (403) on failure.
struct StoreUserRequest : Illuminate::Validation::FormRequest<StoreUserRequest> {
    using FormRequest<StoreUserRequest>::FormRequest;
    RULES({"name", "required|string|min:3|max:80"},
          {"email", "required|email|unique:users,email"},
          {"password", "required|string|min:6"})
    AUTHORIZED(true)
};

}  // namespace App::Http::Requests
