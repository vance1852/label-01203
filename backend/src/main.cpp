#include "server.h"
#include <iostream>
#include <cstdlib>
#include <csignal>

std::unique_ptr<sysmon::Server> g_server;

void signalHandler(int signum) {
    std::cout << "\nShutting down server..." << std::endl;
    exit(0);
}

int main(int argc, char* argv[]) {
    // Setup signal handlers
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    // Parse command line arguments
    std::string host = "0.0.0.0";
    int port = 8080;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "-p" || arg == "--port") && i + 1 < argc) {
            try {
                port = std::stoi(argv[++i]);
                if (port <= 0 || port > 65535) {
                    std::cerr << "Error: Port must be between 1 and 65535" << std::endl;
                    return 1;
                }
            } catch (...) {
                std::cerr << "Error: Invalid port number" << std::endl;
                return 1;
            }
        } else if ((arg == "-h" || arg == "--host") && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--help") {
            std::cout << "Usage: " << argv[0] << " [options]" << std::endl;
            std::cout << "Options:" << std::endl;
            std::cout << "  -h, --host <host>  Host to bind (default: 0.0.0.0)" << std::endl;
            std::cout << "  -p, --port <port>  Port to listen on (default: 8080)" << std::endl;
            std::cout << "  --help             Show this help message" << std::endl;
            return 0;
        }
    }
    
    // Environment variable overrides
    if (const char* env_port = std::getenv("PORT")) {
        try {
            port = std::stoi(env_port);
        } catch (...) {
            std::cerr << "Warning: Invalid PORT environment variable, using default" << std::endl;
        }
    }
    
    if (const char* env_host = std::getenv("HOST")) {
        host = env_host;
    }
    
    try {
        sysmon::Server server(host, port);
        server.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
