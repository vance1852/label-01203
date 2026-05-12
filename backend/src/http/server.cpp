#include "http/server.h"
#include <iostream>
#include <sstream>
#include <cstring>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#define CLOSE_SOCKET closesocket
#define SOCKET_ERROR_CODE WSAGetLastError()
typedef int socklen_t;
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#define CLOSE_SOCKET close
#define SOCKET_ERROR_CODE errno
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
#endif

namespace http {

Server::Server() {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
}

Server::~Server() {
    stop();
#ifdef _WIN32
    WSACleanup();
#endif
}

void Server::Get(const std::string& pattern, Handler handler) {
    Route route;
    route.method = "GET";
    route.pattern_str = pattern;
    if (pattern.find('(') != std::string::npos) {
        route.pattern = std::regex(pattern);
    }
    route.handler = handler;
    routes_.push_back(route);
}

void Server::Post(const std::string& pattern, Handler handler) {
    Route route;
    route.method = "POST";
    route.pattern_str = pattern;
    if (pattern.find('(') != std::string::npos) {
        route.pattern = std::regex(pattern);
    }
    route.handler = handler;
    routes_.push_back(route);
}

void Server::Options(const std::string& pattern, Handler handler) {
    Route route;
    route.method = "OPTIONS";
    route.pattern_str = pattern;
    route.pattern = std::regex(pattern);
    route.handler = handler;
    routes_.push_back(route);
}

void Server::set_default_headers(const std::map<std::string, std::string>& headers) {
    default_headers_ = headers;
}

void Server::set_logger(Logger logger) {
    logger_ = logger;
}

void Server::set_exception_handler(ExceptionHandler handler) {
    exception_handler_ = handler;
}

void Server::set_error_handler(ErrorHandler handler) {
    error_handler_ = handler;
}

std::string Response::build() const {
    std::ostringstream oss;
    oss << "HTTP/1.1 " << status << " ";
    
    switch (status) {
        case 200: oss << "OK"; break;
        case 204: oss << "No Content"; break;
        case 400: oss << "Bad Request"; break;
        case 404: oss << "Not Found"; break;
        case 500: oss << "Internal Server Error"; break;
        default: oss << "Unknown"; break;
    }
    oss << "\r\n";
    
    bool has_content_length = false;
    for (const auto& [key, value] : headers) {
        oss << key << ": " << value << "\r\n";
        if (key == "Content-Length") {
            has_content_length = true;
        }
    }
    
    if (!has_content_length) {
        oss << "Content-Length: " << body.size() << "\r\n";
    }
    
    oss << "\r\n";
    oss << body;
    
    return oss.str();
}

void Server::parse_query_string(const std::string& query, std::map<std::string, std::string>& params) {
    std::istringstream iss(query);
    std::string pair;
    while (std::getline(iss, pair, '&')) {
        size_t eq = pair.find('=');
        if (eq != std::string::npos) {
            params[pair.substr(0, eq)] = pair.substr(eq + 1);
        }
    }
}

Request Server::parse_request(const std::string& raw) {
    Request req;
    std::istringstream iss(raw);
    std::string line;
    
    // Parse request line
    if (std::getline(iss, line)) {
        // Remove \r if present
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        
        std::istringstream line_stream(line);
        std::string version;
        line_stream >> req.method >> req.path >> version;
        
        // Parse query string
        size_t query_pos = req.path.find('?');
        if (query_pos != std::string::npos) {
            req.query_string = req.path.substr(query_pos + 1);
            req.path = req.path.substr(0, query_pos);
            parse_query_string(req.query_string, req.params);
        }
    }
    
    // Parse headers
    while (std::getline(iss, line) && line != "\r" && !line.empty()) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = line.substr(0, colon);
            std::string value = line.substr(colon + 1);
            // Trim leading space
            if (!value.empty() && value[0] == ' ') {
                value = value.substr(1);
            }
            req.headers[key] = value;
        }
    }
    
    // Parse body (remaining content)
    std::ostringstream body_stream;
    body_stream << iss.rdbuf();
    req.body = body_stream.str();
    
    return req;
}

bool Server::match_route(const Request& req, Route& matched_route) {
    for (auto& route : routes_) {
        if (route.method != req.method) continue;
        
        if (route.pattern_str.find('(') != std::string::npos) {
            // Regex pattern
            std::smatch matches;
            if (std::regex_match(req.path, matches, route.pattern)) {
                matched_route = route;
                matched_route.handler = [&route, matches](const Request& r, Response& res) mutable {
                    Request req_copy = r;
                    req_copy.matches = matches;
                    route.handler(req_copy, res);
                };
                return true;
            }
        } else if (route.pattern_str == ".*") {
            matched_route = route;
            return true;
        } else if (route.pattern_str == req.path) {
            matched_route = route;
            return true;
        }
    }
    return false;
}

void Server::handle_client(int client_socket) {
    char buffer[8192] = {0};
    int bytes_read = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
    
    if (bytes_read <= 0) {
        CLOSE_SOCKET(client_socket);
        return;
    }
    
    Request req = parse_request(std::string(buffer, bytes_read));
    Response res;
    
    // Add default headers
    for (const auto& [key, value] : default_headers_) {
        res.headers[key] = value;
    }
    
    Route matched_route;
    bool found = match_route(req, matched_route);
    
    if (found) {
        try {
            matched_route.handler(req, res);
        } catch (...) {
            if (exception_handler_) {
                exception_handler_(req, res, std::current_exception());
            } else {
                res.status = 500;
                res.set_content("{\"code\":500,\"message\":\"Internal Server Error\"}", "application/json");
            }
        }
    } else {
        res.status = 404;
        if (error_handler_) {
            error_handler_(req, res);
        } else {
            res.set_content("{\"code\":404,\"message\":\"Not Found\"}", "application/json");
        }
    }
    
    if (logger_) {
        logger_(req, res);
    }
    
    std::string response_str = res.build();
    send(client_socket, response_str.c_str(), static_cast<int>(response_str.size()), 0);
    CLOSE_SOCKET(client_socket);
}

bool Server::listen(const char* host, int port) {
    server_socket_ = static_cast<int>(socket(AF_INET, SOCK_STREAM, 0));
    if (server_socket_ == INVALID_SOCKET) {
        std::cerr << "Failed to create socket" << std::endl;
        return false;
    }
    
    int opt = 1;
#ifdef _WIN32
    setsockopt(server_socket_, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
#else
    setsockopt(server_socket_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif
    
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    
    if (strcmp(host, "0.0.0.0") == 0) {
        server_addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        inet_pton(AF_INET, host, &server_addr.sin_addr);
    }
    
    if (bind(server_socket_, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        std::cerr << "Failed to bind to " << host << ":" << port << std::endl;
        CLOSE_SOCKET(server_socket_);
        return false;
    }
    
    if (::listen(server_socket_, 10) == SOCKET_ERROR) {
        std::cerr << "Failed to listen" << std::endl;
        CLOSE_SOCKET(server_socket_);
        return false;
    }
    
    running_ = true;
    
    while (running_) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_socket = static_cast<int>(accept(server_socket_, (struct sockaddr*)&client_addr, &client_len));
        
        if (client_socket == INVALID_SOCKET) {
            if (running_) {
                std::cerr << "Failed to accept connection" << std::endl;
            }
            continue;
        }
        
        std::thread(&Server::handle_client, this, client_socket).detach();
    }
    
    return true;
}

void Server::stop() {
    running_ = false;
    if (server_socket_ != -1) {
        CLOSE_SOCKET(server_socket_);
        server_socket_ = -1;
    }
}

} // namespace http
