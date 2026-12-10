#pragma once
#include <map>
#include <string>
#include <vector>

#include "Illuminate/Database/Eloquent/Model.h"
#include "Illuminate/Database/Eloquent/Relations.h"
#include "Illuminate/Support/Value.h"

namespace App::Models {

class User : public Illuminate::Database::Eloquent::Model<User> {
public:
    static std::string tableName() { return "users"; }

    static std::vector<std::string> hidden() { return {"password", "api_token"}; }

    // Relations (eager-loadable via User::with(rows, {"posts"})).
    static std::map<std::string, Illuminate::Database::Eloquent::Relation> relations() {
        using Illuminate::Database::Eloquent::Relation;
        return {{"posts", Relation::hasMany("posts", "user_id", "id")}};
    }

    static Illuminate::Support::Value present(const Illuminate::Support::Value& row) {
        Illuminate::Support::Value out = row;
        for (const auto& key : hidden()) out.remove(key);
        return out;
    }
};

}
