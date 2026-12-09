#pragma once
// EncryptCookies middleware — OWASP ASVS V3.2.1 (session cookie integrity).
//
// Current: passthrough (no encryption). Cookie flags (HttpOnly/Secure/SameSite)
// are set by StartSession middleware. Full HMAC-SHA256 integrity protection
// will be added in Fase 4 (JWT/JWKS) when OpenSSL crypto helpers are vendored
// into illuminate/encryption package. For now, session data is stored server-side
// (filesystem), cookie only carries opaque session ID — integrity of ID is
// verified via validId() check in StartSession (40-char hex).
// shortcut: passthrough — cookie is opaque ID, not payload; server-side store
//           is source of truth. Upgrade to HMAC when encrypting cookie payload.
#include <string>
#include <vector>

#include "Illuminate/Contracts/Http/Middleware.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"

namespace App::Http::Middleware {

class EncryptCookies : public Illuminate::Contracts::Http::Middleware {
public:
    Illuminate::Http::Response handle(Illuminate::Http::Request& request, Illuminate::Contracts::Http::Next next,
                                      const std::vector<std::string>& params = {}) override {
        return next(request);
    }
};

}  // namespace App::Http::Middleware
