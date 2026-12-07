#pragma once
#include <functional>
#include <string>
#include <vector>

#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"

namespace Illuminate::Contracts::Http {
    using Illuminate::Http::Request;
    using Illuminate::Http::Response;

using Next = std::function<Response(Request&)>;

class Middleware {
public:
    virtual ~Middleware() = default;
    virtual Response handle(Request& request, Next next, const std::vector<std::string>& params = {}) = 0;
};

}
