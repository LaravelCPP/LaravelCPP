#pragma once
#include <map>
#include <string>

#include "Illuminate/Support/Value.h"
#include "Illuminate/Support/helpers.h"

namespace Illuminate::Http {

using Support::Value;

class Response {
public:
    int status = 200;
    std::map<std::string, std::string> headers;
    std::string body;

    Response() = default;
    explicit Response(std::string content, int statusCode = 200) : status(statusCode), body(std::move(content)) {}
    explicit Response(int statusCode) : status(statusCode) {}

    static Response make(std::string content, int statusCode = 200) { return Response(std::move(content), statusCode); }

    static Response html(std::string content, int statusCode = 200) {
        Response response(std::move(content), statusCode);
        response.headers["Content-Type"] = "text/html; charset=UTF-8";
        return response;
    }

    static Response json(const Value& data, int statusCode = 200) {
        Response response(data.dump(), statusCode);
        response.headers["Content-Type"] = "application/json";
        return response;
    }

    static Response jsonRaw(std::string content, int statusCode = 200) {
        Response response(std::move(content), statusCode);
        response.headers["Content-Type"] = "application/json";
        return response;
    }

    static Response redirect(std::string location, int statusCode = 302) {
        Response response("", statusCode);
        response.headers["Location"] = std::move(location);
        response.headers["Content-Type"] = "text/html; charset=UTF-8";
        return response;
    }

    static Response view(const std::string& name, const Value& data = Value::object(), int statusCode = 200) {
        return html(Illuminate::view(name, data), statusCode);
    }

    static Response notFound() {
        return html("<h1>404 Not Found</h1>", 404);
    }

    static Response noContent() { return Response(204); }

    Response& header(std::string name, std::string value) {
        headers[std::move(name)] = std::move(value);
        return *this;
    }

    std::string serialize() const {
        std::string out = "HTTP/1.1 " + std::to_string(status) + " " + reason(status) + "\r\n";
        for (const auto& entry : headers) out += entry.first + ": " + entry.second + "\r\n";
        if (headers.find("Content-Length") == headers.end())
            out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        out += "\r\n";
        out += body;
        return out;
    }

    static std::string reason(int status) {
        switch (status) {
            case 200: return "OK";
            case 201: return "Created";
            case 204: return "No Content";
            case 301: return "Moved Permanently";
            case 302: return "Found";
            case 304: return "Not Modified";
            case 400: return "Bad Request";
            case 401: return "Unauthorized";
            case 403: return "Forbidden";
            case 404: return "Not Found";
            case 405: return "Method Not Allowed";
            case 419: return "Page Expired";
            case 422: return "Unprocessable Entity";
            case 429: return "Too Many Requests";
            case 500: return "Internal Server Error";
            case 503: return "Service Unavailable";
            default: return "OK";
        }
    }
};

}
