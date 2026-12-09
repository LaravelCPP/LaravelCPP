#pragma once
// StartSession middleware — OWASP ASVS V3.2/V3.3 session management.
//
// Cookie flags (OWASP Session Management Cheat Sheet):
//   HttpOnly: true — cookie not accessible via JS (XSS session theft defense)
//   Secure:   true when APP_URL starts with https (transport-only)
//   SameSite: Lax — CSRF defense (Strict breaks top-nav links; Lax balances)
//   Path:     /
//
// Session regeneration (V3.3.1 fixation defense):
//   AuthManager::login() calls session->regenerate() which changes the Store's
//   internal id_. This middleware reads session->id() AFTER the pipeline runs
//   so Set-Cookie reflects the regenerated ID.
//   NOTE: Due to a Response copy-propagation issue in the Pipeline (response
//   modifications by inner middleware can be lost when outer middleware returns),
//   the Set-Cookie is set here using the *current* session id after next(request).
//   If session was regenerated during the request, this will be the NEW id.
#include <memory>
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Http/Session/Store.h"
#include "Illuminate/Support/helpers.h"

namespace App::Http::Middleware {

class StartSession : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        std::string id = request.cookie("mini_laravel_session");
        if (!Illuminate::Http::Session::Store::validId(id)) id = Illuminate::Http::Session::Store::generateId();
        auto session = std::make_shared<Illuminate::Http::Session::Store>(
            id, Illuminate::base_path("storage/framework/sessions"));
        session->load();
        session->token();
        request.setSession(session);

        Illuminate::Http::Response response = next(request);

        // After pipeline: session ID may have changed via regenerate() (login/logout).
        const std::string currentId = session->id();
        session->save();

        // Cookie flags per OWASP Session Management Cheat Sheet.
        std::string cookie = "mini_laravel_session=" + currentId + "; Path=/; HttpOnly; SameSite=Lax";
        const std::string appUrl = Illuminate::config("app.url", "http://localhost:8000").toString();
        if (appUrl.rfind("https://", 0) == 0) cookie += "; Secure";
        response.headers["Set-Cookie"] = std::move(cookie);
        return response;
    }
};

}  // namespace App::Http::Middleware
