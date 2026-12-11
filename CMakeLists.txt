cmake_minimum_required(VERSION 3.16)
project(laravelcpp LANGUAGES CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# vcpkg manifest mode: set VCPKG_ROOT or pass -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
# build.ps1 passes the toolchain file automatically.
if(DEFINED ENV{VCPKG_ROOT} AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE STRING "" FORCE)
endif()

# Resolve packages declared in laravelcpp.json into vendor/ (Composer-style).
# Runs on all platforms via pwsh (PowerShell 7, cross-platform).
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/vendor/packages.cmake)
    find_program(PWSH_EXECUTABLE pwsh)
    if(NOT PWSH_EXECUTABLE)
        message(FATAL_ERROR "pwsh (PowerShell 7) not found. Install it to resolve packages, or run tools/vendor.ps1 manually.")
    endif()
    execute_process(
        COMMAND ${PWSH_EXECUTABLE} -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tools/vendor.ps1
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        RESULT_VARIABLE VENDOR_RESULT)
    if(NOT VENDOR_RESULT EQUAL 0)
        message(FATAL_ERROR "Package resolution failed. Run tools/vendor.ps1 manually.")
    endif()
endif()
include(${CMAKE_CURRENT_SOURCE_DIR}/vendor/packages.cmake)

set(FRAMEWORK_INCLUDES
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${LARAVELCPP_PACKAGE_INCLUDES}
)

add_executable(laravelcpp
    laravelcpp.cpp
    public/http_cli.cpp
    bootstrap/app.cpp
    bootstrap/providers.cpp
    bootstrap/helpers.cpp
    config/app.cpp
    routes/web.cpp
    routes/api.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/illuminate/cache/Illuminate/Cache/Cache.cpp
)

target_include_directories(laravelcpp PRIVATE ${FRAMEWORK_INCLUDES})

# OWASP hardening: Argon2id password hashing (illuminate/hashing).
# Primary: vcpkg argon2 (x64/x86). Fallback on arm64 (Apple Silicon) where vcpkg
# argon2 port is unavailable: fetch reference impl source and build in-tree.
find_package(unofficial-argon2 CONFIG QUIET)
if(unofficial-argon2_FOUND)
    target_link_libraries(laravelcpp PRIVATE unofficial::argon2::libargon2)
else()
    message(STATUS "unofficial-argon2 not found via vcpkg; building argon2 reference in-tree (arm64 fallback).")
    include(ExternalProject)
    set(ARGON2_SRC_DIR "${CMAKE_BINARY_DIR}/argon2-src")
    set(ARGON2_BIN_DIR "${CMAKE_BINARY_DIR}/argon2-build")
    ExternalProject_Add(argon2_ext
        GIT_REPOSITORY https://github.com/P-H-C/phc-winner-argon2.git
        GIT_TAG 20190702
        SOURCE_DIR ${ARGON2_SRC_DIR}
        BINARY_DIR ${ARGON2_BIN_DIR}
        BUILD_IN_SOURCE 0
        CONFIGURE_COMMAND ""
        BUILD_COMMAND make -j4
        INSTALL_COMMAND make install PREFIX=${ARGON2_BIN_DIR}/install
        BUILD_BYPRODUCTS ${ARGON2_BIN_DIR}/install/lib/libargon2.a
    )
    add_library(argon2_inproc STATIC IMPORTED)
    set_property(TARGET argon2_inproc PROPERTY IMPORTED_LOCATION ${ARGON2_BIN_DIR}/install/lib/libargon2.a)
    target_include_directories(laravelcpp PRIVATE ${ARGON2_BIN_DIR}/install/include)
    target_link_libraries(laravelcpp PRIVATE argon2_inproc)
    add_dependencies(laravelcpp argon2_ext)
    find_package(Threads REQUIRED)
    target_link_libraries(laravelcpp PRIVATE Threads::Threads)
endif()

# OpenSSL for cookie integrity (HMAC-SHA256) — Fase 5 session hardening.
# Also needed for upcoming Fase 4 JWT/JWKS signature verification.
find_package(OpenSSL REQUIRED)
target_link_libraries(laravelcpp PRIVATE OpenSSL::Crypto)

