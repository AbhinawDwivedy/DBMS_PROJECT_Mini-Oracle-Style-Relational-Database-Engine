#pragma once

#include "optimizer/logical_plan.h"
#include "optimizer/physical_plan.h"
#include "optimizer/cost_model.h"
#include "optimizer/statistics_manager.h"
#include <memory>
#include <vector>
#include <string>

namespace minidb {

class Catalog;

// ============================================================================
// Candidate Plan for comparison
// ============================================================================

struct CandidatePlan {
    std::unique_ptr<PhysicalPlanNode> plan;
    double cost;
    std::string description;
    
    // Cost breakdown for EXPLAIN
    CostBreakdown breakdown;
};

// ============================================================================
// Plan Enumerator
// ============================================================================

/**
 * @brief Enumerates candidate physical plans from logical plan
 * 
 * Considers alternative implementations:
 * - Table scan vs Index scan
 * - Different join orders (for multi-table queries)
 * - Different join algorithms (currently just nested loop)
 */
class PlanEnumerator {
public:
    PlanEnumerator(Catalog* catalog, StatisticsManager* stats_manager,
                   const CostModel* cost_model);
    
    /**
     * Generate all candidate physical plans for a logical plan
     */
    std::vector<CandidatePlan> EnumeratePlans(const LogicalPlanNode* logical_plan);

private:
    Catalog* catalog_;
    StatisticsManager* stats_manager_;
    const CostModel* cost_model_;
    
    /**
     * Enumerate plans for a scan node
     * Generates: TableScan, IndexScan (for each applicable index)
     */
    std::vector<CandidatePlan> EnumerateScanPlans(const LogicalScan* scan);
    
    /**
     * Enumerate plans for a scan with filter pushed down
     */
    std::vector<CandidatePlan> EnumerateScanWithFilter(
        const LogicalScan* scan, const LogicalFilter* filter);
    
    /**
     * Enumerate join orders for multi-table queries
     */
    std::vector<CandidatePlan> EnumerateJoinPlans(const LogicalJoin* join);
    
    /**
     * Create table scan plan
     */
    std::unique_ptr<PhysicalPlanNode> CreateTableScanPlan(
        const LogicalScan* scan);
    
    /**
     * Create index scan plan if applicable
     */
    std::unique_ptr<PhysicalPlanNode> CreateIndexScanPlan(
        const LogicalScan* scan,
        const Expression* predicate,
        const std::string& index_name);
    
    /**
     * Check if an index can be used for a predicate
     */
    bool CanUseIndex(const Expression* predicate, const std::string& index_column);
};

// ============================================================================
// Query Optimizer
// ============================================================================

/**
 * @brief Cost-Based Query Optimizer
 * 
 * Takes a logical plan and produces an optimal physical plan.
 * 
 * Process:
 * 1. Enumerate candidate physical plans
 * 2. Estimate cost of each plan
 * 3. Select the lowest-cost plan
 * 4. Generate EXPLAIN output if requested
 * 
 * Oracle Parallel: Similar to Oracle's Cost-Based Optimizer (CBO)
 */
class QueryOptimizer {
public:
    QueryOptimizer(Catalog* catalog, StatisticsManager* stats_manager);
    
    /**
     * Optimize a logical plan
     * @param logical_plan Input logical plan
     * @return Optimized physical plan
     */
    std::unique_ptr<PhysicalPlanNode> Optimize(
        const LogicalPlanNode* logical_plan);
    
    /**
     * Generate EXPLAIN output for a query
     */
    std::string Explain(const LogicalPlanNode* logical_plan);
    
    /**
     * Get detailed EXPLAIN with all considered plans
     */
    std::string ExplainVerbose(const LogicalPlanNode* logical_plan);
    
    // ========================================================================
    // Configuration
    // ========================================================================
    
    void SetVerboseExplain(bool verbose) { verbose_explain_ = verbose; }
    bool GetVerboseExplain() const { return verbose_explain_; }

private:
    Catalog* catalog_;
    StatisticsManager* stats_manager_;
    CostModel cost_model_;
    PlanEnumerator enumerator_;
    
    bool verbose_explain_ = false;
    
    // Last optimization results (for EXPLAIN)
    std::vector<CandidatePlan> last_candidates_;
    size_t last_chosen_index_ = 0;
    
    /**
     * Format EXPLAIN output
     */
    std::string FormatExplain(
        const PhysicalPlanNode* plan,
        const std::vector<CandidatePlan>& candidates,
        size_t chosen_index) const;
    
    /**
     * Calculate cost breakdown for a plan
     */
    CostBreakdown CalculateBreakdown(const PhysicalPlanNode* plan) const;
};

// ============================================================================
// EXPLAIN Output Formatter
// ============================================================================

/**
 * @brief Formats query plans for human-readable output
 */
class ExplainPrinter {
public:
    /**
     * Format a physical plan as a tree
     */
    static std::string PrintPlan(const PhysicalPlanNode* plan);
    
    /**
     * Format with cost annotations
     */
    static std::string PrintPlanWithCosts(const PhysicalPlanNode* plan);
    
    /**
     * Format comparison between plans
     */
    static std::string PrintPlanComparison(
        const std::vector<CandidatePlan>& candidates,
        size_t chosen_index);
    
    /**
     * Format detailed cost breakdown
     */
    static std::string PrintCostBreakdown(const CostBreakdown& breakdown);

private:
    static std::string FormatNode(const PhysicalPlanNode* node, int indent);
    static std::string GetNodeTypeName(PhysicalPlanType type);
    static std::string Indent(int level);
};

}  // namespace minidb
