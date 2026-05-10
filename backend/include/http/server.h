#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>
#include <regex>
#include <memory>

namespace http {

struct Request {
    std::string method;
    std::string path;
    std::string query_string;
    std::map<std::string, std::string> headers;
    std::map<std::string, std::string> params;
    std::string body;
    std::smatch matches;
    
    bool has_param(const std::string& key) const {
        return params.find(key) != params.end();
    }
    
    std::string get_param_value(const std::string& key) const {
        auto it = params.find(key);
        return it != params.end() ? it->second : "";
    }
};

struct Response {
    int status = 200;
    std::map<std::string, std::string> headers;
    std::string body;
    
    void set_content(const std::string& content, const std::string& content_type) {
        body = content;
        headers["Content-Type"] = content_type;
        headers["Content-Length"] = std::to_string(content.size());
    }
    
    std::string build() const;
};

using Handler = std::function<void(const Request&, Response&)>;
using ExceptionHandler = std::function<void(const Request&, Response&, std::exception_ptr)>;
using ErrorHandler = std::function<void(const Request&, Response&)>;
using Logger = std::function<void(const Request&, const Response&)>;

struct Route {
    std::string method;
    std::regex pattern;
    std::string pattern_str;
    Handler handler;
};

class Server {
public:
    Server();
    ~Server();
    
    void Get(const std::string& pattern, Handler handler);
    void Post(const std::string& pattern, Handler handler);
    void Options(const std::string& pattern, Handler handler);
    
    void set_default_headers(const std::map<std::string, std::string>& headers);
    void set_logger(Logger logger);
    void set_exception_handler(ExceptionHandler handler);
    void set_error_handler(ErrorHandler handler);
    
    bool listen(const char* host, int port);
    void stop();

private:
    void handle_client(int client_socket);
    Request parse_request(const std::string& raw);
    bool match_route(const Request& req, Route& matched_route);
    void parse_query_string(const std::string& query, std::map<std::string, std::string>& params);
    
    std::vector<Route> routes_;
    std::map<std::string, std::string> default_headers_;
    Logger logger_;
    ExceptionHandler exception_handler_;
    ErrorHandler error_handler_;
    
    int server_socket_ = -1;
    bool running_ = false;
};

} // namespace http
