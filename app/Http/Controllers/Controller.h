#pragma once
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"

namespace App::Http::Controllers {

using Illuminate::Http::Request;
using Illuminate::Http::Response;
using Illuminate::Support::Value;

class Controller {
protected:
    Response renderView(const std::string& name, const Value& data = Value::object(), int status = 200) {
        return Response::view(name, data, status);
    }

    Response success(const Value& data = Value::object(), int status = 200) {
        return Response::json(data, status);
    }

    Response created(const Value& data) { return Response::json(data, 201); }

    Response noContent() { return Response::noContent(); }
};

}
