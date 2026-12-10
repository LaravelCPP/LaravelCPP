#include <iostream>
#include <filesystem>
#include "Illuminate/Database/Connection.h"
using namespace Illuminate::Database;
int main(){
    const std::string path = (std::filesystem::temp_directory_path() / "lc_dbg.json").string();
    std::filesystem::remove(path);
    Manager db(path);
    Value a = Value::object(); a["user_id"]=1; a["score"]=5.0;
    Value b = Value::object(); b["user_id"]=1; b["score"]=7.0;
    Value c = Value::object(); c["user_id"]=2; c["score"]=3.0;
    db.query("posts").create(a); db.query("posts").create(b); db.query("posts").create(c);
    std::cout << "rows=" << db.query("posts").count() << "\n";
    Value s = db.query("posts").sum("score");
    std::cout << "sum type=" << (int)s.type() << " toString=" << s.toString() << " asInt=" << s.asInt() << " asDouble=" << s.asDouble() << "\n";
    return 0;
}
