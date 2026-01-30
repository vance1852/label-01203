#pragma once

#include "json/json.h"
#include "http/server.h"

namespace sysmon {

class Response {
public:
    static void success(http::Response& res, const json::Value& data);
    static void success(http::Response& res, const std::string& message);
    static void error(http::Response& res, int code, const std::string& message);
};

} // namespace sysmon
