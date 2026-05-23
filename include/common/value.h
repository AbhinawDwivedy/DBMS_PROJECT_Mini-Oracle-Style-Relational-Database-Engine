#pragma once

#include "common/types.h"
#include <string>
#include <variant>
#include <cstring>
#include <stdexcept>

namespace minidb {

/**
 * @brief Value class for storing typed data
 * 
 * A polymorphic value type that can hold any SQL data type.
 * Used throughout the system for tuples, predicates, and constants.
 */
class Value {
public:
    using ValueData = std::variant<
        std::monostate,  // NULL
        int32_t,         // INTEGER
        int64_t,         // BIGINT
        float,           // FLOAT
        double,          // DOUBLE
        bool,            // BOOLEAN
        std::string      // CHAR/VARCHAR
    >;
    
    // Default constructor (NULL value)
    Value() : type_(DataType::INVALID), data_(std::monostate{}) {}
    
    // Type-specific constructors
    explicit Value(int32_t val) : type_(DataType::INTEGER), data_(val) {}
    explicit Value(int64_t val) : type_(DataType::BIGINT), data_(val) {}
    explicit Value(float val) : type_(DataType::FLOAT), data_(val) {}
    explicit Value(double val) : type_(DataType::DOUBLE), data_(val) {}
    explicit Value(bool val) : type_(DataType::BOOLEAN), data_(val) {}
    explicit Value(const std::string& val) : type_(DataType::VARCHAR), data_(val) {}
    explicit Value(const char* val) : type_(DataType::VARCHAR), data_(std::string(val)) {}
    
    // Type and null checks
    DataType GetType() const { return type_; }
    bool IsNull() const { return std::holds_alternative<std::monostate>(data_); }
    
    // ========================================================================
    // Value Getters
    // ========================================================================
    
    int32_t GetInteger() const {
        if (auto* val = std::get_if<int32_t>(&data_)) return *val;
        throw std::runtime_error("Value is not INTEGER");
    }
    
    int64_t GetBigInt() const {
        if (auto* val = std::get_if<int64_t>(&data_)) return *val;
        throw std::runtime_error("Value is not BIGINT");
    }
    
    float GetFloat() const {
        if (auto* val = std::get_if<float>(&data_)) return *val;
        throw std::runtime_error("Value is not FLOAT");
    }
    
    double GetDouble() const {
        if (auto* val = std::get_if<double>(&data_)) return *val;
        throw std::runtime_error("Value is not DOUBLE");
    }
    
    bool GetBoolean() const {
        if (auto* val = std::get_if<bool>(&data_)) return *val;
        throw std::runtime_error("Value is not BOOLEAN");
    }

    bool IsTrue() const {
        return GetBoolean();
    }
    
    const std::string& GetString() const {
        if (auto* val = std::get_if<std::string>(&data_)) return *val;
        throw std::runtime_error("Value is not VARCHAR");
    }
    
    // ========================================================================
    // Comparison Operations
    // ========================================================================
    
    bool operator==(const Value& other) const {
        if (IsNull() || other.IsNull()) return false;
        return data_ == other.data_;
    }
    
    bool operator!=(const Value& other) const {
        return !(*this == other);
    }
    
    bool operator<(const Value& other) const {
        if (IsNull() || other.IsNull()) return false;
        return data_ < other.data_;
    }
    
    bool operator<=(const Value& other) const {
        return *this < other || *this == other;
    }
    
    bool operator>(const Value& other) const {
        return !(*this <= other);
    }
    
    bool operator>=(const Value& other) const {
        return !(*this < other);
    }
    
    // Compare using operator
    bool Compare(const Value& other, ComparisonOp op) const {
        switch (op) {
            case ComparisonOp::EQUAL: return *this == other;
            case ComparisonOp::NOT_EQUAL: return *this != other;
            case ComparisonOp::LESS_THAN: return *this < other;
            case ComparisonOp::LESS_THAN_OR_EQUAL: return *this <= other;
            case ComparisonOp::GREATER_THAN: return *this > other;
            case ComparisonOp::GREATER_THAN_OR_EQUAL: return *this >= other;
            case ComparisonOp::IS_NULL: return IsNull();
            case ComparisonOp::IS_NOT_NULL: return !IsNull();
            case ComparisonOp::LIKE: {
                if (IsNull() || other.IsNull()) return false;
                try {
                    std::string text = GetString();
                    std::string pattern = other.GetString();
                    
                    // Simple LIKE implementation
                    // 'text%' -> prefix match
                    // '%text' -> suffix match
                    // '%text%' -> contains
                    
                    if (pattern.size() >= 2 && pattern.front() == '%' && pattern.back() == '%') {
                        std::string sub = pattern.substr(1, pattern.size() - 2);
                        return text.find(sub) != std::string::npos;
                    }
                    else if (pattern.size() >= 1 && pattern.front() == '%') {
                        std::string suffix = pattern.substr(1);
                        if (text.size() < suffix.size()) return false;
                        return text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
                    }
                    else if (pattern.size() >= 1 && pattern.back() == '%') {
                        std::string prefix = pattern.substr(0, pattern.size() - 1);
                        if (text.size() < prefix.size()) return false;
                        return text.compare(0, prefix.size(), prefix) == 0;
                    }
                    else {
                        return text == pattern;
                    }
                } catch (...) {
                    return false;
                }
            }
            default: return false;
        }
    }
    
