#pragma once
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Illuminate/Config/Repository.h"
#include "Illuminate/Container/Container.h"
#include "Illuminate/Contracts/Http/Kernel.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Routing/Router.h"
#include "Illuminate/Support/ServiceProvider.h"
#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"

namespace Illuminate {

using Http::Request;
using Http::Response;

class Application {
public:
    explicit Application(std::string basePath = "")
        : basePath_(basePath.empty() ? std::filesystem::current_path().string() : std::move(basePath)),
          router_(container_) {}

    static Application* instance_;
    static void setInstance(Application* application) { instance_ = application; }
    static Application& getInstance() { return *instance_; }

    Container& container() { return container_; }
    Config::Repository& config() { return config_; }
    Routing::Router& router() { return router_; }

    std::string basePath(const std::string& path = "") const {
        if (path.empty()) return basePath_;
        return basePath_ + "/" + path;
    }

    void loadEnvironmentFile(const std::string& file) {
        std::ifstream stream(file);
        if (!stream) return;
        std::string line;
        while (std::getline(stream, line)) {
            line = Support::Str::trim(line);
            if (line.empty() || line[0] == '#') continue;
            const auto equals = line.find('=');
            if (equals == std::string::npos) continue;
            std::string key = Support::Str::trim(line.substr(0, equals));
            std::string value = Support::Str::trim(line.substr(equals + 1));
            if (value.size() >= 2 && ((value.front() == '"' && value.back() == '"') ||
                                      (value.front() == '\'' && value.back() == '\'')))
                value = value.substr(1, value.size() - 2);
            if (key.empty()) continue;
            if (env_.count(key)) continue;
            const char* existing = std::getenv(key.c_str());
            env_[key] = existing ? std::string(existing) : value;
        }
    }

    Support::Value env(const std::string& key, const Support::Value& fallback = Support::Value()) const {
        auto it = env_.find(key);
        if (it != env_.end()) return Support::Value(it->second);
        const char* value = std::getenv(key.c_str());
        if (value) return Support::Value(std::string(value));
        return fallback;
    }

    Request* currentRequest() { return currentRequest_; }
    void setCurrentRequest(Request* request) { currentRequest_ = request; }

    void setProviders(std::vector<std::unique_ptr<Support::ServiceProvider>> providers) {
        providers_ = std::move(providers);
    }

    void registerProviders() {
        for (auto& provider : providers_) provider->registerProvider();
    }

    void bootProviders() {
        for (auto& provider : providers_) provider->boot();
    }

    template <class T>
    std::shared_ptr<T> make() { return container_.make<T>(); }

    Response handle(Request& request) {
        setCurrentRequest(&request);
        auto kernel = container_.make<Contracts::Http::Kernel>();
        return kernel->handle(request);
    }

    void terminate(Request& request, Response& response) {
        auto kernel = container_.make<Contracts::Http::Kernel>();
        kernel->terminate(request, response);
    }

private:
    std::string basePath_;
    Container container_;
    Config::Repository config_;
    Routing::Router router_;
    std::map<std::string, std::string> env_;
    std::vector<std::unique_ptr<Support::ServiceProvider>> providers_;
    Request* currentRequest_ = nullptr;
};

inline Application* Application::instance_ = nullptr;

inline Application& app() { return Application::getInstance(); }

}