# SQLite driver (illuminate/database SqliteConnection.h).
find_package(unofficial-sqlite3 CONFIG QUIET)
if(unofficial-sqlite3_FOUND)
    target_link_libraries(laravelcpp PRIVATE unofficial::sqlite3::sqlite3)
    target_compile_definitions(laravelcpp PRIVATE LARAVELCPP_HAVE_SQLITE)
else()
    message(STATUS "sqlite3 not found via vcpkg; SqliteConnection disabled (JSON driver still works).")
endif()

# MySQL (libmariadb) driver (illuminate/database MySqlConnection.h).
find_package(unofficial-libmariadb CONFIG QUIET)
if(unofficial-libmariadb_FOUND)
    target_link_libraries(laravelcpp PRIVATE unofficial::libmariadb)
    target_compile_definitions(laravelcpp PRIVATE LARAVELCPP_HAVE_MYSQL)
else()
    message(STATUS "libmariadb not found via vcpkg; MySQL driver disabled.")
endif()

# PostgreSQL (libpq) driver (illuminate/database PgConnection.h).
find_package(PostgreSQL QUIET)
if(PostgreSQL_FOUND)
    target_link_libraries(laravelcpp PRIVATE PostgreSQL::PostgreSQL)
    target_compile_definitions(laravelcpp PRIVATE LARAVELCPP_HAVE_PGSQL)
else()
    message(STATUS "libpq not found via vcpkg; PostgreSQL driver disabled.")
endif()

# libcurl for remote HTTPS JWKS fetch (illuminate/jwt JwkResolverCurl.h, opt-in).
# The jwt package core is libcurl-free; only the curl fetcher header needs this.
find_package(CURL CONFIG QUIET)
if(CURL_FOUND)
    target_link_libraries(laravelcpp PRIVATE CURL::libcurl)
    target_compile_definitions(laravelcpp PRIVATE LARAVELCPP_HAVE_CURL)
else()
    message(STATUS "libcurl not found via vcpkg; remote JWKS fetch disabled (local-key JWT still works).")
endif()

# Runtime libs live in bin/ next to the root project runner (Windows finds
# DLLs via the PATH set by the root shims; on Unix the loader follows the
# binary's RPATH).
if(NOT WIN32)
    set_target_properties(laravelcpp PROPERTIES BUILD_RPATH "\$ORIGIN/bin")
endif()

# Deploy: POST_BUILD is the single owner of the root-artefact copy — works
# identically for a direct `cmake --build` and for tools/build.ps1 (which then
# only orchestrates vendor resolution, vcpkg and the Unix .so deployment).
if(WIN32)
    add_custom_command(TARGET laravelcpp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:laravelcpp> ${CMAKE_SOURCE_DIR}/laravelcpp.exe
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:laravelcpp> ${CMAKE_SOURCE_DIR}/artisan.exe)
else()
    add_custom_command(TARGET laravelcpp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:laravelcpp> ${CMAKE_SOURCE_DIR}/laravelcpp
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:laravelcpp> ${CMAKE_SOURCE_DIR}/artisan)
endif()

if(WIN32)
    target_link_libraries(laravelcpp PRIVATE ws2_32)
endif()

