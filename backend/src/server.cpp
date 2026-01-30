#include "server.h"
#include "middleware/exception_handler.h"
#include "handlers/system_handler.h"
#include "json/json.h"
#include <iostream>
#include <chrono>
#include <iomanip>
#include <ctime>

namespace sysmon {

namespace {
    std::string getCurrentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        return oss.str();
    }
    
    std::string getLogLevel(int status) {
        if (status >= 500) return "ERROR";
        if (status >= 400) return "WARN";
        return "INFO";
    }
}

Server::Server(const std::string& host, int port)
    : host_(host), port_(port) {
    setupMiddleware();
    setupRoutes();
}

void Server::setupMiddleware() {
    // Global exception handler
    ExceptionHandler::setupGlobalHandler(server_);
    
    // CORS headers
    server_.set_default_headers({
        {"Access-Control-Allow-Origin", "*"},
        {"Access-Control-Allow-Methods", "GET, POST, OPTIONS"},
        {"Access-Control-Allow-Headers", "Content-Type"}
    });
    
    // Request logging with level and timestamp
    server_.set_logger([](const http::Request& req, const http::Response& res) {
        std::cout << "[" << getCurrentTimestamp() << "] "
                  << "[" << getLogLevel(res.status) << "] "
                  << req.method << " " << req.path 
                  << " -> " << res.status << std::endl;
    });
}

void Server::setupRoutes() {
    // Health check
    server_.Get("/api/health", [](const http::Request& req, http::Response& res) {
        json::Value data = {
            {"status", "healthy"},
            {"version", "1.0.0"}
        };
        json::Value response = {
            {"code", 200},
            {"message", "success"},
            {"data", data}
        };
        res.set_content(response.dump(), "application/json");
    });
    
    // System info endpoint (all-in-one)
    server_.Get("/api/system", SystemHandler::getAll);
    
    // OPTIONS for CORS preflight
    server_.Options(".*", [](const http::Request& req, http::Response& res) {
        res.status = 204;
    });
}

void Server::run() {
    std::cout << "==================================" << std::endl;
    std::cout << "  System Monitor API Server" << std::endl;
    std::cout << "  Running on http://" << host_ << ":" << port_ << std::endl;
    std::cout << "==================================" << std::endl;
    std::cout << "Endpoints:" << std::endl;
    std::cout << "  GET /api/health  - Health check" << std::endl;
    std::cout << "  GET /api/system  - All system info" << std::endl;
    std::cout << "==================================" << std::endl;
    
    if (!server_.listen(host_.c_str(), port_)) {
        std::cerr << "Failed to start server on " << host_ << ":" << port_ << std::endl;
    }
}

} // namespace sysmon
