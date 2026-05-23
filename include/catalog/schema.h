#pragma once

#include "common/types.h"
#include <string>
#include <vector>

namespace minidb {

/**
 * @brief Column definition in a schema
 */
struct Column {
    std::string name;
    DataType type;
    uint32_t length;     // For VARCHAR/CHAR
    bool nullable;
    bool primary_key;
    
    Column() : type(DataType::INVALID), length(0), nullable(true), primary_key(false) {}
    
    Column(std::string name, DataType type, uint32_t length = 0, bool nullable = true, bool primary_key = false)
        : name(std::move(name)), type(type), length(length), nullable(nullable), primary_key(primary_key) {}
    
    // Get fixed size for this column (0 for variable-length)
    size_t GetFixedSize() const {
        if (type == DataType::VARCHAR || type == DataType::CHAR) {
            return 0;  // Variable length
        }
        return GetTypeSize(type);
    }
    
    bool operator==(const Column& other) const {
        return name == other.name && type == other.type && 
               length == other.length && nullable == other.nullable;
    }
};

/**
 * @brief Schema definition for a table
 */
class Schema {
public:
    Schema() = default;
    
    explicit Schema(std::vector<Column> columns) 
        : columns_(std::move(columns)) {
        BuildOffsets();
    }
    
    // ========================================================================
    // Column Access
    // ========================================================================
    
    const Column& GetColumn(ColumnID idx) const { return columns_[idx]; }
    
    ColumnID GetColumnCount() const { 
        return static_cast<ColumnID>(columns_.size()); 
    }
    
    const std::vector<Column>& GetColumns() const { return columns_; }
    
    // Find column by name (-1 if not found)
    int GetColumnIndex(const std::string& name) const {
        for (size_t i = 0; i < columns_.size(); ++i) {
            if (columns_[i].name == name) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
    
    // ========================================================================
    // Schema Manipulation
    // ========================================================================
    
    void AddColumn(const Column& column) {
        columns_.push_back(column);
        BuildOffsets();
    }
    
    // ========================================================================
    // Size Estimation
    // ========================================================================
    
    // Get fixed portion size (for all fixed-width columns)
    size_t GetFixedPartSize() const { return fixed_part_size_; }
    
    // Check if schema has variable-length columns
    bool HasVariableLengthColumns() const { return has_variable_length_; }
    
    // ========================================================================
    // Serialization
    // ========================================================================
    
    std::string ToString() const;
    
    bool operator==(const Schema& other) const {
        return columns_ == other.columns_;
    }

private:
    std::vector<Column> columns_;
    std::vector<size_t> offsets_;  // Offset for each column in fixed part
    size_t fixed_part_size_ = 0;
    bool has_variable_length_ = false;
    
    void BuildOffsets() {
        offsets_.clear();
        fixed_part_size_ = 0;
        has_variable_length_ = false;
        
        for (const auto& col : columns_) {
            offsets_.push_back(fixed_part_size_);
            size_t col_size = col.GetFixedSize();
            if (col_size == 0) {
                has_variable_length_ = true;
                // Variable length: store offset pointer
                fixed_part_size_ += sizeof(uint32_t);
            } else {
                fixed_part_size_ += col_size;
            }
        }
    }
};

}  // namespace minidb
