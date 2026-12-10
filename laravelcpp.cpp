#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "Illuminate/Foundation/Application.h"
#include "app/Console/Kernel.h"
#include "bootstrap/app.h"
#include "public/http_cli.h"

namespace {

namespace fs = std::filesystem;

const char* Version = "1.0.0";

bool skipPath(const fs::path& relative) {
    if (relative.empty()) return false;
    const std::string text = relative.generic_string();
    static const std::vector<std::string> skipDirectories = {".git", "build", ".kilo", "vendor", "bin", "packages"};
    for (const auto& directory : skipDirectories) {
        if (text == directory || text.rfind(directory + "/", 0) == 0) return true;
    }
    if (text == ".env") return true;
    if (text.rfind("storage/framework/sessions/", 0) == 0 && relative.extension() == ".json") return true;
    if (text.rfind("storage/framework/cache/throttle", 0) == 0) return true;
    if (text == "storage/framework/database.json") return true;
    if (text == "database/database.json") return true;

    const std::string extension = relative.extension().string();
    if (extension == ".exe" || extension == ".obj" || extension == ".o" || extension == ".bin" ||
        extension == ".cmd")
        return true;

    const std::string name = relative.filename().string();
    if (name == "laravelcpp" || name == "laravelcpp.build" || name == "artisan" || name == "mini_laravel")
        return true;
    return false;
}

void copySkeleton(const fs::path& source, const fs::path& target) {
    fs::create_directories(target);

    const fs::path targetAbsolute = fs::absolute(target).lexically_normal();
    auto insideTarget = [&](const fs::path& path) {
        const fs::path absolute = fs::absolute(path).lexically_normal();
        const std::string a = absolute.generic_string() + "/";
        const std::string b = targetAbsolute.generic_string() + "/";
        return a.rfind(b, 0) == 0;
    };

    for (const auto& entry : fs::recursive_directory_iterator(source)) {
        if (insideTarget(entry.path())) continue;
        const fs::path relative = fs::relative(entry.path(), source);
        if (skipPath(relative)) continue;
        const fs::path destination = target / relative;
        if (entry.is_directory()) {
            fs::create_directories(destination);
        } else if (entry.is_regular_file()) {
            if (destination.has_parent_path()) fs::create_directories(destination.parent_path());
            fs::copy_file(entry.path(), destination, fs::copy_options::overwrite_existing);
        }
    }
}

void writeEnvironment(const fs::path& directory, const std::string& name) {
    std::string content =
        "APP_NAME=\"" + name + "\"\n"
        "APP_ENV=local\n"
        "APP_DEBUG=true\n"
        "APP_URL=http://localhost:8000\n"
        "APP_KEY=base64:laravelcpp\n"
        "DB_CONNECTION=json\n"
        "DB_DATABASE=database/database.json\n";
    std::ofstream stream(directory / ".env");
    stream << content;
}

bool isSkeleton(const fs::path& directory) {
    return !directory.empty() && fs::exists(directory / "laravelcpp.json") && fs::exists(directory / "app") &&
           fs::exists(directory / "public");
}

fs::path skeletonDirectory(const fs::path& executable) {
    const fs::path executableDirectory = fs::absolute(executable).parent_path();
    if (isSkeleton(executableDirectory)) return executableDirectory;
    if (isSkeleton(executableDirectory.parent_path())) return executableDirectory.parent_path();

    const fs::path current = fs::current_path();
    if (isSkeleton(current)) return current;

    return fs::path();
}

void printUsage() {
    std::cout << "\n  LaravelCpp v" << Version << "\n\n";
    std::cout << "  Run from the project directory with the bundled runner:\n";
    std::cout << "    laravelcpp artisan serve       (cmd / windows terminal / unix)\n";
    std::cout << "    artisan serve                  (multi-call alias, same binary)\n\n";
    std::cout << "  Usage:\n";
    std::cout << "    laravelcpp new <name>                  Create a new application\n";
    std::cout << "    laravelcpp artisan <command> [options]  Run an Artisan command\n";
    std::cout << "    laravelcpp http <METHOD> <PATH> ...     Run a single HTTP request\n";
    std::cout << "    laravelcpp list                        List all commands\n";
    std::cout << "    laravelcpp --version                   Show the version\n\n";
    std::cout << "  Artisan commands:\n";
    std::cout << "    about, dev, serve, migrate, migrate:fresh, migrate:status,\n";
    std::cout << "    migrate:rollback, db:seed, key:generate, route:list,\n";
    std::cout << "    config:show, make:controller, make:model, make:middleware,\n";
    std::cout << "    vendor:install, vendor:update, vendor:list\n\n";
}

int createApplication(const fs::path& executable, const std::string& name) {
    const fs::path target = fs::current_path() / name;
    if (fs::exists(target)) {
        std::cerr << "\n  ERROR  Directory [" << target.string() << "] already exists.\n\n";
        return 1;
    }

    const fs::path source = skeletonDirectory(executable);
    if (source.empty()) {
        std::cerr << "\n  ERROR  Skeleton not found. Run laravelcpp from the framework directory.\n\n";
        return 1;
    }

    const std::string applicationName = fs::path(name).filename().string();
    std::cout << "\n  Creating LaravelCpp application [" << applicationName << "]...\n";
    try {
        copySkeleton(source, target);
        writeEnvironment(target, applicationName);
    } catch (const std::exception& exception) {
        std::cerr << "\n  ERROR  " << exception.what() << "\n\n";
        return 1;
    }

    std::cout << "\n  LaravelCpp installed successfully.\n\n";
    std::cout << "  Next steps:\n\n";
    std::cout << "    cd " << applicationName << "\n";
    std::cout << "    pwsh tools\\build.ps1\n";
    std::cout << "    artisan serve\n\n";
    std::cout << "  Then open http://localhost:8000 in your browser.\n\n";
    return 0;
}

int runArtisan(const std::vector<std::string>& args, std::size_t start) {
    std::vector<std::string> tokens;
    tokens.push_back("laravelcpp");
    for (std::size_t i = start; i < args.size(); ++i) tokens.push_back(args[i]);
    if (tokens.size() == 1) tokens.push_back("list");

    std::vector<char*> argv;
    argv.reserve(tokens.size());
    for (auto& token : tokens) argv.push_back(token.data());

    Illuminate::Application& app = Bootstrap::bootstrap();
    return app.make<App::Console::Kernel>()->handle(static_cast<int>(argv.size()), argv.data());
}

int runHttp(const std::vector<std::string>& args) {
    std::vector<std::string> tokens;
    tokens.push_back("laravelcpp");
    for (std::size_t i = 2; i < args.size(); ++i) tokens.push_back(args[i]);
    if (tokens.size() == 1) {
        std::cerr << "  Usage: laravelcpp http <METHOD> <PATH> [BODY|-] [HEADER:VALUE ...]\n";
        return 1;
    }
    return runHttpCli(tokens);
}

}

