#pragma once
#include <cctype>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace Illuminate::Support {

class Str {
public:
    static std::string trim(const std::string& value) {
        std::size_t start = 0;
        std::size_t end = value.size();
        while (start < end && std::isspace(static_cast<unsigned char>(value[start]))) ++start;
        while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
        return value.substr(start, end - start);
    }
    static std::string lower(const std::string& value) {
        std::string out = value;
        for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    }
    static std::string upper(const std::string& value) {
        std::string out = value;
        for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return out;
    }
    static bool startsWith(const std::string& value, const std::string& prefix) {
        return value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0;
    }
    static bool endsWith(const std::string& value, const std::string& suffix) {
        return value.size() >= suffix.size() && value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
    }
    static bool contains(const std::string& value, const std::string& needle) {
        return value.find(needle) != std::string::npos;
    }
    static std::vector<std::string> split(const std::string& value, char delimiter) {
        std::vector<std::string> parts;
        std::string part;
        std::istringstream stream(value);
        while (std::getline(stream, part, delimiter)) parts.push_back(part);
        return parts;
    }
    static std::string replaceAll(std::string value, const std::string& search, const std::string& replacement) {
        if (search.empty()) return value;
        std::size_t position = 0;
        while ((position = value.find(search, position)) != std::string::npos) {
            value.replace(position, search.size(), replacement);
            position += replacement.size();
        }
        return value;
    }
    static std::string random(std::size_t length) {
        static const char* alphabet = "0123456789abcdef";
        std::random_device device;
        std::mt19937 engine(device());
        std::uniform_int_distribution<int> distribution(0, 15);
        std::string out;
        out.reserve(length);
        for (std::size_t i = 0; i < length; ++i) out += alphabet[distribution(engine)];
        return out;
    }
};

}
