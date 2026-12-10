#pragma once
#include <string>

#include "app/Models/User.h"
#include "Illuminate/Hashing/Hash.h"
#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"

namespace App::Database::Seeders {

class DatabaseSeeder {
public:
    static void run() {
        seed(makeUser("Budi Santoso", "budi@example.com", "secret123", "token-budi"));
        seed(makeUser("Siti Aminah", "siti@example.com", "secret456", "token-siti"));
        seedPosts();
    }

private:
    static void seed(const Illuminate::Support::Value& user) {
        if (App::Models::User::firstWhere("email", user["email"]).isNull()) App::Models::User::create(user);
    }

    static void seedPosts() {
        Illuminate::Support::Value budi = App::Models::User::firstWhere("email", "budi@example.com");
        if (budi.isNull()) return;
        Illuminate::Database::Manager& db = Illuminate::db();
        if (db.query("posts").count() > 0) return;
        for (const auto& [title, body] : std::vector<std::pair<std::string, std::string>>{
                 {"Hello from LaravelCpp", "First seeded post."},
                 {"ORM relations", "Eager-loaded hasMany via User::relations()."}}) {
            Illuminate::Support::Value post = Illuminate::Support::Value::object();
            post["user_id"] = budi["id"];
            post["title"] = title;
            post["body"] = body;
            db.query("posts").create(post);
        }
    }

    static Illuminate::Support::Value makeUser(const std::string& name, const std::string& email,
                                               const std::string& password, const std::string& token) {
        Illuminate::Support::Value user = Illuminate::Support::Value::object();
        user["name"] = name;
        user["email"] = email;
        // OWASP: store hashed password, never plaintext.
        user["password"] = Illuminate::Hashing::make(password);
        user["api_token"] = token;
        user["created_at"] = Illuminate::Support::Str::random(8);
        return user;
    }
};

}
