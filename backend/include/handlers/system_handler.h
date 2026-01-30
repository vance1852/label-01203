#pragma once

#include "http/server.h"

namespace sysmon {

class SystemHandler {
public:
    static void getAll(const http::Request& req, http::Response& res);
};

} // namespace sysmon
