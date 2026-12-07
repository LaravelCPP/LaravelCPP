#pragma once
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "Illuminate/Support/Value.h"
#include "Illuminate/Support/helpers.h"
#include "Illuminate/View/Expression.h"

namespace Illuminate::View {

struct Node {
    enum class Type { Text, Echo, Raw, If, Foreach, Forelse, Include, Section, Yield, Extends, Csrf, Method, Json };
    Type type = Type::Text;
    std::string value;
    std::string variable;
    std::string keyVariable;
    std::vector<std::string> conditions;
    std::vector<std::vector<Node>> branches;
    std::vector<Node> children;
    std::vector<Node> emptyChildren;
};

inline std::string escapeHtml(const std::string& value) {
    std::string out;
    for (char c : value) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#039;"; break;
            default: out += c;
        }
    }
    return out;
}

inline std::vector<std::string> splitTopLevel(const std::string& source, char delimiter) {
    std::vector<std::string> parts;
    std::string current;
    int depth = 0;
    char quote = 0;
    for (std::size_t i = 0; i < source.size(); ++i) {
        const char c = source[i];
        if (quote) {
            current += c;
            if (c == quote && (i == 0 || source[i - 1] != '\\')) quote = 0;
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            current += c;
            continue;
        }
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        if (c == delimiter && depth == 0) {
            parts.push_back(current);
            current.clear();
            continue;
        }
        current += c;
    }
    if (!current.empty() || !parts.empty()) parts.push_back(current);
    return parts;
}

class BladeParser {
public:
    explicit BladeParser(const std::string& source) : source_(source) {}
    std::vector<Node> parse() {
        std::string stop;
        std::string args;
        return parseUntil({}, stop, args);
    }

private:
    static bool isNameChar(char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    }

    std::string readBalanced() {
        std::string out;
        int depth = 1;
        char quote = 0;
        while (index_ < source_.size()) {
            const char c = source_[index_];
            if (quote) {
                if (c == '\\' && index_ + 1 < source_.size()) {
                    out += c;
                    out += source_[index_ + 1];
                    index_ += 2;
                    continue;
                }
                out += c;
                if (c == quote) quote = 0;
                ++index_;
                continue;
            }
            if (c == '\'' || c == '"') {
                quote = c;
                out += c;
                ++index_;
                continue;
            }
            if (c == '(') {
                ++depth;
                if (depth > 1) out += c;
            } else if (c == ')') {
                --depth;
                if (depth == 0) {
                    ++index_;
                    return out;
                }
                out += c;
            } else {
                out += c;
            }
            ++index_;
        }
        return out;
    }

