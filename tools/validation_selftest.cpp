// Fase 6 self-test: new validation rules + FormRequest macros.
#include <cassert>
#include <iostream>
#include <string>

#include "Illuminate/Http/Request.h"
#include "Illuminate/Validation/FormRequest.h"
#include "Illuminate/Validation/Validator.h"

// CHECK() is a no-op under NDEBUG (Release builds). CHECK actually aborts.
#define CHECK(cond) do { if (!(cond)) { std::cerr << "[FAIL] " << #cond << " @" << __LINE__ << "\n"; return 1; } } while (0)

using Illuminate::Http::Request;
using Illuminate::Support::Value;
using Illuminate::Validation::AuthorizationException;
using Illuminate::Validation::FormRequest;
using Illuminate::Validation::ValidationException;
using Illuminate::Validation::Validator;

// Stub: the `unique:` rule references Illuminate::db(); the self-test does not
// exercise unique, but the symbol must resolve at link time.
namespace Illuminate {
    Database::Manager& db() {
        static Database::Manager instance("");
        return instance;
    }
}

static Value runRules(const Value& data, const std::map<std::string, std::string>& rules) {
    return Validator::validateData(data, rules);
}

static bool hasErrorFor(const Value& errors, const std::string& field) {
    return errors.has(field) && errors[field].isArray() && errors[field].items().size() > 0;
}

int main() {
    // confirmed: match (ok) vs mismatch (error).
    {
        Value data = Value::object();
        data["password"] = "secret123";
        data["password_confirmation"] = "secret123";
        auto errors = runRules(data, {{"password", "required|string|confirmed"}});
        CHECK(!hasErrorFor(errors, "password"));
    }
    {
        Value data = Value::object();
        data["password"] = "secret123";
        data["password_confirmation"] = "different";
        auto errors = runRules(data, {{"password", "required|string|confirmed"}});
        CHECK(hasErrorFor(errors, "password"));
    }
    std::cout << "[PASS] confirmed (match + mismatch)\n";

    // regex.
    {
        Value data = Value::object();
        data["code"] = "ABC123";
        auto errors = runRules(data, {{"code", "regex:^[A-Z]{3}[0-9]{3}$"}});
        CHECK(!hasErrorFor(errors, "code"));
        data["code"] = "abc";
        errors = runRules(data, {{"code", "regex:^[A-Z]{3}[0-9]{3}$"}});
        CHECK(hasErrorFor(errors, "code"));
    }
    std::cout << "[PASS] regex\n";

    // in / not_in.
    {
        Value data = Value::object();
        data["role"] = "admin";
        auto errors = runRules(data, {{"role", "in:admin,user,guest"}});
        CHECK(!hasErrorFor(errors, "role"));
        data["role"] = "root";
        errors = runRules(data, {{"role", "in:admin,user,guest"}});
        CHECK(hasErrorFor(errors, "role"));
        errors = runRules(data, {{"role", "not_in:root,superuser"}});
        CHECK(hasErrorFor(errors, "role"));
    }
    std::cout << "[PASS] in / not_in\n";

    // date / before / after.
    {
        Value data = Value::object();
        data["born"] = "2020-01-15";
        auto errors = runRules(data, {{"born", "date|after:2000-01-01|before:2021-01-01"}});
        CHECK(!hasErrorFor(errors, "born"));
        data["born"] = "1999-01-01";
        errors = runRules(data, {{"born", "date|after:2000-01-01"}});
        CHECK(hasErrorFor(errors, "born"));
        data["born"] = "not-a-date";
        errors = runRules(data, {{"born", "date"}});
        CHECK(hasErrorFor(errors, "born"));
    }
    std::cout << "[PASS] date / before / after\n";

    // array + distinct.
    {
        Value data = Value::object();
        Value tags = Value::array();
        tags.push("a");
        tags.push("b");
        data["tags"] = tags;
        auto errors = runRules(data, {{"tags", "array|distinct"}});
        CHECK(!hasErrorFor(errors, "tags"));
        tags.push("a");
        data["tags"] = tags;
        errors = runRules(data, {{"tags", "array|distinct"}});
        CHECK(hasErrorFor(errors, "tags"));
        data["tags"] = "not-an-array";
        errors = runRules(data, {{"tags", "array"}});
        CHECK(hasErrorFor(errors, "tags"));
    }
    std::cout << "[PASS] array + distinct\n";

    // nullable / sometimes: absent field is accepted.
    {
        Value data = Value::object();
        data["name"] = "Budi";
        auto errors = runRules(data, {{"name", "required|string|min:3"},
                                      {"nickname", "nullable|string|min:2"},
                                      {"avatar", "sometimes|string"}});
        CHECK(!hasErrorFor(errors, "name"));
        CHECK(!hasErrorFor(errors, "nickname"));
        CHECK(!hasErrorFor(errors, "avatar"));
    }
    std::cout << "[PASS] nullable / sometimes\n";

    // custom rule via extend().
    Validator::extend("even", [](const Value& v) {
        return v.isInt() && (v.asInt() % 2) == 0;
    });
    {
        Value data = Value::object();
        data["n"] = 4;
        auto errors = runRules(data, {{"n", "even"}});
        CHECK(!hasErrorFor(errors, "n"));
        data["n"] = 5;
        errors = runRules(data, {{"n", "even"}});
        CHECK(hasErrorFor(errors, "n"));
    }
    std::cout << "[PASS] custom rule (extend)\n";

    // FormRequest: construction validates; macro rules + authorize.
    struct DemoForm : FormRequest<DemoForm> {
        using FormRequest<DemoForm>::FormRequest;
        RULES({"name", "required|string|min:3"},
              {"email", "required|email"})
        AUTHORIZED(true)
    };
    {
        Request req = Request::fromHttp("POST", "/",
            {{"content-type", "application/x-www-form-urlencoded"}},
            "name=Budi&email=budi@example.com");
        DemoForm form(req);
        CHECK(form.validated().has("name"));
    }
    std::cout << "[PASS] FormRequest construction validates\n";

    // FormRequest: invalid data throws ValidationException.
    {
        Request req = Request::fromHttp("POST", "/",
            {{"content-type", "application/x-www-form-urlencoded"}},
            "name=x&email=not-an-email");
        bool threw = false;
        try { DemoForm form(req); }
        catch (const ValidationException&) { threw = true; }
        CHECK(threw);
    }
    std::cout << "[PASS] FormRequest throws ValidationException\n";

    // FormRequest: authorize=false throws AuthorizationException.
    struct ForbiddenForm : FormRequest<ForbiddenForm> {
        using FormRequest<ForbiddenForm>::FormRequest;
        RULES({"x", "required"})
        AUTHORIZED(false)
    };
    {
        Request req = Request::fromHttp("POST", "/",
            {{"content-type", "application/x-www-form-urlencoded"}},
            "x=1");
        bool threw = false;
        try { ForbiddenForm form(req); }
        catch (const AuthorizationException&) { threw = true; }
        CHECK(threw);
    }
    std::cout << "[PASS] FormRequest authorize=false -> AuthorizationException\n";

    std::cout << "\nAll validation self-tests passed.\n";
    return 0;
}
