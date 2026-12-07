#pragma once
#include <string>

namespace App::Services {

class GreetingService {
public:
    std::string greet(const std::string& name) const { return "Hello, " + name + "!"; }
};

}