    std::vector<Node> parseUntil(const std::set<std::string>& stops, std::string& stopName, std::string& stopArgs) {
        std::vector<Node> nodes;
        stopName.clear();
        stopArgs.clear();

        while (index_ < source_.size()) {
            std::size_t next = std::string::npos;
            for (const std::string& marker : {"{{", "{!!", "@"}) {
                const auto position = source_.find(marker, index_);
                if (position != std::string::npos && (next == std::string::npos || position < next)) next = position;
            }
            if (next == std::string::npos) {
                nodes.push_back(textNode(source_.substr(index_)));
                index_ = source_.size();
                break;
            }
            if (next > index_) {
                nodes.push_back(textNode(source_.substr(index_, next - index_)));
                index_ = next;
            }

            if (source_.compare(index_, 4, "{{--") == 0) {
                const auto end = source_.find("--}}", index_ + 4);
                index_ = end == std::string::npos ? source_.size() : end + 4;
                continue;
            }
            if (source_.compare(index_, 3, "{!!") == 0) {
                const auto end = source_.find("!!}", index_ + 3);
                if (end == std::string::npos) break;
                Node node;
                node.type = Node::Type::Raw;
                node.value = trimCopy(source_.substr(index_ + 3, end - index_ - 3));
                nodes.push_back(node);
                index_ = end + 3;
                continue;
            }
            if (source_.compare(index_, 2, "{{") == 0) {
                const auto end = source_.find("}}", index_ + 2);
                if (end == std::string::npos) break;
                Node node;
                node.type = Node::Type::Echo;
                node.value = trimCopy(source_.substr(index_ + 2, end - index_ - 2));
                nodes.push_back(node);
                index_ = end + 2;
                continue;
            }

            if (source_[index_] == '@') {
                if (index_ + 1 < source_.size() && source_[index_ + 1] == '@') {
                    nodes.push_back(textNode("@"));
                    index_ += 2;
                    continue;
                }
                std::size_t cursor = index_ + 1;
                while (cursor < source_.size() && isNameChar(source_[cursor])) ++cursor;
                const std::string name = source_.substr(index_ + 1, cursor - index_ - 1);
                index_ = cursor;
                std::string args;
                const std::size_t beforeSpace = index_;
                while (index_ < source_.size() && std::isspace(static_cast<unsigned char>(source_[index_]))) ++index_;
                if (index_ < source_.size() && source_[index_] == '(') {
                    ++index_;
                    args = readBalanced();
                } else {
                    index_ = beforeSpace;
                }
                if (name.empty()) {
                    nodes.push_back(textNode("@"));
                    continue;
                }
                if (stops.count(name)) {
                    stopName = name;
                    stopArgs = args;
                    return nodes;
                }
                handleDirective(nodes, name, args);
                continue;
            }
        }
        return nodes;
    }

    static std::string trimCopy(const std::string& value) {
        std::size_t start = 0;
        std::size_t end = value.size();
        while (start < end && std::isspace(static_cast<unsigned char>(value[start]))) ++start;
        while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
        return value.substr(start, end - start);
    }

    static Node textNode(const std::string& value) {
        Node node;
        node.type = Node::Type::Text;
        node.value = value;
        return node;
    }