# Engine security self-tests — shipped inside the vendor packages
# (illuminate/jwt/tests, illuminate/validation/tests). The app only wires the
# targets; the tests themselves belong to the engine, not this skeleton.
# Opt-in: cmake -B build -DLARAVELCPP_BUILD_TESTS=ON. Default OFF keeps the
# everyday build producing just the app binary.
option(LARAVELCPP_BUILD_TESTS "Build engine security self-tests" OFF)
if(LARAVELCPP_BUILD_TESTS)
    set(JWT_SELFTEST_SRC ${CMAKE_CURRENT_SOURCE_DIR}/vendor/illuminate/jwt/tests/jwt_selftest.cpp)
    set(VALIDATION_SELFTEST_SRC ${CMAKE_CURRENT_SOURCE_DIR}/vendor/illuminate/validation/tests/validation_selftest.cpp)
    if(EXISTS ${JWT_SELFTEST_SRC})
        add_executable(jwt_selftest
            ${JWT_SELFTEST_SRC}
            ${CMAKE_CURRENT_SOURCE_DIR}/vendor/illuminate/cache/Illuminate/Cache/Cache.cpp)
        target_include_directories(jwt_selftest PRIVATE ${FRAMEWORK_INCLUDES})
        find_package(OpenSSL REQUIRED)
        target_link_libraries(jwt_selftest PRIVATE OpenSSL::Crypto)
    else()
        message(STATUS "jwt selftest not found in vendor/ — resolve packages first (pwsh tools/vendor.ps1).")
    endif()
    if(EXISTS ${VALIDATION_SELFTEST_SRC})
        add_executable(validation_selftest ${VALIDATION_SELFTEST_SRC})
        target_include_directories(validation_selftest PRIVATE ${FRAMEWORK_INCLUDES})
    else()
        message(STATUS "validation selftest not found in vendor/ — resolve packages first (pwsh tools/vendor.ps1).")
    endif()
    set(DB_SELFTEST_SRC ${CMAKE_CURRENT_SOURCE_DIR}/vendor/illuminate/database/tests/db_selftest.cpp)
    if(EXISTS ${DB_SELFTEST_SRC})
        add_executable(db_selftest ${DB_SELFTEST_SRC})
        target_include_directories(db_selftest PRIVATE ${FRAMEWORK_INCLUDES})
        if(unofficial-sqlite3_FOUND)
            target_link_libraries(db_selftest PRIVATE unofficial::sqlite3::sqlite3)
            target_compile_definitions(db_selftest PRIVATE LARAVELCPP_HAVE_SQLITE)
            # Same static-lib set as the app — reproduces symbol conflicts, if any.
            find_package(OpenSSL REQUIRED)
            target_link_libraries(db_selftest PRIVATE OpenSSL::Crypto OpenSSL::SSL)
            find_package(CURL CONFIG QUIET)
            if(CURL_FOUND)
                target_link_libraries(db_selftest PRIVATE CURL::libcurl)
            endif()
            find_package(unofficial-argon2 CONFIG QUIET)
            if(unofficial-argon2_FOUND)
                target_link_libraries(db_selftest PRIVATE unofficial::argon2::libargon2)
            endif()
        endif()
        if(unofficial-libmariadb_FOUND)
            target_link_libraries(db_selftest PRIVATE unofficial::libmariadb)
            target_compile_definitions(db_selftest PRIVATE LARAVELCPP_HAVE_MYSQL)
        endif()
        find_package(PostgreSQL QUIET)
        if(PostgreSQL_FOUND)
            target_link_libraries(db_selftest PRIVATE PostgreSQL::PostgreSQL)
            target_compile_definitions(db_selftest PRIVATE LARAVELCPP_HAVE_PGSQL)
        endif()
    else()
        message(STATUS "db selftest not found in vendor/ — resolve packages first (pwsh tools/vendor.ps1).")
    endif()

    set(QUEUE_SELFTEST_SRC ${CMAKE_CURRENT_SOURCE_DIR}/vendor/illuminate/queue/tests/queue_selftest.cpp)
    if(EXISTS ${QUEUE_SELFTEST_SRC})
        add_executable(queue_selftest ${QUEUE_SELFTEST_SRC})
        target_include_directories(queue_selftest PRIVATE ${FRAMEWORK_INCLUDES})
        if(unofficial-sqlite3_FOUND)
            target_link_libraries(queue_selftest PRIVATE unofficial::sqlite3::sqlite3)
            target_compile_definitions(queue_selftest PRIVATE LARAVELCPP_HAVE_SQLITE)
        endif()
    endif()

    set(SCHEDULE_SELFTEST_SRC ${CMAKE_CURRENT_SOURCE_DIR}/vendor/illuminate/schedule/tests/schedule_selftest.cpp)
    if(EXISTS ${SCHEDULE_SELFTEST_SRC})
        add_executable(schedule_selftest
            ${SCHEDULE_SELFTEST_SRC}
            ${CMAKE_CURRENT_SOURCE_DIR}/vendor/illuminate/cache/Illuminate/Cache/Cache.cpp)
        target_include_directories(schedule_selftest PRIVATE ${FRAMEWORK_INCLUDES})
    endif()
endif()

