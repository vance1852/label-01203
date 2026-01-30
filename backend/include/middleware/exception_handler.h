#pragma once

#include "http/server.h"
#include <functional>

namespace sysmon {

class ExceptionHandler {
public:
    static void wrap(const http::Request& req, http::Response& res,
                     std::function<void()> handler);
    
    static void setupGlobalHandler(http::Server& server);
};

} // namespace sysmon
