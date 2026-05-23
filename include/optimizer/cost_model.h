#pragma once

#include "common/types.h"
#include "common/config.h"
#include "optimizer/physical_plan.h"
#include "optimizer/statistics_manager.h"
#include <string>

namespace minidb {

/**
 * @brief Cost Model for query optimization
 * 
 * Estimates the cost of executing a physical plan.
 * 
 * Cost Formula:
 *   Total_Cost = IO_Cost + CPU_Cost
 *   
 *   IO_Cost = Sequential_Pages × SEQ_IO_COST + Random_Pages × RANDOM_IO_COST
 *   CPU_Cost = Rows_Processed × CPU_COST_PER_TUPLE
 * 
 * Oracle Parallel: Similar to Oracle's cost-based optimizer
 */
class CostModel {
public:
    explicit CostModel(const StatisticsManager* stats_manager);
    
    // ========================================================================
    // Cost Constants (can be tuned)
    // ========================================================================
    
    // Cost per sequential page read
    double seq_io_cost = 1.0;
    
    // Cost per random page read (typically 4x sequential)
    double random_io_cost = 4.0;
    
    // CPU cost per tuple processed
    double cpu_cost_per_tuple = 0.01;
    
    // Cost to evaluate a predicate
    double predicate_cost = 0.005;
    
    // ========================================================================
    // Cost Estimation Methods
    // ========================================================================
    
    /**
     * Estimate total cost of a physical plan
     */
    double EstimateCost(const PhysicalPlanNode* plan) const;
    
    /**
     * Cost of table scan
     * = num_pages × seq_io_cost + num_rows × cpu_cost
     */
    double EstimateTableScanCost(const PhysicalTableScan* scan) const;
    
    /**
     * Cost of index scan
     * = index_lookup_cost + matching_rows × (random_io_cost + cpu_cost)
     */
    double EstimateIndexScanCost(const PhysicalIndexScan* scan) const;
    
    /**
     * Cost of filter
     * = child_cost + input_rows × predicate_cost
     */
    double EstimateFilterCost(const PhysicalFilter* filter) const;
    
    /**
     * Cost of projection
     * = child_cost + input_rows × cpu_cost
     */
    double EstimateProjectionCost(const PhysicalProjection* proj) const;
    
    /**
     * Cost of nested loop join
     * = left_cost + (left_rows × right_cost) + (left_rows × right_rows × cpu_cost)
     */
    double EstimateNestedLoopJoinCost(const PhysicalNestedLoopJoin* join) const;
    
    // ========================================================================
    // Cost Comparison Utilities
    // ========================================================================
    
    /**
     * Compare costs and explain the difference
     */
    std::string CompareCosts(
        const PhysicalPlanNode* plan1, const std::string& name1,
        const PhysicalPlanNode* plan2, const std::string& name2) const;
    
    /**
     * Explain why one plan might be chosen over another
     */
    std::string ExplainCostDecision(
        const PhysicalPlanNode* chosen,
        const PhysicalPlanNode* rejected,
        const std::string& context) const;
    
    // ========================================================================
    // Threshold Calculations
    // ========================================================================
    
    /**
     * Calculate selectivity threshold for index scan
     * Below this threshold, index scan is preferred
     */
    double GetIndexScanThreshold(PageID table_pages, int index_height) const;
    
    /**
     * Determine if index scan is preferable
     * 
     * Index scan is preferred when:
     * - Selectivity is low (few matching rows)
     * - Table is large
     * - Index is shallow
     * 
     * Table scan is preferred when:
     * - Selectivity is high (many matching rows)
     * - Table is small
     * - Sequential I/O benefit outweighs random I/O cost
     */
    bool ShouldUseIndexScan(
        double selectivity,
        PageID table_pages,
        int index_height,
        PageID index_leaf_pages) const;

private:
    const StatisticsManager* stats_manager_;
    
    /**
     * Recursively estimate cost for a plan tree
     */
    double EstimateCostRecursive(const PhysicalPlanNode* plan) const;
};

// ============================================================================
// Cost Breakdown for EXPLAIN
// ============================================================================

struct CostBreakdown {
    double io_cost = 0.0;
    double cpu_cost = 0.0;
    double total_cost = 0.0;
    
    uint64_t estimated_rows = 0;
    PageID pages_read = 0;
    
    std::string ToString() const;
};

}  // namespace minidb
