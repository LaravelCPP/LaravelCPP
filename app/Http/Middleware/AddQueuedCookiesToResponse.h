#pragma once
// AddQueuedCookiesToResponse — adds XSRF-TOKEN cookie for JS frameworks.
// OWASP CSRF defense (paired with VerifyCsrfToken middleware):
//   - XSRF-TOKEN: readable by JS (no HttpOnly), consumed by SPA on POST/PUT/DELETE
//   - session cookie: HttpOnly (not readable by JS)
// Both SameSite=Lax for modern CSRF defense.
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/helpers.h"

namespace App::Http::Middleware {

class AddQueuedCookiesToResponse : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        Illuminate::Http::Response response = next(request);

        // XSRF-TOKEN: JS-readable, paired with session cookie's HttpOnly.
        auto session = request.session();
        if (session) {
            const std::string token = session->token();
            if (!token.empty()) {
                std::string cookie = "XSRF-TOKEN=" + token + "; Path=/; SameSite=Lax";
                const std::string appUrl = Illuminate::config("app.url", "http://localhost:8000").toString();
                if (appUrl.rfind("https://", 0) == 0) cookie += "; Secure";
                // Append to existing Set-Cookie (StartSession already set session cookie).
                auto it = response.headers.find("Set-Cookie");
                if (it != response.headers.end())
                    it->second += ", " + cookie;
                else
                    response.headers["Set-Cookie"] = std::move(cookie);
            }
        }
        return response;
    }
};

}  // namespace App::Http::Middleware
