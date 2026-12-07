#pragma once
#include <functional>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "Illuminate/Container/Container.h"
#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Exceptions/HttpException.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Pipeline/Pipeline.h"
#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"

namespace Illuminate::Routing {
    using Illuminate::Http::Request;
    using Illuminate::Http::Response;

using Support::Value;

using Handler = std::function<Response(Request&)>;

struct GroupAttributes {
    std::string prefix;
    std::vector<std::string> middlewareNames;
    std::string namePrefix;

    GroupAttributes withPrefix(std::string value) const {
        GroupAttributes copy = *this;
        copy.prefix = std::move(value);
        return copy;
    }
    GroupAttributes withMiddleware(std::vector<std::string> value) const {
        GroupAttributes copy = *this;
        copy.middlewareNames = std::move(value);
        return copy;
    }
    GroupAttributes withNamePrefix(std::string value) const {
        GroupAttributes copy = *this;
        copy.namePrefix = std::move(value);
        return copy;
    }
};

class Route {
public:
    Route(std::string method, std::string uri, Handler handler)
        : method_(std::move(method)), uri_(std::move(uri)), handler_(std::move(handler)) {}

    Route* name(const std::string& value) {
        name_ = namePrefix_ + value;
        if (onName_) onName_(name_, uri_);
        return this;
    }
    Route* middleware(std::vector<std::string> names) {
        middleware_.insert(middleware_.end(), names.begin(), names.end());
        return this;
    }
    Route* where(const std::string& parameter, const std::string& pattern) {
        constraints_[parameter] = pattern;
        return this;
    }

    const std::string& method() const { return method_; }
    const std::string& uri() const { return uri_; }
    const std::string& nameValue() const { return name_; }
    const std::vector<std::string>& middlewareNames() const { return middleware_; }
    const std::map<std::string, std::string>& constraints() const { return constraints_; }
    Handler& handler() { return handler_; }

    void setOnName(std::function<void(const std::string&, const std::string&)> callback) { onName_ = std::move(callback); }
    void setNamePrefix(std::string prefix) { namePrefix_ = std::move(prefix); }
    void setGroupMiddleware(std::vector<std::string> names) { middleware_ = std::move(names); }

private:
    std::string method_;
    std::string uri_;
    Handler handler_;
    std::string name_;
    std::string namePrefix_;
    std::vector<std::string> middleware_;
    std::map<std::string, std::string> constraints_;
    std::function<void(const std::string&, const std::string&)> onName_;
};

class Router {
public:
    explicit Router(Container& container) : container_(container) {}

    Route* get(std::string uri, Handler handler) { return add("GET", std::move(uri), std::move(handler)); }
    Route* post(std::string uri, Handler handler) { return add("POST", std::move(uri), std::move(handler)); }
    Route* put(std::string uri, Handler handler) { return add("PUT", std::move(uri), std::move(handler)); }
    Route* patch(std::string uri, Handler handler) { return add("PATCH", std::move(uri), std::move(handler)); }
    Route* delete_(std::string uri, Handler handler) { return add("DELETE", std::move(uri), std::move(handler)); }
    Route* options(std::string uri, Handler handler) { return add("OPTIONS", std::move(uri), std::move(handler)); }
    Route* any(std::string uri, Handler handler) { return add("ANY", std::move(uri), std::move(handler)); }

    void group(const GroupAttributes& attributes, const std::function<void(Router&)>& callback) {
        groupStack_.push_back(attributes);
        callback(*this);
        groupStack_.pop_back();
    }

    void fallback(Handler handler) { fallback_ = std::move(handler); }

    void aliasMiddleware(const std::map<std::string, std::string>& aliases) { aliases_ = aliases; }
    void middlewareGroups(const std::map<std::string, std::vector<std::string>>& groups) { groups_ = groups; }

    Response dispatch(Request& request) {
        const std::string method = request.method() == "HEAD" ? "GET" : request.method();
        bool pathMatched = false;

        for (const auto& route : routes_) {
            Value params = Value::object();
            if (!matches(*route, request.path(), params)) continue;
            pathMatched = true;
            if (route->method() != method && route->method() != "ANY") continue;

            request.setRouteParams(std::move(params));
            return runRouteWithinStack(*route, request);
        }

        if (fallback_) return fallback_(request);
        if (pathMatched) throw Http::Exceptions::MethodNotAllowedHttpException();
        throw Http::Exceptions::NotFoundHttpException("The requested route [" + request.path() + "] was not found.");
    }

    std::vector<Route*> routes() const {
        std::vector<Route*> result;
        for (const auto& route : routes_) result.push_back(route.get());
        return result;
    }

    std::string route(const std::string& name, const Value& params = Value::object()) const {
        auto it = named_.find(name);
        if (it == named_.end()) return "/";
        std::string uri = it->second;
        for (const auto& entry : params.entries()) {
            const std::string value = entry.second.toString();
            uri = Support::Str::replaceAll(uri, "{" + entry.first + "?}", value);
            uri = Support::Str::replaceAll(uri, "{" + entry.first + "}", value);
        }
        return uri;
    }

