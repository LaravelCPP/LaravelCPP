#include "public/http_cli.h"

#include <iostream>
#include <string>
#include <vector>

#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "bootstrap/app.h"

int runHttpCli(const std::vector<std::string>& args) {
    std::vector<std::string> tokens = args;
    if (tokens.empty() || tokens[0].empty()) tokens.insert(tokens.begin(), "laravelcpp");

    std::vector<char*> argv;
    argv.reserve(tokens.size());
    for (auto& token : tokens) argv.push_back(token.data());

    Illuminate::Application& app = Bootstrap::bootstrap();
    Illuminate::Http::Request request =
        Illuminate::Http::Request::capture(static_cast<int>(argv.size()), argv.data());
    Illuminate::Http::Response response = app.handle(request);
    std::cout << response.serialize();
    app.terminate(request, response);
    return response.status >= 400 ? 1 : 0;
}
