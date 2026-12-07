#pragma once
#include <string>

#include "Illuminate/Support/Value.h"

namespace Illuminate {

class Application;

namespace Database {
class Manager;
}

Support::Value env(const std::string& key, const Support::Value& fallback = Support::Value());
Support::Value config(const std::string& key, const Support::Value& fallback = Support::Value());
std::string view(const std::string& name, const Support::Value& data = Support::Value::object());
std::string route(const std::string& name, const Support::Value& params = Support::Value::object());
std::string csrf_token();
Support::Value old(const std::string& key, const Support::Value& fallback = Support::Value());
std::string url(const std::string& path = "");
std::string base_path(const std::string& path = "");
bool request_path(const std::string& path);
bool auth_check();
Database::Manager& db();
Application& app();

}
