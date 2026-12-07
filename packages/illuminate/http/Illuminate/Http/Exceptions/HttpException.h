#pragma once
#include <stdexcept>
#include <string>

#include "Illuminate/Support/Value.h"

namespace Illuminate::Http::Exceptions {

class HttpException : public std::runtime_error {
public:
    HttpException(int statusCode, std::string message)
        : std::runtime_error(std::move(message)), statusCode_(statusCode) {}
    int statusCode() const { return statusCode_; }

private:
    int statusCode_;
};

class NotFoundHttpException : public HttpException {
public:
    explicit NotFoundHttpException(std::string message = "Not Found") : HttpException(404, std::move(message)) {}
};

class MethodNotAllowedHttpException : public HttpException {
public:
    explicit MethodNotAllowedHttpException(std::string message = "Method Not Allowed")
        : HttpException(405, std::move(message)) {}
};

}
