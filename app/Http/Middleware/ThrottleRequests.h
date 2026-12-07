#pragma once
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/Support/helpers.h"

namespace App::Http::Middleware {

class ThrottleRequests : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        long long maxAttempts = params.size() > 0 ? std::atoll(params[0].c_str()) : 60;
        if (maxAttempts <= 0) maxAttempts = 60;
        const long long decayMinutes = params.size() > 1 ? std::atoll(params[1].c_str()) : 1;

        const auto now = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        const long long window = now / (decayMinutes * 60);

        const std::string key = request.ip() + "|" + request.path();
        const std::string directory = Illuminate::base_path("storage/framework/cache/throttle");
        std::filesystem::create_directories(directory);
        const std::string file = directory + "/" + std::to_string(std::hash<std::string>{}(key)) + ".json";

        Illuminate::Support::Value state = Illuminate::Support::Value::object();
        {
            std::ifstream stream(file);
            if (stream) {
                std::stringstream buffer;
                buffer << stream.rdbuf();
                if (!buffer.str().empty()) {
                    try { state = Illuminate::Support::Value::parse(buffer.str()); } catch (...) {}
                }
            }
        }

        long long attempts = state["window"].asInt() == window ? state["attempts"].asInt() : 0;
        ++attempts;
        state["window"] = window;
        state["attempts"] = attempts;
        {
            std::ofstream stream(file);
            if (stream) stream << state.dump();
        }

        if (attempts > maxAttempts) {
            Illuminate::Http::Response response("Too Many Requests", 429);
            response.headers["Retry-After"] = std::to_string(decayMinutes * 60);
            response.headers["X-RateLimit-Limit"] = std::to_string(maxAttempts);
            response.headers["X-RateLimit-Remaining"] = "0";
            return response;
        }

        Illuminate::Http::Response response = next(request);
        response.headers["X-RateLimit-Limit"] = std::to_string(maxAttempts);
        response.headers["X-RateLimit-Remaining"] = std::to_string(maxAttempts - attempts);
        return response;
    }
};

}
