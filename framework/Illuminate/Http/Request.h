#pragma once
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <string>

#include "Illuminate/Http/Session/Store.h"
#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"

namespace Illuminate::Http {

using Support::Value;

class Request {
public:
    Request() = default;

    static Request fromHttp(const std::string& method, const std::string& target,
                            const std::map<std::string, std::string>& headers,
                            const std::string& body, const std::string& remoteIp = "127.0.0.1") {
        Request request;
        request.rawMethod_ = Support::Str::upper(Support::Str::trim(method));
        std::string uri = target;
        std::string queryString;
        const auto mark = uri.find('?');
        if (mark != std::string::npos) {
            queryString = uri.substr(mark + 1);
            uri = uri.substr(0, mark);
        }
        request.parseQueryString(queryString);
        request.path_ = normalizePath(urlDecode(uri));
        for (const auto& entry : headers)
            request.headers_[Support::Str::lower(entry.first)] = entry.second;
        request.body_ = body;
        request.ip_ = remoteIp.empty() ? "127.0.0.1" : remoteIp;
        request.parseBody();
        return request;
    }

    static Request capture(int argc, char** argv) {
        Request request;
        const char* gateway = std::getenv("GATEWAY_INTERFACE");
        const char* requestMethod = std::getenv("REQUEST_METHOD");
        if ((gateway && *gateway) || (requestMethod && *requestMethod)) {
            request.captureCgi();
        } else {
            request.captureCli(argc, argv);
        }
        request.parseBody();
        return request;
    }

    std::string method() const {
        if (rawMethod_ == "POST") {
            Value override = input("_method");
            if (override.isString() && !override.asString().empty())
                return Support::Str::upper(override.asString());
        }
        return rawMethod_;
    }
    const std::string& rawMethod() const { return rawMethod_; }
    const std::string& path() const { return path_; }
    const std::string& protocol() const { return protocol_; }
    const std::string& body() const { return body_; }

    std::string fullUrl() const {
        std::string url = path_;
        return url;
    }

    Value input(const std::string& key, const Value& fallback = Value()) const {
        Value found;
        if (dotGet(input_, key, found)) return found;
        if (dotGet(query_, key, found)) return found;
        return fallback;
    }
    Value query(const std::string& key, const Value& fallback = Value()) const {
        Value found;
        return dotGet(query_, key, found) ? found : fallback;
    }
    Value post(const std::string& key, const Value& fallback = Value()) const {
        Value found;
        return dotGet(input_, key, found) ? found : fallback;
    }
    bool has(const std::string& key) const { Value found; return dotGet(input_, key, found) || dotGet(query_, key, found); }
    bool filled(const std::string& key) const { Value value = input(key); return !value.isNull() && value.truthy(); }

    Value all() const {
        Value merged = query_.isObject() ? query_ : Value::object();
        for (const auto& entry : input_.entries()) merged[entry.first] = entry.second;
        return merged;
    }

    Value route(const std::string& key, const Value& fallback = Value()) const {
        if (routeParams_.has(key)) return routeParams_[key];
        return fallback;
    }
    const Value& routeParams() const { return routeParams_; }
    void setRouteParams(Value params) { routeParams_ = std::move(params); }

    const Value& attributes() const { return attributes_; }
    Value& attributes() { return attributes_; }

    std::string header(const std::string& name, const std::string& fallback = "") const {
        auto it = headers_.find(Support::Str::lower(name));
        return it == headers_.end() ? fallback : it->second;
    }
    const std::map<std::string, std::string>& headers() const { return headers_; }
    void setHeaders(std::map<std::string, std::string> headers) { headers_ = std::move(headers); }

    std::string bearerToken() const {
        const std::string authorization = header("authorization");
        const std::string lower = Support::Str::lower(authorization);
        if (lower.rfind("bearer ", 0) == 0) return Support::Str::trim(authorization.substr(7));
        return "";
    }

    std::string cookie(const std::string& name, const std::string& fallback = "") const {
        const std::string header = this->header("cookie");
        std::size_t start = 0;
        while (start < header.size()) {
            const auto semicolon = header.find(';', start);
            const std::string pair = header.substr(start, semicolon == std::string::npos ? std::string::npos : semicolon - start);
            const auto equals = pair.find('=');
            if (equals != std::string::npos && Support::Str::trim(pair.substr(0, equals)) == name)
                return Support::Str::trim(pair.substr(equals + 1));
            if (semicolon == std::string::npos) break;
            start = semicolon + 1;
        }
        return fallback;
    }

    std::string ip() const { return ip_; }
    bool ajax() const { return Support::Str::lower(header("x-requested-with")) == "xmlhttprequest"; }
    bool isJson() const { return Support::Str::contains(Support::Str::lower(header("content-type")), "json"); }
    bool expectsJson() const {
        const std::string accept = Support::Str::lower(header("accept"));
        return Support::Str::contains(accept, "json") || Support::Str::startsWith(path_, "/api") ||
               Support::Str::startsWith(path_, "api") || ajax();
    }
    bool isMethod(const std::string& name) const { return method() == Support::Str::upper(name); }

    std::shared_ptr<Session::Store> session() const { return session_; }
    void setSession(std::shared_ptr<Session::Store> session) { session_ = std::move(session); }

    Value& inputData() { return input_; }
    Value& queryData() { return query_; }
    void setInput(Value value) { input_ = std::move(value); }

private:
    static bool dotGet(const Value& source, const std::string& key, Value& out) {
        const Value* cursor = &source;
        std::string part;
        auto consume = [&]() {
            if (!cursor->isObject() || !cursor->has(part)) return false;
            cursor = &(*cursor)[part];
            part.clear();
            return true;
        };
        for (char c : key) {
            if (c == '.') {
                if (!consume()) return false;
            } else {
                part += c;
            }
        }
        if (!consume()) return false;
        out = *cursor;
        return true;
    }

