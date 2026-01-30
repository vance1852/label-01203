#pragma once

#include <string>
#include <map>
#include <vector>
#include <variant>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <cstdint>

namespace json {

class Value;

using Object = std::map<std::string, Value>;
using Array = std::vector<Value>;
using Null = std::nullptr_t;

class Value {
public:
    using Variant = std::variant<Null, bool, int64_t, double, std::string, Array, Object>;
    
    Value() : data_(nullptr) {}
    Value(std::nullptr_t) : data_(nullptr) {}
    Value(bool v) : data_(v) {}
    Value(int v) : data_(static_cast<int64_t>(v)) {}
    Value(int64_t v) : data_(v) {}
    Value(uint64_t v) : data_(static_cast<int64_t>(v)) {}
    Value(double v) : data_(v) {}
    Value(const char* v) : data_(std::string(v)) {}
    Value(const std::string& v) : data_(v) {}
    Value(std::string&& v) : data_(std::move(v)) {}
    Value(const Array& v) : data_(v) {}
    Value(Array&& v) : data_(std::move(v)) {}
    Value(const Object& v) : data_(v) {}
    Value(Object&& v) : data_(std::move(v)) {}
    Value(std::initializer_list<std::pair<const std::string, Value>> init) : data_(Object(init)) {}
    
    Value& operator[](const std::string& key) {
        if (!std::holds_alternative<Object>(data_)) {
            data_ = Object();
        }
        return std::get<Object>(data_)[key];
    }
    
    Value& operator[](size_t index) {
        return std::get<Array>(data_)[index];
    }
    
    void push_back(const Value& v) {
        if (!std::holds_alternative<Array>(data_)) {
            data_ = Array();
        }
        std::get<Array>(data_).push_back(v);
    }
    
    std::string dump(int indent = -1) const {
        std::ostringstream oss;
        dump_impl(oss, indent, 0);
        return oss.str();
    }
    
    static Value array() {
        return Value(Array());
    }
    
    static Value object() {
        return Value(Object());
    }

private:
    void dump_impl(std::ostringstream& oss, int indent, int depth) const {
        std::string ind = indent >= 0 ? std::string(depth * indent, ' ') : "";
        std::string ind_inner = indent >= 0 ? std::string((depth + 1) * indent, ' ') : "";
        std::string nl = indent >= 0 ? "\n" : "";
        std::string sep = indent >= 0 ? " " : "";
        
        std::visit([&](auto&& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, Null>) {
                oss << "null";
            } else if constexpr (std::is_same_v<T, bool>) {
                oss << (arg ? "true" : "false");
            } else if constexpr (std::is_same_v<T, int64_t>) {
                oss << arg;
            } else if constexpr (std::is_same_v<T, double>) {
                oss << std::setprecision(6) << arg;
            } else if constexpr (std::is_same_v<T, std::string>) {
                oss << '"';
                for (char c : arg) {
                    switch (c) {
                        case '"': oss << "\\\""; break;
                        case '\\': oss << "\\\\"; break;
                        case '\b': oss << "\\b"; break;
                        case '\f': oss << "\\f"; break;
                        case '\n': oss << "\\n"; break;
                        case '\r': oss << "\\r"; break;
                        case '\t': oss << "\\t"; break;
                        default: oss << c;
                    }
                }
                oss << '"';
            } else if constexpr (std::is_same_v<T, Array>) {
                if (arg.empty()) {
                    oss << "[]";
                } else {
                    oss << "[" << nl;
                    for (size_t i = 0; i < arg.size(); ++i) {
                        oss << ind_inner;
                        arg[i].dump_impl(oss, indent, depth + 1);
                        if (i < arg.size() - 1) oss << ",";
                        oss << nl;
                    }
                    oss << ind << "]";
                }
            } else if constexpr (std::is_same_v<T, Object>) {
                if (arg.empty()) {
                    oss << "{}";
                } else {
                    oss << "{" << nl;
                    size_t i = 0;
                    for (const auto& [key, val] : arg) {
                        oss << ind_inner << '"' << key << "\":" << sep;
                        val.dump_impl(oss, indent, depth + 1);
                        if (i < arg.size() - 1) oss << ",";
                        oss << nl;
                        ++i;
                    }
                    oss << ind << "}";
                }
            }
        }, data_);
    }
    
    Variant data_;
};

} // namespace json
