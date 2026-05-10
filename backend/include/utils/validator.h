#pragma once

#include <string>
#include <optional>
#include "common/exceptions.h"

namespace sysmon {

class Validator {
public:
    static int validatePid(const std::string& pid_str) {
        if (pid_str.empty()) {
            throw ValidationException("pid parameter is required");
        }
        
        try {
            int pid = std::stoi(pid_str);
            if (pid <= 0) {
                throw ValidationException("pid must be a positive integer");
            }
            return pid;
        } catch (const std::invalid_argument&) {
            throw ValidationException("pid must be a valid integer");
        } catch (const std::out_of_range&) {
            throw ValidationException("pid value out of range");
        }
    }

    static int validateLimit(const std::string& limit_str, int default_val = 100, int max_val = 1000) {
        if (limit_str.empty()) {
            return default_val;
        }
        
        try {
            int limit = std::stoi(limit_str);
            if (limit <= 0) {
                throw ValidationException("limit must be a positive integer");
            }
            if (limit > max_val) {
                throw ValidationException("limit cannot exceed " + std::to_string(max_val));
            }
            return limit;
        } catch (const std::invalid_argument&) {
            throw ValidationException("limit must be a valid integer");
        } catch (const std::out_of_range&) {
            throw ValidationException("limit value out of range");
        }
    }

    static std::string validateSortBy(const std::string& sort_str, 
                                       const std::vector<std::string>& allowed) {
        if (sort_str.empty()) {
            return allowed.empty() ? "" : allowed[0];
        }
        
        for (const auto& s : allowed) {
            if (s == sort_str) return sort_str;
        }
        
        throw ValidationException("sort_by must be one of: " + 
            [&]() {
                std::string result;
                for (size_t i = 0; i < allowed.size(); ++i) {
                    if (i > 0) result += ", ";
                    result += allowed[i];
                }
                return result;
            }());
    }
};

} // namespace sysmon
