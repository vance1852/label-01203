#pragma once

#include <stdexcept>
#include <string>

namespace sysmon {

class AppException : public std::runtime_error {
public:
    explicit AppException(int code, const std::string& message)
        : std::runtime_error(message), code_(code) {}
    
    int code() const noexcept { return code_; }

private:
    int code_;
};

class ValidationException : public AppException {
public:
    explicit ValidationException(const std::string& message)
        : AppException(400, message) {}
};

class NotFoundException : public AppException {
public:
    explicit NotFoundException(const std::string& message)
        : AppException(404, message) {}
};

class SystemException : public AppException {
public:
    explicit SystemException(const std::string& message)
        : AppException(500, message) {}
};

} // namespace sysmon