int main(int argc, char** argv) {
    std::vector<std::string> args;
    args.reserve(static_cast<std::size_t>(argc));
    for (int i = 0; i < argc; ++i) args.push_back(argv[i]);

    // The runner lives in the project root: if invoked from another directory,
    // change into the skeleton so basePath (storage/, database/, views) always
    // resolves — `laravelcpp artisan serve` works from anywhere.
    const fs::path skeleton = skeletonDirectory(fs::path(args[0]));
    if (!skeleton.empty() && fs::current_path() != skeleton) fs::current_path(skeleton);

    // Multi-call binary (busybox style): invoked as `artisan` -> the command
    // group IS artisan (`artisan serve` == `laravelcpp artisan serve`; bare
    // `artisan` == artisan list). Anything else keeps normal dispatch.
    const std::string invokedAs = fs::path(args[0]).filename().string();
    std::string invokedLower;
    for (char c : invokedAs) invokedLower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (invokedLower == "artisan" || invokedLower == "artisan.exe") {
        // Multi-call alias supports the meta flags too (artisan --version / -V / --help).
        if (args.size() >= 2) {
            const std::string& first = args[1];
            if (first == "--version" || first == "-V" || first == "version") {
                std::cout << "LaravelCpp " << Version << "\n";
                return 0;
            }
            if (first == "--help" || first == "-h" || first == "help") {
                printUsage();
                return 0;
            }
        }
        return runArtisan(args, 1);
    }

    // Surface engine errors (SQL failures etc.) instead of silently aborting.
    try {
        if (args.size() < 2) {
            printUsage();
            return 0;
        }

        const std::string command = args[1];

        if (command == "list" || command == "help" || command == "--help" || command == "-h") {
            printUsage();
            return 0;
        }
        if (command == "--version" || command == "-V" || command == "version") {
            std::cout << "LaravelCpp " << Version << "\n";
            return 0;
        }
        if (command == "new") {
            if (args.size() < 3) {
                std::cerr << "  Usage: laravelcpp new <name>\n";
                return 1;
            }
            return createApplication(fs::path(args[0]), args[2]);
        }
        if (command == "http") {
            return runHttp(args);
        }
        if (command == "artisan") {
            return runArtisan(args, 2);
        }

        return runArtisan(args, 1);
    } catch (const std::exception& exception) {
        std::cerr << "\n  ERROR  " << exception.what() << "\n\n";
        return 1;
    }
}
