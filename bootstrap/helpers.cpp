#include "Illuminate/Auth/AuthManager.h"
#include "Illuminate/Database/Connection.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Session/Store.h"
#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/View/Factory.h"

namespace Illuminate {

// Sanctioned helper layer (Laravel-style free helpers: app(), env(), config(),
// view(), route(), url(), db(), ...). These read the composition-root instance
// (set once in bootstrap/app.cpp) — the same pattern as Laravel's own
// Container::getInstance() + helpers.php. Application code should prefer
// constructor injection; these helpers exist for templates, the view engine
// and thin call sites that cannot carry an Application&.
Support::Value env(const std::string& key, const Support::Value& fallback) {
    return Application::getInstance().env(key, fallback);
}

Support::Value config(const std::string& key, const Support::Value& fallback) {
    return Application::getInstance().config().get(key, fallback);
}

std::string base_path(const std::string& path) {
    return Application::getInstance().basePath(path);
}

std::string view(const std::string& name, const Support::Value& data) {
    return Application::getInstance().make<View::Factory>()->render(name, data);
}

std::string route(const std::string& name, const Support::Value& params) {
    return Application::getInstance().router().route(name, params);
}

std::string url(const std::string& path) {
    std::string root = Application::getInstance().config().get("app.url", "http://localhost:8000").toString();
    if (path.empty()) return root;
    if (!path.empty() && path.front() == '/') return root + path;
    return root + "/" + path;
}

Support::Value old(const std::string& key, const Support::Value& fallback) {
    Http::Request* request = Application::getInstance().currentRequest();
    if (!request || !request->session()) return fallback;
    Support::Value oldInput = request->session()->get("_old_input", Support::Value::object());
    return oldInput.has(key) ? oldInput[key] : fallback;
}

std::string csrf_token() {
    Http::Request* request = Application::getInstance().currentRequest();
    if (!request || !request->session()) return "";
    return request->session()->token();
}

bool request_path(const std::string& path) {
    Http::Request* request = Application::getInstance().currentRequest();
    return request && request->path() == path;
}

bool auth_check() {
    Http::Request* request = Application::getInstance().currentRequest();
    if (!request) return false;
    return Application::getInstance().make<Auth::AuthManager>()->check(*request);
}

Database::Manager& db() {
    return *Application::getInstance().make<Database::Manager>();
}

}