    bool hasRoute(const std::string& name) const { return named_.count(name) > 0; }

private:
    Route* add(const std::string& method, std::string uri, Handler handler) {
        GroupAttributes merged;
        for (const auto& group : groupStack_) {
            merged.prefix = join(merged.prefix, group.prefix);
            merged.middlewareNames.insert(merged.middlewareNames.end(),
                                          group.middlewareNames.begin(), group.middlewareNames.end());
            merged.namePrefix += group.namePrefix;
        }

        std::string fullUri = join(merged.prefix, uri);
        if (fullUri.empty()) fullUri = "/";

        auto route = std::make_unique<Route>(method, fullUri, std::move(handler));
        route->setGroupMiddleware(merged.middlewareNames);
        route->setNamePrefix(merged.namePrefix);
        route->setOnName([this](const std::string& name, const std::string& registeredUri) {
            named_[name] = registeredUri;
        });
        routes_.push_back(std::move(route));
        return routes_.back().get();
    }

    static std::string join(const std::string& left, const std::string& right) {
        std::string prefix = left;
        std::string suffix = right;
        if (!prefix.empty() && prefix.back() == '/') prefix.pop_back();
        if (!prefix.empty() && prefix.front() != '/') prefix = "/" + prefix;
        if (!suffix.empty() && suffix.front() == '/') suffix.erase(suffix.begin());
        if (prefix.empty()) prefix = "/";
        std::string joined;
        if (suffix.empty()) joined = prefix;
        else if (prefix == "/") joined = "/" + suffix;
        else joined = prefix + "/" + suffix;
        if (joined.size() > 1 && joined.back() == '/') joined.pop_back();
        return joined;
    }

    static std::vector<std::string> segments(const std::string& path) {
        std::vector<std::string> parts;
        std::string part;
        for (char c : path) {
            if (c == '/') {
                if (!part.empty()) parts.push_back(part);
                part.clear();
            } else {
                part += c;
            }
        }
        if (!part.empty()) parts.push_back(part);
        return parts;
    }

    static bool matches(const Route& route, const std::string& path, Value& params) {
        const auto pattern = segments(route.uri());
        const auto actual = segments(path);
        std::size_t pathIndex = 0;

        for (std::size_t i = 0; i < pattern.size(); ++i) {
            const std::string& segment = pattern[i];
            if (segment.size() > 2 && segment.front() == '{' && segment.back() == '}') {
                std::string inner = segment.substr(1, segment.size() - 2);
                bool optional = false;
                if (!inner.empty() && inner.back() == '?') {
                    optional = true;
                    inner.pop_back();
                }
                std::string name = inner;
                std::string constraint;
                const auto colon = inner.find(':');
                if (colon != std::string::npos) {
                    name = inner.substr(0, colon);
                    constraint = inner.substr(colon + 1);
                }

                if (pathIndex >= actual.size()) {
                    if (optional) continue;
                    return false;
                }
                if (!constraint.empty()) {
                    try {
                        if (!std::regex_match(actual[pathIndex], std::regex(constraint))) return false;
                    } catch (...) {
                        return false;
                    }
                }
                params[name] = actual[pathIndex++];
            } else {
                if (pathIndex >= actual.size() || segment != actual[pathIndex]) return false;
                ++pathIndex;
            }
        }
        return pathIndex == actual.size();
    }

    std::vector<std::string> expandMiddleware(const std::vector<std::string>& names) const {
        std::vector<std::string> resolved;
        for (const auto& name : names) {
            const auto colon = name.find(':');
            const std::string base = colon == std::string::npos ? name : name.substr(0, colon);
            const std::string parameters = colon == std::string::npos ? "" : name.substr(colon);

            auto group = groups_.find(base);
            if (group != groups_.end()) {
                const auto nested = expandMiddleware(group->second);
                resolved.insert(resolved.end(), nested.begin(), nested.end());
                continue;
            }
            auto alias = aliases_.find(base);
            if (alias != aliases_.end()) {
                resolved.push_back(alias->second + parameters);
            } else {
                resolved.push_back(name);
            }
        }
        return resolved;
    }

    Response runRouteWithinStack(Route& route, Request& request) {
        const auto stack = expandMiddleware(route.middlewareNames());
        Pipeline::Pipeline pipeline(container_);
        pipeline.send(request);
        pipeline.through(stack);
        return pipeline.then([&route](Request& current) -> Response {
            return route.handler()(current);
        });
    }

    Container& container_;
    std::vector<std::unique_ptr<Route>> routes_;
    std::vector<GroupAttributes> groupStack_;
    std::map<std::string, std::string> aliases_;
    std::map<std::string, std::vector<std::string>> groups_;
    std::map<std::string, std::string> named_;
    Handler fallback_;
};

}
