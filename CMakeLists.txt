cmake_minimum_required(VERSION 3.16)
project(laravelcpp LANGUAGES CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Resolve packages declared in laravelcpp.json into vendor/ (Composer-style).
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/vendor/packages.cmake AND WIN32)
    execute_process(
        COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tools/vendor.ps1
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
)

target_include_directories(laravelcpp PRIVATE ${FRAMEWORK_INCLUDES})

if(WIN32)
    target_link_libraries(laravelcpp PRIVATE ws2_32)
endif()