    void handleDirective(std::vector<Node>& nodes, const std::string& name, const std::string& args) {
        if (name == "if" || name == "unless") {
            Node node;
            node.type = Node::Type::If;
            node.conditions.push_back(name == "unless" ? "!(" + args + ")" : args);

            std::string stop;
            std::string stopArgs;
            node.branches.push_back(parseUntil({"elseif", "else", "endif", "endunless"}, stop, stopArgs));
            while (stop == "elseif") {
                node.conditions.push_back(args.empty() ? stopArgs : stopArgs);
                node.branches.push_back(parseUntil({"elseif", "else", "endif", "endunless"}, stop, stopArgs));
            }
            if (stop == "else") {
                node.branches.push_back(parseUntil({"endif", "endunless"}, stop, stopArgs));
            }
            nodes.push_back(node);
            return;
        }

        if (name == "foreach") {
            Node node;
            node.type = Node::Type::Foreach;
            const auto marker = args.find(" as ");
            std::string collection = marker == std::string::npos ? args : args.substr(0, marker);
            std::string target = marker == std::string::npos ? "" : args.substr(marker + 4);
            const auto arrow = target.find("=>");
            if (arrow != std::string::npos) {
                node.keyVariable = trimCopy(target.substr(0, arrow));
                node.variable = trimCopy(target.substr(arrow + 2));
            } else {
                node.variable = trimCopy(target);
            }
            if (!node.variable.empty() && node.variable.front() == '$') node.variable.erase(node.variable.begin());
            if (!node.keyVariable.empty() && node.keyVariable.front() == '$') node.keyVariable.erase(node.keyVariable.begin());
            node.value = trimCopy(collection);
            std::string stop;
            std::string stopArgs;
            node.children = parseUntil({"endforeach"}, stop, stopArgs);
            nodes.push_back(node);
            return;
        }

        if (name == "forelse") {
            Node node;
            node.type = Node::Type::Forelse;
            const auto marker = args.find(" as ");
            std::string collection = marker == std::string::npos ? args : args.substr(0, marker);
            std::string target = marker == std::string::npos ? "" : args.substr(marker + 4);
            const auto arrow = target.find("=>");
            if (arrow != std::string::npos) {
                node.keyVariable = trimCopy(target.substr(0, arrow));
                node.variable = trimCopy(target.substr(arrow + 2));
            } else {
                node.variable = trimCopy(target);
            }
            if (!node.variable.empty() && node.variable.front() == '$') node.variable.erase(node.variable.begin());
            if (!node.keyVariable.empty() && node.keyVariable.front() == '$') node.keyVariable.erase(node.keyVariable.begin());
            node.value = trimCopy(collection);
            std::string stop;
            std::string stopArgs;
            node.children = parseUntil({"empty", "endforelse"}, stop, stopArgs);
            if (stop == "empty") node.emptyChildren = parseUntil({"endforelse"}, stop, stopArgs);
            nodes.push_back(node);
            return;
        }

        if (name == "include") {
            Node node;
            node.type = Node::Type::Include;
            node.value = args;
            nodes.push_back(node);
            return;
        }

        if (name == "extends") {
            Node node;
            node.type = Node::Type::Extends;
            node.value = args;
            nodes.push_back(node);
            return;
        }

        if (name == "section") {
            const auto parts = splitTopLevel(args, ',');
            Node node;
            node.type = Node::Type::Section;
            if (parts.size() >= 2) {
                node.value = args;
            } else {
                node.value = args;
                std::string stop;
                std::string stopArgs;
                node.children = parseUntil({"endsection", "show"}, stop, stopArgs);
            }
            nodes.push_back(node);
            return;
        }

        if (name == "yield") {
            Node node;
            node.type = Node::Type::Yield;
            node.value = args;
            nodes.push_back(node);
            return;
        }

        if (name == "csrf") {
            Node node;
            node.type = Node::Type::Csrf;
            nodes.push_back(node);
            return;
        }

        if (name == "method") {
            Node node;
            node.type = Node::Type::Method;
            node.value = args;
            nodes.push_back(node);
            return;
        }

        if (name == "json") {
            Node node;
            node.type = Node::Type::Json;
            node.value = args;
            nodes.push_back(node);
            return;
        }

        nodes.push_back(textNode("@" + name));
    }

    const std::string& source_;
    std::size_t index_ = 0;
};

class Renderer {
public:
    using IncludeFn = std::function<std::string(const std::string&, const Support::Value&)>;

    Renderer(IncludeFn include, Support::Value data, std::map<std::string, std::string> sections = {})
        : include_(std::move(include)), data_(std::move(data)), sections_(std::move(sections)) {
        buffers_.emplace_back();
    }

    std::string render(const std::vector<Node>& nodes) {
        renderNodes(nodes);
        return buffers_.front();
    }

    const std::string& extendsName() const { return extends_; }
    const std::map<std::string, std::string>& sections() const { return sections_; }

private:
    void emit(const std::string& value) { buffers_.back() += value; }

    void renderNodes(const std::vector<Node>& nodes) {
        for (const auto& node : nodes) renderNode(node);
    }

    void renderNode(const Node& node) {
        switch (node.type) {
            case Node::Type::Text: emit(node.value); break;
            case Node::Type::Echo: emit(escapeHtml(Expression::evaluate(node.value, data_).toString())); break;
            case Node::Type::Raw: emit(Expression::evaluate(node.value, data_).toString()); break;
            case Node::Type::Json: emit(Expression::evaluate(node.value, data_).dump()); break;
            case Node::Type::Csrf:
                emit("<input type=\"hidden\" name=\"_token\" value=\"" + Illuminate::csrf_token() + "\">");
                break;
            case Node::Type::Method: {
                std::string verb = Expression::evaluate(node.value, data_).toString();
                for (char& c : verb) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                emit("<input type=\"hidden\" name=\"_method\" value=\"" + verb + "\">");
                break;
            }
            case Node::Type::Extends: extends_ = Expression::evaluate(node.value, data_).toString(); break;
            case Node::Type::Include: renderInclude(node); break;
            case Node::Type::Section: renderSection(node); break;
            case Node::Type::Yield: renderYield(node); break;
            case Node::Type::If: renderIf(node); break;
            case Node::Type::Foreach: renderForeach(node); break;
            case Node::Type::Forelse: renderForelse(node); break;
        }
    }

