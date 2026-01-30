#include "middleware/exception_handler.h"
#include "common/exceptions.h"
#include "utils/response.h"
#include <iostream>

namespace sysmon {

void ExceptionHandler::wrap(const http::Request& req, http::Response& res,
                            std::function<void()> handler) {
    try {
        handler();
    } catch (const ValidationException& e) {
        Response::error(res, 400, e.what());
    } catch (const NotFoundException& e) {
        Response::error(res, 404, e.what());
    } catch (const SystemException& e) {
        Response::error(res, 500, e.what());
    } catch (const AppException& e) {
        Response::error(res, e.code(), e.what());
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] Unhandled exception: " << e.what() << std::endl;
        Response::error(res, 500, "Internal server error");
    } catch (...) {
        std::cerr << "[ERROR] Unknown exception occurred" << std::endl;
        Response::error(res, 500, "Internal server error");
    }
}

void ExceptionHandler::setupGlobalHandler(http::Server& server) {
    server.set_exception_handler([](const http::Request& req, http::Response& res, 
                                    std::exception_ptr ep) {
        try {
            if (ep) {
                std::rethrow_exception(ep);
            }
        } catch (const ValidationException& e) {
            Response::error(res, 400, e.what());
        } catch (const NotFoundException& e) {
            Response::error(res, 404, e.what());
        } catch (const AppException& e) {
            Response::error(res, e.code(), e.what());
        } catch (const std::exception& e) {
            std::cerr << "[ERROR] Global handler caught: " << e.what() << std::endl;
            Response::error(res, 500, "Internal server error");
        } catch (...) {
            Response::error(res, 500, "Internal server error");
        }
    });

    server.set_error_handler([](const http::Request& req, http::Response& res) {
        json::Value response = {
            {"code", res.status},
            {"message", res.status == 404 ? "Not found" : "Error"},
            {"data", nullptr}
        };
        res.set_content(response.dump(), "application/json");
    });
}

} // namespace sysmon
