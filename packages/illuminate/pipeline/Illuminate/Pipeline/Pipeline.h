#pragma once
#include <any>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Illuminate/Container/Container.h"
#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Str.h"

namespace Illuminate::Pipeline {
    using Illuminate::Http::Request;
    using Illuminate::Http::Response;

class Pipeline {
public:
    explicit Pipeline(Container& container) : container_(container) {}

    Pipeline& send(Request& request) {
        request_ = &request;
        return *this;
    }

    Pipeline& through(std::vector<std::string> pipes) {
        pipes_ = std::move(pipes);
        return *this;
    }

    Response then(std::function<Response(Request&)> destination) {
        destination_ = std::move(destination);
        if (!request_) return Response();
        return run(0, *request_);
    }

private:
    Response run(std::size_t index, Request& request) {
        if (index >= pipes_.size()) return destination_(request);

        const std::string& pipe = pipes_[index];
        const auto colon = pipe.find(':');
        const std::string name = colon == std::string::npos ? pipe : pipe.substr(0, colon);
        std::vector<std::string> params;
        if (colon != std::string::npos) {
            const std::string raw = pipe.substr(colon + 1);
            std::string part;
            for (char c : raw) {
                if (c == ',') {
                    params.push_back(Support::Str::trim(part));
                    part.clear();
                } else {
                    part += c;
                }
            }
            if (!part.empty()) params.push_back(Support::Str::trim(part));
        }

        std::any object = container_.makeAny(name);
        auto middleware = std::any_cast<std::shared_ptr<Contracts::Http::Middleware>>(object);
        if (!middleware) throw std::runtime_error("Middleware [" + name + "] is invalid.");

        Contracts::Http::Next next = [this, index](Request& current) {
            return run(index + 1, current);
        };
        return middleware->handle(request, next, params);
    }

    Container& container_;
    Request* request_ = nullptr;
    std::vector<std::string> pipes_;
    std::function<Response(Request&)> destination_;
};

}
