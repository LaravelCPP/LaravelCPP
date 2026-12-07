#pragma once
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"

namespace Illuminate::Contracts::Http {
    using Illuminate::Http::Request;
    using Illuminate::Http::Response;

class Kernel {
public:
    virtual ~Kernel() = default;
    virtual Response handle(Request& request) = 0;
    virtual void terminate(Request& request, Response& response) = 0;
};

}
