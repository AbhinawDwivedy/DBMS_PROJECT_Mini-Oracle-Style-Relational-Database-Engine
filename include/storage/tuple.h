#pragma once

#include "common/types.h"
#include "common/rid.h"
#include "common/value.h"
#include "catalog/schema.h"
#include <vector>
#include <string>

namespace minidb {

/**
 * @brief Tuple class representing a row of data
 * 
 * A tuple contains values according to a schema.
 * Supports serialization for disk storage.
 */
class Tuple {
public:
    Tuple() = default;
    
    // Construct with values
    explicit Tuple(std::vector<Value> values) : values_(std::move(values)) {}
    
    // Construct from serialized data
    Tuple(const char* data, const Schema& schema);
    
    // ========================================================================
    // Value Access
    // ========================================================================
    
    // Get value at column index
    const Value& GetValue(ColumnID col_idx) const { return values_[col_idx]; }
    Value& GetValue(ColumnID col_idx) { return values_[col_idx]; }
    
    // Set value at column index
    void SetValue(ColumnID col_idx, const Value& value) { values_[col_idx] = value; }
    
    // Get all values
    const std::vector<Value>& GetValues() const { return values_; }
    std::vector<Value>& GetValues() { return values_; }
    
    // Number of columns
    size_t GetColumnCount() const { return values_.size(); }
    
    // ========================================================================
    // RID Management
    // ========================================================================
    
    RID GetRID() const { return rid_; }
    void SetRID(const RID& rid) { rid_ = rid; }
    
    // ========================================================================
    // Serialization
    // ========================================================================
    
    // Serialize tuple to bytes
    void SerializeTo(char* dest, const Schema& schema) const;
    
    // Deserialize tuple from bytes
    void DeserializeFrom(const char* src, const Schema& schema);
    
    // Get serialized size
    size_t GetSerializedSize(const Schema& schema) const;
    
    // ========================================================================
    // Utility
    // ========================================================================
    
    std::string ToString(const Schema& schema) const;
    
    bool operator==(const Tuple& other) const {
        return values_ == other.values_;
    }

private:
    std::vector<Value> values_;
    RID rid_;
};

}  // namespace minidb
