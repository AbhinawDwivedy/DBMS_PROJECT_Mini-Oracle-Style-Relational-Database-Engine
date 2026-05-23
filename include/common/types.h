#pragma once

#define NOMINMAX
#include <cstdint>
#include <string>
#include <limits>

namespace minidb {

// ============================================================================
// Core Type Definitions
// ============================================================================

// Page identifier - unique identifier for a disk page
using PageID = uint32_t;

// Slot identifier - position within a page
using SlotID = uint16_t;

// Transaction identifier
using TransactionID = uint64_t;

// Log Sequence Number - unique identifier for log records
using LSN = uint64_t;

// Frame identifier - position in buffer pool
using FrameID = uint32_t;

// Table identifier
using TableID = uint32_t;

// Index identifier
using IndexID = uint32_t;

// Column identifier
using ColumnID = uint16_t;

// ============================================================================
// Constants
// ============================================================================

// Page size in bytes (4KB like Oracle)
constexpr size_t PAGE_SIZE = 4096;

// Invalid identifiers
constexpr PageID INVALID_PAGE_ID = std::numeric_limits<PageID>::max();
constexpr SlotID INVALID_SLOT_ID = std::numeric_limits<SlotID>::max();
constexpr TransactionID INVALID_TXN_ID = 0;
constexpr LSN INVALID_LSN = 0;
constexpr FrameID INVALID_FRAME_ID = std::numeric_limits<FrameID>::max();
constexpr TableID INVALID_TABLE_ID = std::numeric_limits<TableID>::max();
constexpr IndexID INVALID_INDEX_ID = std::numeric_limits<IndexID>::max();

// Buffer pool default size (number of pages)
constexpr size_t DEFAULT_BUFFER_POOL_SIZE = 1024;

// B+ Tree order (max keys per node)
constexpr size_t BPLUS_TREE_ORDER = 128;

// ============================================================================
// Data Types for SQL
// ============================================================================

enum class DataType : uint8_t {
    INTEGER = 0,
    BIGINT = 1,
    FLOAT = 2,
    DOUBLE = 3,
    CHAR = 4,      // Fixed-length string
    VARCHAR = 5,   // Variable-length string
    BOOLEAN = 6,
    TIMESTAMP = 7,
    INVALID = 255
};

// Get size of fixed-width types
inline size_t GetTypeSize(DataType type) {
    switch (type) {
        case DataType::INTEGER: return 4;
        case DataType::BIGINT: return 8;
        case DataType::FLOAT: return 4;
        case DataType::DOUBLE: return 8;
        case DataType::BOOLEAN: return 1;
        case DataType::TIMESTAMP: return 8;
        default: return 0;  // Variable-length
    }
}

inline std::string DataTypeToString(DataType type) {
    switch (type) {
        case DataType::INTEGER: return "INTEGER";
        case DataType::BIGINT: return "BIGINT";
        case DataType::FLOAT: return "FLOAT";
        case DataType::DOUBLE: return "DOUBLE";
        case DataType::CHAR: return "CHAR";
        case DataType::VARCHAR: return "VARCHAR";
        case DataType::BOOLEAN: return "BOOLEAN";
        case DataType::TIMESTAMP: return "TIMESTAMP";
        default: return "INVALID";
    }
}

// ============================================================================
// Transaction States
// ============================================================================

enum class TransactionState : uint8_t {
    INVALID = 0,
    GROWING = 1,      // Acquiring locks
    SHRINKING = 2,    // Releasing locks
    COMMITTED = 3,
    ABORTED = 4
};

// ============================================================================
// Comparison Operators for Predicates
// ============================================================================

enum class ComparisonOp : uint8_t {
    EQUAL = 0,
    NOT_EQUAL = 1,
    LESS_THAN = 2,
    LESS_THAN_OR_EQUAL = 3,
    GREATER_THAN = 4,
    GREATER_THAN_OR_EQUAL = 5,
    BETWEEN = 6,
    IN = 7,
    LIKE = 8,
    IS_NULL = 9,
    IS_NOT_NULL = 10
};

inline std::string ComparisonOpToString(ComparisonOp op) {
    switch (op) {
        case ComparisonOp::EQUAL: return "=";
        case ComparisonOp::NOT_EQUAL: return "!=";
        case ComparisonOp::LESS_THAN: return "<";
        case ComparisonOp::LESS_THAN_OR_EQUAL: return "<=";
        case ComparisonOp::GREATER_THAN: return ">";
        case ComparisonOp::GREATER_THAN_OR_EQUAL: return ">=";
        case ComparisonOp::BETWEEN: return "BETWEEN";
        case ComparisonOp::IN: return "IN";
        case ComparisonOp::LIKE: return "LIKE";
        case ComparisonOp::IS_NULL: return "IS NULL";
        case ComparisonOp::IS_NOT_NULL: return "IS NOT NULL";
        default: return "?";
    }
}

}  // namespace minidb
