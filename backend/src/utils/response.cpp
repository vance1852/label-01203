#include "utils/response.h"

namespace sysmon {

void Response::success(http::Response& res, const json::Value& data) {
    json::Value response = {
        {"code", 200},
        {"message", "success"},
        {"data", data}
    };
    res.set_content(response.dump(), "application/json");
    res.status = 200;
}

void Response::success(http::Response& res, const std::string& message) {
    json::Value response = {
        {"code", 200},
        {"message", message},
        {"data", nullptr}
    };
    res.set_content(response.dump(), "application/json");
    res.status = 200;
}

void Response::error(http::Response& res, int code, const std::string& message) {
    json::Value response = {
        {"code", code},
        {"message", message},
        {"data", nullptr}
    };
    res.set_content(response.dump(), "application/json");
    res.status = code;
}

} // namespace sysmon
