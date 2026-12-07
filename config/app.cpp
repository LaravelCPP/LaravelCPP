#include "config/config.h"

#include "Illuminate/Support/Value.h"
#include "Illuminate/Support/helpers.h"

namespace Config {

Illuminate::Support::Value loadAppConfig() {
    using Illuminate::Support::Value;
    Value config = Value::object();
    config["name"] = Illuminate::env("APP_NAME", "LaravelCpp");
    config["version"] = "1.0.0";
    config["env"] = Illuminate::env("APP_ENV", "local");
    config["debug"] = Illuminate::env("APP_DEBUG", "true") == "true";
    config["url"] = Illuminate::env("APP_URL", "http://localhost:8000");
    config["key"] = Illuminate::env("APP_KEY", "base64:laravelcpp");
    config["timezone"] = "UTC";
    config["locale"] = "en";
    config["cxx"] = "C++17";
    return config;
}

Illuminate::Support::Value loadDatabaseConfig() {
    using Illuminate::Support::Value;
    Value connection = Value::object();
    connection["driver"] = Illuminate::env("DB_CONNECTION", "json");
    connection["path"] = Illuminate::env("DB_DATABASE", "database/database.json");

    Value database = Value::object();
    database["default"] = connection["driver"];
    database["connections"] = Value::object();
    database["connections"]["json"] = connection;
    return database;
}

}
