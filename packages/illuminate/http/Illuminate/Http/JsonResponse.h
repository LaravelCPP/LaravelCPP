#pragma once
#include <string>

#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"

namespace Illuminate::Http {

class JsonResponse : public Response {
public:
    explicit JsonResponse(const Support::Value& data, int statusCode = 200) : Response(statusCode) {
        headers["Content-Type"] = "application/json";
        body = data.dump();
    }
};

}
