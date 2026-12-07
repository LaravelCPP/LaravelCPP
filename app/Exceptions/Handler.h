#pragma once
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Exceptions/HttpException.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/Validation/Validator.h"

namespace App::Exceptions {

using Illuminate::Application;
using Illuminate::Http::Request;
using Illuminate::Http::Response;
using Illuminate::Support::Value;

class Handler {
public:
    explicit Handler(Application& app) : app_(app) {}

    Response render(Request& request, const Illuminate::Http::Exceptions::HttpException& exception) {
        const int status = exception.statusCode();
        if (request.expectsJson()) return Response::json(message(exception.what()), status);

        const std::string title = Response::reason(status);
        return Response::html(errorPage(title, exception.what()), status);
    }

    Response render(Request& request, const Illuminate::Validation::ValidationException& exception) {
        if (request.expectsJson()) {
            Value payload = Value::object();
            payload["message"] = std::string(exception.what());
            payload["errors"] = exception.errors();
            return Response::json(payload, 422);
        }
        if (request.session()) {
            request.session()->flash("errors", exception.errors());
            request.session()->flash("_old_input", request.all());
        }
        const std::string back = request.header("referer", "/");
        return Response::redirect(back.empty() ? "/" : back);
    }

    Response render(Request& request, const std::exception& exception) {
        if (request.expectsJson()) return Response::json(message(exception.what()), 500);
        std::string detail = debug() ? exception.what() : "Something went wrong.";
        return Response::html(errorPage("Server Error", detail), 500);
    }

private:
    static Value message(const std::string& text) {
        Value payload = Value::object();
        payload["message"] = text;
        return payload;
    }

    bool debug() const { return app_.config().get("app.debug", Value(false)).truthy(); }

    static std::string errorPage(const std::string& title, const std::string& detail) {
        return "<!doctype html><html><head><meta charset=\"utf-8\"><title>" + title +
               "</title><style>body{font-family:system-ui;background:#111827;color:#e5e7eb;display:grid;place-items:center;height:100vh;margin:0}"
               "div{text-align:center}h1{font-size:64px;margin:0}p{color:#9ca3af}</style></head><body><div><h1>" +
               title + "</h1><p>" + detail + "</p></div></body></html>";
    }

    Application& app_;
};

}
