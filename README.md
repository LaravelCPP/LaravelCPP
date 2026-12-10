# LaravelCpp

A Laravel-style PHP framework **rewritten in C++17**. It follows the official Laravel
[installation guide](https://laravel.com/docs/installation) structure — installer, `.env` configuration,
migrations, seeders, service providers, HTTP kernel, middleware, routing, Eloquent-style models and a
Blade-compatible view engine — compiled into **one native binary called `laravelcpp`**.

The UI is Laravel-flavoured (dark, brand red, hero + cards) but implemented as **LaravelCpp**.

## How you run it (the `php artisan` equivalent)

In PHP you type `php artisan serve`. Here you type **`artisan serve`** (cmd) or
**`.\bin\laravelcpp.exe artisan serve`** (pwsh): the first word is the runtime
binary, `artisan` is the command group, then the command itself.

Everything is bundled inside the project folder. The project runner
(`laravelcpp.exe` / `laravelcpp`) lives at the project root — like `php` — and
is **fully self-contained** on Windows (statically linked: no DLLs, no PATH
setup). On Linux/macOS its shared libraries live in **`bin/`** and are found
via the runner's RPATH automatically.

```powershell
# build the self-contained runner (once, and after C++ changes)
pwsh tools\build.ps1

# everything is dispatched through laravelcpp — bare invocations work
.\laravelcpp.exe artisan serve       # PowerShell
laravelcpp artisan serve             # cmd / Windows Terminal
artisan serve                        # multi-call alias (same binary, no shim)
pwsh tools\serve.ps1                 # helper: build + serve
```

The runner also fixes its own working directory: invoked from anywhere, it
changes into the project root it lives in, so `storage/`, `database/` and
views always resolve. `artisan` is the same executable dispatched by its own
name (busybox-style multi-call).

On Linux/macOS the runner is `./laravelcpp` — its RPATH points into `bin/`,
so it finds its shared libs without any `LD_LIBRARY_PATH` setup.

## Create a new project

```powershell
cd C:\file_my\learn\mini_laravel
artisan new ..\my-app               # or: laravelcpp.cmd new C:\projects\my-app
cd ..\my-app
pwsh tools\build.ps1
artisan serve
```

The generated folder gets its own `laravelcpp.json`, routes, views and `.env`.
Neither the binary nor engine packages are copied: packages are fetched from
the private registry on first build, and `pwsh tools\build.ps1` produces the
runner into the new project's root.

## Composer-style packages (C++)

The framework is no longer a single `framework/` folder. It is split into
Composer-style packages kept in the private registry repo
[`stepanusjanu19/laravelcpp-packages`](https://github.com/stepanusjanu19/laravelcpp-packages)
(one `illuminate/*` directory per component, each with its own `package.json`
and `require` list). The application declares what it needs in `laravelcpp.json`
(the `composer.json` equivalent):

```json
{
  "repositories": [
    {
      "type": "url",
      "url": "https://raw.githubusercontent.com/stepanusjanu19/laravelcpp-packages-dist/main",
      "sha256": "<sha256 of packages.json>"
    }
  ],
  "require": {
    "illuminate/foundation": "*",
    "illuminate/http": "*",
    "illuminate/server": "*"
  }
}
```

The `url` repository needs **no GitHub token**: it is a public static host (here,
a public dist repo on raw.githubusercontent.com) serving `packages.json` plus
`dist/<vendor>/<name>.zip`. Every zip is verified against the `sha256` recorded
in the index, and the index itself is verified against the `sha256` pinned in
`laravelcpp.json`, so a tampered or corrupted download aborts the install.
Setting `LARAVELCPP_REGISTRY_SECRET` (and publishing `packages.json.sig` from
`tools/build-index.ps1`) adds an HMAC-SHA256 signature check on the index.

`tools/vendor.ps1` resolves the dependency graph and copies the packages into
`vendor/`, generating `vendor/autoload.h` (the C++ equivalent of
`vendor/autoload.php`) and `vendor/packages.cmake` (include paths for CMake).
`tools/build.ps1` runs it automatically when `laravelcpp.json` changes.

Package lookup order: a local `packages/<vendor>/<name>` directory wins; otherwise
the package is fetched from the first working repository in `repositories`.
Supported repository types:

- `url` — tokenless static host serving `packages.json` + `dist/*.zip` (recommended).
- `github` / `vcs` — GitHub zipball; a **private** repo needs `GITHUB_TOKEN` or
  `gh auth token`, a public one needs nothing.

```powershell
# artisan equivalents (no token needed for a public url registry)
laravelcpp artisan vendor:install   # resolve + install packages into vendor/
laravelcpp artisan vendor:update    # force refresh (clears cache, re-downloads)
laravelcpp artisan vendor:list      # show installed packages

# or run the resolver directly
pwsh -NoProfile -File .\tools\vendor.ps1 [-Force]
```

To publish a package change, edit it in the registry repo, rerun
`tools/build-index.ps1` there, commit and push `main`. Consumers pick it up on the
next vendor run.

The HTTP engine itself lives in `illuminate/server` (native socket server) and
`illuminate/http` (request/response), both required by `illuminate/foundation`
and the app.

## Requirements

Cross-platform: Windows, Linux, macOS.

- **C++17 compiler**: g++ 9+ or clang++ 10+ or MSVC 2019+
- **CMake** 3.16+
- **PowerShell 7** (`pwsh`) — for Composer-style package resolution (cross-platform)
- **vcpkg** — native dependency manager (Argon2id password hashing)

### Install vcpkg (one-time, cross-platform)

```bash
# Windows
git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
set VCPKG_ROOT=C:\vcpkg

# Linux / macOS
git clone https://github.com/microsoft/vcpkg.git ~/vcpkg
~/vcpkg/bootstrap-vcpkg.sh
export VCPKG_ROOT=~/vcpkg
```

Native deps (Argon2id) are declared in `vcpkg.json` and resolved automatically by CMake manifest mode.

> **Apple Silicon (arm64) note:** the vcpkg `argon2` port declares `supports: x86 | x64`. On M1/M2/M3 either (a) build with the `x64-osx` triplet via Rosetta, or (b) let the build fall back to compiling the argon2 reference implementation in-tree automatically (no action needed — CMake detects the missing vcpkg port and builds argon2 from source).

### Build per platform

```bash
# Windows (PowerShell)
pwsh tools\build.ps1
pwsh tools\serve.ps1

# Linux / macOS (bash)
chmod +x tools/build.sh tools/serve.sh
./tools/build.sh
./tools/serve.sh
```

No PHP, Composer, Node or Docker required. All build/serve logic lives in
`tools/build.ps1` + `tools/serve.ps1` (pwsh 7, cross-platform); the `.sh` files
are thin shims so bash muscle-memory keeps working.

## Everyday workflow

| Step | Command (from the project folder) |
|---|---|
| Start dev server | `laravelcpp artisan serve` (Windows) · `./laravelcpp artisan serve` (Unix) |
| Custom port | `laravelcpp artisan serve --host=0.0.0.0 --port=8080` |
| Rebuild after C++ changes | Windows: `pwsh tools\build.ps1` · Linux/macOS: `./tools/build.sh` |
| Build + serve in one | Windows: `pwsh tools\serve.ps1` · Linux/macOS: `./tools/serve.sh` |
| View/CSS change only | refresh the browser (no rebuild) |
| Create controller | `artisan make:controller ReportController` |
| Create model | `artisan make:model Invoice` |
| Create middleware | `artisan make:middleware EnsureTokenIsValid` |
| Database | `artisan migrate`, `migrate:fresh --seed`, `migrate:status`, `migrate:rollback`, `db:seed` |
| Inspect app | `artisan about`, `route:list`, `config:show`, `key:generate` |
| JWT keys (api guard) | `artisan jwt:keys` |
| Security self-tests | `cmake -B build -DLARAVELCPP_BUILD_TESTS=ON` then `cmake --build build --config Release` → run `build/Release/*_selftest.exe` (test sources ship inside the engine packages, `vendor/illuminate/<pkg>/tests/`) |
| One-shot request | `laravelcpp http GET /api/health` |

> `artisan` is the multi-call alias of the same self-contained runner (built as
> `artisan.exe`); bare invocations need no PATH setup on any platform.

## Command reference

```
laravelcpp list                 List all commands
laravelcpp new <name>           Create a new application
laravelcpp artisan <cmd>        Run an Artisan command
laravelcpp <cmd>                Artisan shorthand (same as `laravelcpp artisan <cmd>`)
laravelcpp http <METHOD> <PATH> [BODY|-] [HEADER:VALUE ...]
laravelcpp --version            Show version
```

(`laravelcpp` above = `laravelcpp.exe` on Windows — statically linked, runs
bare — `./laravelcpp` on Unix.)

## Directory structure (Laravel → LaravelCpp)

```
packages/illuminate/   ← framework packages (Composer-style, one per component)
vendor/                ← generated by tools/vendor.ps1 (autoload.h, packages.cmake)
app/
  Console/Kernel.h                 artisan commands
  Exceptions/Handler.h             404 / 422 / 500 rendering
  Http/
    Controllers/                   web + Api controllers
    Kernel.h                       global middleware, groups, aliases
    Middleware/                    15 default Laravel middleware
    Requests/StoreUserRequest.h    form request validation
  Models/User.h                    Eloquent-style model
  Providers/                       AppServiceProvider, RouteServiceProvider
  Services/GreetingService.h
bootstrap/                         app bootstrap, providers, helpers
config/app.cpp                     config repository (dot notation)
database/                          migrations, seeders, JSON database
framework/Illuminate/              Foundation, Container, Contracts, Routing,
                                   Pipeline, Http, View, Database, Auth,
                                   Validation, Config, Support
public/http_cli.cpp                HTTP front controller (used by `laravelcpp http`)
public/assets/app.css              LaravelCpp UI theme
resources/views/                   Blade-style templates (*.html)
routes/web.cpp, routes/api.cpp     route registration
storage/framework/                 sessions, cache, logs
storage/oauth/                     JWT keypair (artisan jwt:keys; gitignored)
laravelcpp.cpp                     single binary: installer + artisan + http dispatcher
laravelcpp.exe / laravelcpp        self-contained project runner at the root (built, gitignored)
bin/                               Unix only: runtime shared libs for the runner (gitignored)
tools/build.ps1, tools/serve.ps1        cross-platform build + serve (single source of truth, pwsh 7)
tools/build.sh, tools/serve.sh          bash shims that exec the pwsh scripts
vendor/illuminate/<pkg>/tests/         engine security self-tests (shipped inside the packages)
```

## Laravel mapping

| Laravel | LaravelCpp |
|---|---|
| `php artisan serve` | `laravelcpp artisan serve` |
| `laravel new` | `laravelcpp new` |
| `.env` + `config/*.php` | `.env` + `config/app.cpp` |
| `public/index.php` | `public/http_cli.cpp` |
| `bootstrap/app.php` | `bootstrap/app.cpp` |
| `app/Http/Kernel.php` | `app/Http/Kernel.h` |
| `routes/web.php` / `api.php` | `routes/web.cpp` / `api.cpp` |
| `php artisan migrate` | `laravelcpp artisan migrate` |
| `php artisan make:*` | `laravelcpp artisan make:controller` / `model` / `middleware` |
| `resources/views/*.blade.php` | `resources/views/*.html` (same directives) |
| Eloquent / SQLite/MySQL | Model + query builder over JSON driver |

## Views

The Blade-style engine supports `{{ }}`, `{!! !!}`, `@if/@elseif/@else/@endif`,
`@unless`, `@foreach`, `@forelse/@empty`, `@include`, `@extends`, `@section`, `@yield`,
`@csrf`, `@method`, `@json`, plus helpers `config()`, `old()`, `csrf_token()`, `route()`,
`url()`, `request_path()`, `auth_check()`, `count()`, `strtoupper()`, `substr()`, `implode()`.

## Routes

```
GET     /                     welcome
GET     /about                framework map
GET     /login                login form
POST    /login                login attempt
POST    /logout               logout
GET     /dashboard            auth-protected dashboard
GET     /users                users index
GET     /users/create         create form
POST    /users                store (validated)
GET     /users/{user}         show
GET     /users/{user}/edit    edit
PUT     /users/{user}         update
DELETE  /users/{user}         destroy
GET     /api/health           JSON health
GET     /api/users            JSON list
POST    /api/users            JSON store
GET     /api/users/{user}     JSON show (bearer)
PUT     /api/users/{user}     JSON update (bearer)
DELETE  /api/users/{user}     JSON destroy (bearer)
```

## Seeded accounts

| Email | Password | Bearer token |
|---|---|---|
| budi@example.com | secret123 | token-budi |
| siti@example.com | secret456 | token-siti |

API example:

```powershell
Invoke-RestMethod http://localhost:8000/api/users
Invoke-RestMethod http://localhost:8000/api/users/1 -Headers @{ Authorization = "Bearer token-budi" }
```

## Manual build

```powershell
g++ -std=c++17 -I. -Iframework -o laravelcpp.build laravelcpp.cpp public/http_cli.cpp bootstrap/app.cpp bootstrap/providers.cpp bootstrap/helpers.cpp config/app.cpp routes/web.cpp routes/api.cpp -lws2_32
Copy-Item laravelcpp.build laravelcpp
```

Or CMake: `cmake -B build -S . && cmake --build build --config Release`.

## Reset

```powershell
laravelcpp artisan migrate:fresh --seed
```
