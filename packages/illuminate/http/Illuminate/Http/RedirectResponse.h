#pragma once
#include <string>

#include "Illuminate/Http/Response.h"

namespace Illuminate::Http {

class RedirectResponse : public Response {
public:
    explicit RedirectResponse(std::string location, int statusCode = 302) : Response(statusCode) {
        headers["Location"] = std::move(location);
        headers["Content-Type"] = "text/html; charset=UTF-8";
    }
};

}
