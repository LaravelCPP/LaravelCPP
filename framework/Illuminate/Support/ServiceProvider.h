#pragma once

namespace Illuminate {

class Application;

namespace Support {

class ServiceProvider {
public:
    explicit ServiceProvider(Application& app) : app_(app) {}
    virtual ~ServiceProvider() = default;
    virtual void registerProvider() {}
    virtual void boot() {}

protected:
    Application& app_;
};

}

}
