#pragma once
#include <string>
#include <vector>

#include "Illuminate/Database/Eloquent/Model.h"
#include "Illuminate/Support/Value.h"

namespace App::Models {

class User : public Illuminate::Database::Eloquent::Model<User> {
public:
    static std::string tableName() { return "users"; }

    static std::vector<std::string> hidden() { return {"password", "api_token"}; }

    static Illuminate::Support::Value present(const Illuminate::Support::Value& row) {
        Illuminate::Support::Value out = row;
        for (const auto& key : hidden()) out.remove(key);
        return out;
    }
};

}
