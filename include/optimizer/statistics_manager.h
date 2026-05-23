#pragma once

#include "common/types.h"
#include "common/value.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>

namespace minidb {

// ============================================================================
// Histogram for Cardinality Estimation
// ============================================================================

/**
 * @brief Equi-depth histogram bucket
 */
struct HistogramBucket {
    Value lower_bound;
    Value upper_bound;
    uint64_t count;       // Number of values in bucket
    uint64_t distinct;    // Number of distinct values
};

/**
 * @brief Histogram for a column
 * 
 * Used for selectivity estimation in the cost model.
 */
class Histogram {
public:
    Histogram() = default;
    
    void AddBucket(const HistogramBucket& bucket);
    
    /**
     * Estimate selectivity for equality predicate
     */
    double EstimateEqualitySelectivity(const Value& value) const;
    
    /**
     * Estimate selectivity for range predicate
     */
    double EstimateRangeSelectivity(const Value& low, const Value& high) const;
    
    /**
     * Get number of buckets
     */
    size_t GetNumBuckets() const { return buckets_.size(); }
    
    const std::vector<HistogramBucket>& GetBuckets() const { return buckets_; }

private:
    std::vector<HistogramBucket> buckets_;
    
    int FindBucket(const Value& value) const;
};

// ============================================================================
// Column Statistics
// ============================================================================

/**
 * @brief Statistics for a single column
 */
struct ColumnStats {
    std::string column_name;
    uint64_t null_count = 0;
    uint64_t distinct_count = 1;  // NDV (Number of Distinct Values)
    Value min_value;
    Value max_value;
    Histogram histogram;
    
    /**
     * Estimate selectivity for equality predicate
     * Default: 1 / NDV
     */
    double EstimateEqualitySelectivity(const Value& value) const {
        if (distinct_count == 0) return 1.0;
        
        // Use histogram if available
        if (histogram.GetNumBuckets() > 0) {
            return histogram.EstimateEqualitySelectivity(value);
        }
        
        // Default: uniform distribution assumption
        return 1.0 / static_cast<double>(distinct_count);
    }
    
    /**
     * Estimate selectivity for range predicate
     */
    double EstimateRangeSelectivity(ComparisonOp op, const Value& value) const;
};

// ============================================================================
// Table Statistics
// ============================================================================

/**
 * @brief Statistics for a table
 */
struct TableStats {
    TableID table_id;
    std::string table_name;
    uint64_t row_count = 0;
    PageID page_count = 0;
    
    // Column statistics
    std::unordered_map<std::string, ColumnStats> column_stats;
    
    ColumnStats* GetColumnStats(const std::string& column_name) {
        auto it = column_stats.find(column_name);
        return it != column_stats.end() ? &it->second : nullptr;
    }
    
    const ColumnStats* GetColumnStats(const std::string& column_name) const {
        auto it = column_stats.find(column_name);
        return it != column_stats.end() ? &it->second : nullptr;
    }
};

// ============================================================================
// Index Statistics  
// ============================================================================

/**
 * @brief Statistics for an index
 */
struct IndexStats {
    IndexID index_id;
    std::string index_name;
    std::string table_name;
    std::vector<std::string> columns;
    
    uint32_t height = 1;          // B+ Tree height
    PageID leaf_pages = 0;        // Number of leaf pages
    uint64_t num_entries = 0;     // Number of index entries
    double avg_fanout = 100.0;    // Average children per internal node
    
    /**
     * Estimate cost to lookup a single key
     * = Height of tree (number of page reads)
     */
    double EstimatePointLookupCost() const {
        return static_cast<double>(height);
    }
    
    /**
     * Estimate cost for range scan
     * = Height + fraction of leaf pages
     */
    double EstimateRangeScanCost(double selectivity) const {
        return height + selectivity * leaf_pages;
    }
};

// ============================================================================
// Statistics Manager
// ============================================================================

class HeapFile;
class BPlusTree;
class Catalog;
struct Expression;

/**
 * @brief Manages statistics for cost-based optimization
 * 
 * Collects, stores, and provides statistics for:
 * - Table cardinalities
 * - Column NDV and histograms
 * - Index statistics
 * 
 * Oracle Parallel: Similar to Oracle's DBMS_STATS
 */
class StatisticsManager {
public:
    explicit StatisticsManager(Catalog* catalog);
    
    // ========================================================================
    // Statistics Collection
    // ========================================================================
    
    /**
     * Analyze a table (collect/refresh statistics)
     */
    void AnalyzeTable(const std::string& table_name, HeapFile* heap_file);
    
    /**
     * Analyze an index
     */
    void AnalyzeIndex(const std::string& index_name, BPlusTree* index);
    
    // ========================================================================
    // Statistics Access
    // ========================================================================
    
    /**
     * Get table statistics
     */
    const TableStats* GetTableStats(const std::string& table_name) const;
    TableStats* GetTableStats(const std::string& table_name);
    
    /**
     * Get index statistics
     */
    const IndexStats* GetIndexStats(const std::string& index_name) const;
    
    // ========================================================================
    // Cardinality Estimation
    // ========================================================================
    
    /**
     * Estimate output cardinality for a predicate
     */
    uint64_t EstimateFilterCardinality(
        const std::string& table_name,
        const Expression* predicate) const;
    
    /**
     * Estimate output cardinality for a join
     */
    uint64_t EstimateJoinCardinality(
        const std::string& left_table,
        const std::string& right_table,
        const Expression* join_condition) const;
    
    // ========================================================================
    // Persistence
    // ========================================================================
    
    void SaveStatistics(const std::string& filename) const;
    void LoadStatistics(const std::string& filename);

private:
    Catalog* catalog_;
    
    std::unordered_map<std::string, TableStats> table_stats_;
    std::unordered_map<std::string, IndexStats> index_stats_;
    
    /**
     * Calculate selectivity for a predicate
     */
    double EstimateSelectivity(
        const TableStats& table_stats,
        const Expression* predicate) const;
    
    /**
     * Build histogram from sample data
     */
    Histogram BuildHistogram(
        const std::vector<Value>& values,
        size_t num_buckets = 10) const;
};

}  // namespace minidb
