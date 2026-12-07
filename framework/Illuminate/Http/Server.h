#pragma once
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <cstddef>
#include <ctime>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>

#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Http/Request.h"
#include "Illuminate/Http/Response.h"
#include "Illuminate/Support/Str.h"

namespace Illuminate::Http {

class Server {
public:
#ifdef _WIN32
    using Handle = SOCKET;
#else
    using Handle = int;
#endif

    Server(std::string host, int port, Application& app)
        : host_(std::move(host)), port_(port), app_(app) {}

    void run() {
        Handle server = open();
        std::cout << "Mini Laravel development server started: http://" << host_ << ":" << port_ << "\n";
        std::cout << "Press Ctrl+C to stop.\n" << std::flush;

        while (true) {
            sockaddr_in clientAddress{};
#ifdef _WIN32
            int addressLength = sizeof(clientAddress);
#else
            socklen_t addressLength = sizeof(clientAddress);
#endif
            Handle client = accept(server, reinterpret_cast<sockaddr*>(&clientAddress), &addressLength);
            if (client == Invalid) continue;

            setTimeout(client);
            try {
                handleClient(client);
            } catch (const std::exception& exception) {
                std::cerr << "Request error: " << exception.what() << "\n";
                try {
                    Response response("Internal Server Error", 500);
                    response.headers["Content-Type"] = "text/plain";
                    response.headers["Connection"] = "close";
                    sendAll(client, response.serialize());
                } catch (...) {
                }
            }
            closeSocket(client);
        }
        closeSocket(server);
    }

private:
#ifdef _WIN32
    static constexpr Handle Invalid = INVALID_SOCKET;
#else
    static constexpr Handle Invalid = -1;
#endif

    Handle open() {
#ifdef _WIN32
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            throw std::runtime_error("WSAStartup failed.");
#endif
        Handle server = socket(AF_INET, SOCK_STREAM, 0);
        if (server == Invalid) throw std::runtime_error("Unable to create server socket.");

#ifdef _WIN32
        BOOL reuse = TRUE;
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
        int reuse = 1;
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<unsigned short>(port_));

        std::string host = host_ == "localhost" ? "127.0.0.1" : host_;
        if (host.empty()) host = "0.0.0.0";
        if (inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            host_ = "127.0.0.1";
        }

        if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            closeSocket(server);
            throw std::runtime_error("Unable to bind to " + host + ":" + std::to_string(port_) + ".");
        }
        if (listen(server, 32) != 0) {
            closeSocket(server);
            throw std::runtime_error("Unable to listen on the socket.");
        }
        return server;
    }

    static void closeSocket(Handle socket) {
#ifdef _WIN32
        closesocket(socket);
#else
        close(socket);
#endif
    }

    static void setTimeout(Handle client) {
#ifdef _WIN32
        DWORD timeout = 5000;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
#else
        timeval timeout{5, 0};
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
#endif
    }

    static int receive(Handle client, char* buffer, int size) {
#ifdef _WIN32
        return recv(client, buffer, size, 0);
#else
        return static_cast<int>(recv(client, buffer, static_cast<std::size_t>(size), 0));
#endif
    }

    static void sendAll(Handle client, const std::string& payload) {
        std::size_t sent = 0;
        while (sent < payload.size()) {
#ifdef _WIN32
            const int result = send(client, payload.c_str() + sent,
                                    static_cast<int>(payload.size() - sent), 0);
#else
            const int result = static_cast<int>(send(client, payload.c_str() + sent,
                                                     payload.size() - sent, 0));
#endif
            if (result <= 0) return;
            sent += static_cast<std::size_t>(result);
        }
    }

    void handleClient(Handle client) {
        std::string data;
        char buffer[4096];
        std::size_t headerEnd = std::string::npos;

        while ((headerEnd = data.find("\r\n\r\n")) == std::string::npos) {
            const int received = receive(client, buffer, static_cast<int>(sizeof(buffer)));
            if (received <= 0) return;
            data.append(buffer, static_cast<std::size_t>(received));
            if (data.size() > 1048576) break;
        }
        if (headerEnd == std::string::npos) return;

        const std::string head = data.substr(0, headerEnd);
        std::string body = data.substr(headerEnd + 4);

        std::istringstream lines(head);
        std::string requestLine;
        std::getline(lines, requestLine);
        if (!requestLine.empty() && requestLine.back() == '\r') requestLine.pop_back();

        std::istringstream parts(requestLine);
        std::string method;
        std::string target;
        std::string protocol;
        parts >> method >> target >> protocol;
        if (target.empty()) target = "/";

        std::map<std::string, std::string> headers;
        std::string headerLine;
        while (std::getline(lines, headerLine)) {
            if (!headerLine.empty() && headerLine.back() == '\r') headerLine.pop_back();
            if (headerLine.empty()) continue;
            const auto colon = headerLine.find(':');
            if (colon == std::string::npos) continue;
            headers[Support::Str::trim(headerLine.substr(0, colon))] =
                Support::Str::trim(headerLine.substr(colon + 1));
        }

        const std::string contentLength = headers.count("Content-Length") ? headers["Content-Length"] : "0";
        const std::size_t expected = static_cast<std::size_t>(std::atoll(contentLength.c_str()));
        while (body.size() < expected) {
            const int received = receive(client, buffer, static_cast<int>(sizeof(buffer)));
            if (received <= 0) break;
            body.append(buffer, static_cast<std::size_t>(received));
        }
        if (body.size() > expected) body.resize(expected);

        Request request = Request::fromHttp(method, target, headers, body);
        Response response = staticFile(request.path(), method);
        if (response.status == 0) response = app_.handle(request);
        else request.setHeaders(headers);
        response.headers["Connection"] = "close";
        sendAll(client, response.serialize());
        app_.terminate(request, response);

        log(method, target, response.status);
    }

    Response staticFile(const std::string& path, const std::string& method) {
        if (method != "GET" && method != "HEAD") return Response(0);
        if (path == "/" || path.find("..") != std::string::npos) return Response(0);

        const auto dot = path.find_last_of('.');
        if (dot == std::string::npos) return Response(0);
        const std::string extension = Support::Str::lower(path.substr(dot + 1));

        static const std::map<std::string, std::string> types = {
            {"css", "text/css; charset=UTF-8"},
            {"js", "application/javascript"},
            {"json", "application/json"},
            {"svg", "image/svg+xml"},
            {"png", "image/png"},
            {"jpg", "image/jpeg"},
            {"jpeg", "image/jpeg"},
            {"gif", "image/gif"},
            {"ico", "image/x-icon"},
            {"txt", "text/plain; charset=UTF-8"},
            {"html", "text/html; charset=UTF-8"},
            {"woff2", "font/woff2"},
        };
        auto type = types.find(extension);
        if (type == types.end()) return Response(0);

        const std::string file = app_.basePath("public" + path);
        std::ifstream stream(file, std::ios::binary);
        if (!stream) return Response(0);

        std::ostringstream buffer;
        buffer << stream.rdbuf();
        Response response(buffer.str(), 200);
        response.headers["Content-Type"] = type->second;
        response.headers["Cache-Control"] = "no-cache";
        return response;
    }

    static void log(const std::string& method, const std::string& target, int status) {
        std::time_t now = std::time(nullptr);
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        char stamp[32];
        std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &local);
        std::cout << "[" << stamp << "] [" << status << "]: " << method << " " << target << std::endl;
    }

    std::string host_;
    int port_;
    Application& app_;
};

}
