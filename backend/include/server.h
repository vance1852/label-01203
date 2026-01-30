#pragma once

#include "http/server.h"
#include <string>

namespace sysmon {

class Server {
public:
    Server(const std::string& host = "0.0.0.0", int port = 8080);
    void run();

private:
    void setupRoutes();
    void setupMiddleware();

    http::Server server_;
    std::string host_;
    int port_;
};

} // namespace sysmon