    void renderIf(const Node& node) {
        for (std::size_t i = 0; i < node.branches.size(); ++i) {
            const bool isElse = i >= node.conditions.size();
            if (isElse || Expression::evaluate(node.conditions[i], data_).truthy()) {
                renderNodes(node.branches[i]);
                return;
            }
        }
    }

    void renderForeach(const Node& node) {
        loop(node, false);
    }

    void renderForelse(const Node& node) {
        loop(node, true);
    }

    void loop(const Node& node, bool withEmpty) {
        const Support::Value collection = Expression::evaluate(node.value, data_);
        const std::size_t total = collection.isArray() ? collection.items().size() : 0;
        if (total == 0) {
            if (withEmpty) renderNodes(node.emptyChildren);
            return;
        }
        for (std::size_t index = 0; index < total; ++index) {
            const bool hadValue = data_.has(node.variable);
            const Support::Value previousValue = data_[node.variable];
            const bool hadKey = !node.keyVariable.empty() && data_.has(node.keyVariable);
            const Support::Value previousKey = node.keyVariable.empty() ? Support::Value() : data_[node.keyVariable];
            const bool hadLoop = data_.has("loop");
            const Support::Value previousLoop = data_["loop"];

            data_[node.variable] = collection.items()[index];
            if (!node.keyVariable.empty()) data_[node.keyVariable] = Support::Value(static_cast<long long>(index));
            Support::Value loop = Support::Value::object();
            loop["index"] = static_cast<long long>(index);
            loop["iteration"] = static_cast<long long>(index + 1);
            loop["first"] = index == 0;
            loop["last"] = index + 1 == total;
            loop["count"] = static_cast<long long>(total);
            data_["loop"] = loop;

            renderNodes(node.children);

            if (hadValue) data_[node.variable] = previousValue; else data_.remove(node.variable);
            if (!node.keyVariable.empty()) {
                if (hadKey) data_[node.keyVariable] = previousKey; else data_.remove(node.keyVariable);
            }
            if (hadLoop) data_["loop"] = previousLoop; else data_.remove("loop");
        }
    }

    void renderInclude(const Node& node) {
        const auto parts = splitTopLevel(node.value, ',');
        if (parts.empty()) return;
        const std::string name = Expression::evaluate(parts[0], data_).toString();
        Support::Value includeData = Support::Value::object();
        if (parts.size() > 1) includeData = Expression::evaluate(parts[1], data_);
        Support::Value merged = data_;
        if (includeData.isObject())
            for (const auto& entry : includeData.entries()) merged[entry.first] = entry.second;
        emit(include_(name, merged));
    }

    void renderSection(const Node& node) {
        const auto parts = splitTopLevel(node.value, ',');
        if (parts.empty()) return;
        const std::string name = Expression::evaluate(parts[0], data_).toString();
        if (parts.size() >= 2) {
            sections_[name] = Expression::evaluate(parts[1], data_).toString();
            return;
        }
        buffers_.emplace_back();
        renderNodes(node.children);
        sections_[name] = buffers_.back();
        buffers_.pop_back();
    }

    void renderYield(const Node& node) {
        const auto parts = splitTopLevel(node.value, ',');
        if (parts.empty()) return;
        const std::string name = Expression::evaluate(parts[0], data_).toString();
        auto section = sections_.find(name);
        if (section != sections_.end()) {
            emit(section->second);
        } else if (parts.size() > 1) {
            emit(Expression::evaluate(parts[1], data_).toString());
        }
    }

    IncludeFn include_;
    Support::Value data_;
    std::map<std::string, std::string> sections_;
    std::string extends_;
    std::vector<std::string> buffers_;
};

}
