#pragma once
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include "Illuminate/Support/Str.h"
#include "Illuminate/Support/Value.h"
#include "Illuminate/View/Compiler.h"

namespace Illuminate::View {

class Factory {
public:
    explicit Factory(std::string viewsPath) : viewsPath_(std::move(viewsPath)) {}

    std::string render(const std::string& name, const Support::Value& data = Support::Value::object()) {
        return renderInternal(name, data, {});
    }

    void share(const std::string& key, Support::Value value) { shared_[key] = std::move(value); }

    const Support::Value& shared() const { return shared_; }

    std::string makePath(const std::string& name) const {
        std::string relative;
        for (char c : name) relative += c == '.' ? '/' : c;
        return viewsPath_ + "/" + relative + ".html";
    }

private:
    std::string renderInternal(const std::string& name, Support::Value data,
                               std::map<std::string, std::string> sections) {
        const std::string path = makePath(name);
        const std::vector<Node>& nodes = compiled(path);

        Support::Value context = shared_;
        if (data.isObject())
            for (const auto& entry : data.entries()) context[entry.first] = entry.second;

        Renderer renderer([this](const std::string& included, const Support::Value& includedData) {
            return renderInternal(included, includedData, {});
        }, context, sections);

        const std::string output = renderer.render(nodes);
        if (!renderer.extendsName().empty()) {
            std::map<std::string, std::string> parentSections = renderer.sections();
            if (parentSections.find("content") == parentSections.end() && !output.empty())
                parentSections["content"] = output;
            return renderInternal(renderer.extendsName(), context, parentSections);
        }
        return output;
    }

    struct Compiled {
        std::filesystem::file_time_type modified{};
        std::vector<Node> nodes;
    };

    static const std::vector<Node>& compiled(const std::string& path) {
        std::error_code error;
        const auto modified = std::filesystem::last_write_time(path, error);

        auto it = cache_.find(path);
        if (it != cache_.end() && !error && it->second.modified == modified) return it->second.nodes;

        std::ifstream stream(path);
        std::stringstream buffer;
        if (stream) buffer << stream.rdbuf();
        const std::string source = buffer.str();
        BladeParser parser(source);
        Compiled compiledValue;
        compiledValue.modified = error ? std::filesystem::file_time_type{} : modified;
        compiledValue.nodes = parser.parse();
        cache_[path] = std::move(compiledValue);
        return cache_[path].nodes;
    }

    std::string viewsPath_;
    Support::Value shared_ = Support::Value::object();
    static std::map<std::string, Compiled> cache_;
};

inline std::map<std::string, Factory::Compiled> Factory::cache_;

}