    void captureCgi() {
        const char* method = std::getenv("REQUEST_METHOD");
        rawMethod_ = method ? method : "GET";
        std::string uri = std::getenv("REQUEST_URI") ? std::getenv("REQUEST_URI") : "/";
        std::string queryString = std::getenv("QUERY_STRING") ? std::getenv("QUERY_STRING") : "";
        const auto mark = uri.find('?');
        if (mark != std::string::npos) {
            if (queryString.empty()) queryString = uri.substr(mark + 1);
            uri = uri.substr(0, mark);
        }
        path_ = normalizePath(urlDecode(uri));
        parseQueryString(queryString);

        if (const char* protocol = std::getenv("SERVER_PROTOCOL")) protocol_ = protocol;
        if (const char* remote = std::getenv("REMOTE_ADDR")) ip_ = remote;
        if (const char* value = std::getenv("CONTENT_TYPE")) headers_["content-type"] = value;
        if (const char* value = std::getenv("CONTENT_LENGTH")) headers_["content-length"] = value;
        if (const char* value = std::getenv("HTTP_ACCEPT")) headers_["accept"] = value;
        if (const char* value = std::getenv("HTTP_AUTHORIZATION")) headers_["authorization"] = value;
        if (const char* value = std::getenv("HTTP_COOKIE")) headers_["cookie"] = value;
        if (const char* value = std::getenv("HTTP_X_CSRF_TOKEN")) headers_["x-csrf-token"] = value;
        if (const char* value = std::getenv("HTTP_X_XSRF_TOKEN")) headers_["x-xsrf-token"] = value;
        if (const char* value = std::getenv("HTTP_X_REQUESTED_WITH")) headers_["x-requested-with"] = value;

        const std::string lengthHeader = header("content-length");
        if (!lengthHeader.empty()) {
            const long long length = std::atoll(lengthHeader.c_str());
            if (length > 0) {
                std::string data(static_cast<std::size_t>(length), '\0');
                std::cin.read(&data[0], length);
                body_ = data;
            }
        }
    }

    void captureCli(int argc, char** argv) {
        if (argc > 1) rawMethod_ = Support::Str::upper(Support::Str::trim(argv[1]));
        std::string uri = argc > 2 ? argv[2] : "/";
        std::string queryString;
        const auto mark = uri.find('?');
        if (mark != std::string::npos) {
            queryString = uri.substr(mark + 1);
            uri = uri.substr(0, mark);
        }
        parseQueryString(queryString);
        path_ = normalizePath(uri);
        if (argc > 3 && std::string(argv[3]) != "-") body_ = argv[3];
        for (int i = 4; i < argc; ++i) {
            const std::string raw = argv[i];
            const auto colon = raw.find(':');
            if (colon == std::string::npos) continue;
            headers_[Support::Str::lower(Support::Str::trim(raw.substr(0, colon)))] =
                Support::Str::trim(raw.substr(colon + 1));
        }
    }

    void parseBody() {
        const std::string contentType = Support::Str::lower(header("content-type"));
        if (body_.empty()) return;
        const bool looksLikeJson = !body_.empty() && (body_.front() == '{' || body_.front() == '[');
        if (Support::Str::contains(contentType, "json") || looksLikeJson) {
            try {
                input_ = Value::parse(body_);
                if (!input_.isObject()) input_ = Value::object();
            } catch (...) {
                input_ = Value::object();
            }
            return;
        }
        parseQueryString(body_, input_);
    }

    static std::string urlDecode(const std::string& value) {
        std::string out;
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (value[i] == '%' && i + 2 < value.size()) {
                auto hex = [](char c) -> int {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                    return -1;
                };
                const int high = hex(value[i + 1]);
                const int low = hex(value[i + 2]);
                if (high >= 0 && low >= 0) {
                    out += static_cast<char>(high * 16 + low);
                    i += 2;
                    continue;
                }
            }
            out += value[i] == '+' ? ' ' : value[i];
        }
        return out;
    }

    static std::string normalizePath(const std::string& value) {
        std::string path = value.empty() ? "/" : value;
        if (path.front() != '/') path = "/" + path;
        if (path.size() > 1 && path.back() == '/') path.pop_back();
        return path;
    }

    void parseQueryString(const std::string& raw, Value& target) {
        if (!target.isObject()) target = Value::object();
        std::size_t start = 0;
        while (start < raw.size()) {
            const auto ampersand = raw.find('&', start);
            const std::string pair = raw.substr(start, ampersand == std::string::npos ? std::string::npos : ampersand - start);
            const auto equals = pair.find('=');
            if (equals == std::string::npos) {
                target[urlDecode(pair)] = "";
            } else {
                target[urlDecode(pair.substr(0, equals))] = urlDecode(pair.substr(equals + 1));
            }
            if (ampersand == std::string::npos) break;
            start = ampersand + 1;
        }
    }
    void parseQueryString(const std::string& raw) { parseQueryString(raw, query_); }

    std::string rawMethod_ = "GET";
    std::string path_ = "/";
    std::string body_;
    std::string protocol_ = "HTTP/1.1";
    std::string ip_ = "127.0.0.1";
    Value query_ = Value::object();
    Value input_ = Value::object();
    Value attributes_ = Value::object();
    Value routeParams_ = Value::object();
    std::map<std::string, std::string> headers_;
    std::shared_ptr<Session::Store> session_;
};

}
