#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Kernel.h"
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Pipeline/Pipeline.h"
#include "Illuminate/Support/ClassString.h"
#include "app/Exceptions/Handler.h"
#include "app/Http/Middleware/AddQueuedCookiesToResponse.h"
#include "app/Http/Middleware/Authenticate.h"
#include "app/Http/Middleware/ConvertEmptyStringsToNull.h"
#include "app/Http/Middleware/EncryptCookies.h"
#include "app/Http/Middleware/HandleCors.h"
#include "app/Http/Middleware/PreventRequestsDuringMaintenance.h"
#include "app/Http/Middleware/RedirectIfAuthenticated.h"
#include "app/Http/Middleware/ShareErrorsFromSession.h"
#include "app/Http/Middleware/StartSession.h"
#include "app/Http/Middleware/SubstituteBindings.h"
#include "app/Http/Middleware/ThrottleRequests.h"
#include "app/Http/Middleware/TrimStrings.h"
#include "app/Http/Middleware/TrustProxies.h"
#include "app/Http/Middleware/ValidatePostSize.h"
#include "app/Http/Middleware/VerifyCsrfToken.h"

namespace App::Http {

class Kernel : public Illuminate::Contracts::Http::Kernel {
public:
    explicit Kernel(Illuminate::Application& app) : app_(app), handler_(app) {
        middleware = {
            Illuminate::Support::classString<Middleware::TrustProxies>(),
            Illuminate::Support::classString<Middleware::HandleCors>(),
            Illuminate::Support::classString<Middleware::PreventRequestsDuringMaintenance>(),
            Illuminate::Support::classString<Middleware::ValidatePostSize>(),
            Illuminate::Support::classString<Middleware::TrimStrings>(),
            Illuminate::Support::classString<Middleware::ConvertEmptyStringsToNull>(),
        };
        middlewareGroups = {
            {"web",
             {
                 Illuminate::Support::classString<Middleware::EncryptCookies>(),
                 Illuminate::Support::classString<Middleware::AddQueuedCookiesToResponse>(),
                 Illuminate::Support::classString<Middleware::StartSession>(),
                 Illuminate::Support::classString<Middleware::ShareErrorsFromSession>(),
                 Illuminate::Support::classString<Middleware::VerifyCsrfToken>(),
                 Illuminate::Support::classString<Middleware::SubstituteBindings>(),
             }},
            {"api",
             {
                 Illuminate::Support::classString<Middleware::ThrottleRequests>() + ":60,60",
                 Illuminate::Support::classString<Middleware::SubstituteBindings>(),
             }},
        };
        routeMiddleware = {
            {"auth", Illuminate::Support::classString<Middleware::Authenticate>()},
            {"guest", Illuminate::Support::classString<Middleware::RedirectIfAuthenticated>()},
            {"throttle", Illuminate::Support::classString<Middleware::ThrottleRequests>()},
            {"bindings", Illuminate::Support::classString<Middleware::SubstituteBindings>()},
        };
        app_.router().aliasMiddleware(routeMiddleware);
        app_.router().middlewareGroups(middlewareGroups);
    }

    Illuminate::Http::Response handle(Illuminate::Http::Request& request) override {
        app_.setCurrentRequest(&request);
        try {
            Illuminate::Pipeline::Pipeline pipeline(app_.container());
            pipeline.send(request);
            pipeline.through(middleware);
            return pipeline.then([this](Illuminate::Http::Request& current) {
                return app_.router().dispatch(current);
            });
        } catch (const Illuminate::Http::Exceptions::HttpException& exception) {
            return handler_.render(request, exception);
        } catch (const Illuminate::Validation::ValidationException& exception) {
            return handler_.render(request, exception);
        } catch (const std::exception& exception) {
            return handler_.render(request, exception);
        }
    }

    void terminate(Illuminate::Http::Request& request, Illuminate::Http::Response& response) override {}

    std::vector<std::string> middleware;
    std::map<std::string, std::vector<std::string>> middlewareGroups;
    std::map<std::string, std::string> routeMiddleware;

private:
    Illuminate::Application& app_;
    Exceptions::Handler handler_;
};

}













