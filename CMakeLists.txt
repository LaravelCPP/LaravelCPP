cmake_minimum_required(VERSION 3.16)
project(laravelcpp LANGUAGES CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(FRAMEWORK_INCLUDES
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/framework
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