    // ========================================================================
    // Serialization
    // ========================================================================
    
    // Serialize value to bytes
    size_t SerializeTo(char* dest) const {
        if (IsNull()) {
            *dest = 1;  // NULL marker
            return 1;
        }
        
        *dest = 0;  // Not NULL
        char* ptr = dest + 1;
        
        switch (type_) {
            case DataType::INTEGER: {
                int32_t val = GetInteger();
                memcpy(ptr, &val, sizeof(val));
                return 1 + sizeof(val);
            }
            case DataType::BIGINT: {
                int64_t val = GetBigInt();
                memcpy(ptr, &val, sizeof(val));
                return 1 + sizeof(val);
            }
            case DataType::FLOAT: {
                float val = GetFloat();
                memcpy(ptr, &val, sizeof(val));
                return 1 + sizeof(val);
            }
            case DataType::DOUBLE: {
                double val = GetDouble();
                memcpy(ptr, &val, sizeof(val));
                return 1 + sizeof(val);
            }
            case DataType::BOOLEAN: {
                bool val = GetBoolean();
                *ptr = val ? 1 : 0;
                return 1 + 1;
            }
            case DataType::VARCHAR:
            case DataType::CHAR: {
                const std::string& val = GetString();
                uint32_t len = static_cast<uint32_t>(val.size());
                memcpy(ptr, &len, sizeof(len));
                memcpy(ptr + sizeof(len), val.data(), len);
                return 1 + sizeof(len) + len;
            }
            default:
                return 1;
        }
    }
    
    // Deserialize value from bytes
    size_t DeserializeFrom(const char* src, DataType type) {
        type_ = type;
        
        if (*src == 1) {  // NULL marker
            data_ = std::monostate{};
            return 1;
        }
        
        const char* ptr = src + 1;
        
        switch (type) {
            case DataType::INTEGER: {
                int32_t val;
                memcpy(&val, ptr, sizeof(val));
                data_ = val;
                return 1 + sizeof(val);
            }
            case DataType::BIGINT: {
                int64_t val;
                memcpy(&val, ptr, sizeof(val));
                data_ = val;
                return 1 + sizeof(val);
            }
            case DataType::FLOAT: {
                float val;
                memcpy(&val, ptr, sizeof(val));
                data_ = val;
                return 1 + sizeof(val);
            }
            case DataType::DOUBLE: {
                double val;
                memcpy(&val, ptr, sizeof(val));
                data_ = val;
                return 1 + sizeof(val);
            }
            case DataType::BOOLEAN: {
                data_ = (*ptr != 0);
                return 1 + 1;
            }
            case DataType::VARCHAR:
            case DataType::CHAR: {
                uint32_t len;
                memcpy(&len, ptr, sizeof(len));
                data_ = std::string(ptr + sizeof(len), len);
                return 1 + sizeof(len) + len;
            }
            default:
                data_ = std::monostate{};
                return 1;
        }
    }
    
    // Convert to string for debugging/display
    std::string ToString() const {
        if (IsNull()) return "NULL";
        
        switch (type_) {
            case DataType::INTEGER: return std::to_string(GetInteger());
            case DataType::BIGINT: return std::to_string(GetBigInt());
            case DataType::FLOAT: return std::to_string(GetFloat());
            case DataType::DOUBLE: return std::to_string(GetDouble());
            case DataType::BOOLEAN: return GetBoolean() ? "TRUE" : "FALSE";
            case DataType::VARCHAR:
            case DataType::CHAR: return "'" + GetString() + "'";
            default: return "UNKNOWN";
        }
    }

private:
    DataType type_;
    ValueData data_;
};

}  // namespace minidb
