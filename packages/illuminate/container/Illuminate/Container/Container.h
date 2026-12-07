#pragma once
#include <any>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <typeinfo>

#include "Illuminate/Support/ClassString.h"

namespace Illuminate {

class Container {
public:
    using Factory = std::function<std::any(Container&)>;

    template <class T, class F>
    void bind(F factory) {
        Factory wrapped = [f = std::move(factory)](Container& container) -> std::any {
            std::shared_ptr<T> object = f(container);
            return std::any(object);
        };
        bindings_[std::type_index(typeid(T))] = wrapped;
        named_[Support::classString<T>()] = wrapped;
        instances_.erase(std::type_index(typeid(T)));
        namedInstances_.erase(Support::classString<T>());
    }

    template <class T, class F>
    void singleton(F factory) {
        bind<T>(factory);
        singletons_.insert(std::type_index(typeid(T)));
        namedSingletons_.insert(Support::classString<T>());
    }

    template <class T>
    void instance(std::shared_ptr<T> object) {
        instances_[std::type_index(typeid(T))] = object;
        namedInstances_[Support::classString<T>()] = object;
    }

    template <class T>
    bool bound() const {
        return bindings_.count(std::type_index(typeid(T))) > 0 ||
               instances_.count(std::type_index(typeid(T))) > 0;
    }

    template <class T>
    std::shared_ptr<T> make() {
        const auto type = std::type_index(typeid(T));
        auto instance = instances_.find(type);
        if (instance != instances_.end()) return std::any_cast<std::shared_ptr<T>>(instance->second);

        auto factory = bindings_.find(type);
        if (factory == bindings_.end()) {
            if constexpr (std::is_default_constructible_v<T>) return std::make_shared<T>();
            throw std::runtime_error("Target class [" + Support::classString<T>() + "] does not exist.");
        }

        std::shared_ptr<T> object = std::any_cast<std::shared_ptr<T>>(factory->second(*this));
        if (singletons_.count(type)) instances_[type] = object;
        return object;
    }

    void bind(const std::string& name, Factory factory) { named_[name] = std::move(factory); }
    void singleton(const std::string& name, Factory factory) {
        named_[name] = std::move(factory);
        namedSingletons_.insert(name);
    }
    void instance(const std::string& name, std::any object) { namedInstances_[name] = std::move(object); }
    bool bound(const std::string& name) const { return named_.count(name) > 0 || namedInstances_.count(name) > 0; }

    std::any makeAny(const std::string& name) {
        auto instance = namedInstances_.find(name);
        if (instance != namedInstances_.end()) return instance->second;

        auto factory = named_.find(name);
        if (factory == named_.end()) throw std::runtime_error("Target [" + name + "] is not bound.");
        std::any object = factory->second(*this);
        if (namedSingletons_.count(name)) namedInstances_[name] = object;
        return object;
    }

private:
    std::map<std::type_index, Factory> bindings_;
    std::map<std::type_index, std::any> instances_;
    std::set<std::type_index> singletons_;
    std::map<std::string, Factory> named_;
    std::map<std::string, std::any> namedInstances_;
    std::set<std::string> namedSingletons_;
};

}
