#include "optimizer/cost_model.h"
#include <sstream>
#include <cmath>

namespace minidb {

CostModel::CostModel(const StatisticsManager* stats_manager)
    : stats_manager_(stats_manager) {
    // Initialize with default costs from config
    auto& config = Config::GetInstance();
    seq_io_cost = config.io_cost_per_page;
    random_io_cost = config.random_io_cost_per_page;
    cpu_cost_per_tuple = config.cpu_cost_per_tuple;
}

double CostModel::EstimateCost(const PhysicalPlanNode* plan) const {
    return EstimateCostRecursive(plan);
}

double CostModel::EstimateCostRecursive(const PhysicalPlanNode* plan) const {
    switch (plan->GetType()) {
        case PhysicalPlanType::TABLE_SCAN:
            return EstimateTableScanCost(
                static_cast<const PhysicalTableScan*>(plan));
        
        case PhysicalPlanType::INDEX_SCAN:
            return EstimateIndexScanCost(
                static_cast<const PhysicalIndexScan*>(plan));
        
        case PhysicalPlanType::FILTER:
            return EstimateFilterCost(
                static_cast<const PhysicalFilter*>(plan));
        
        case PhysicalPlanType::PROJECTION:
            return EstimateProjectionCost(
                static_cast<const PhysicalProjection*>(plan));
        
        case PhysicalPlanType::NESTED_LOOP_JOIN:
            return EstimateNestedLoopJoinCost(
                static_cast<const PhysicalNestedLoopJoin*>(plan));
        
        default:
            return 0.0;
    }
}

double CostModel::EstimateTableScanCost(const PhysicalTableScan* scan) const {
    // Cost = sequential I/O for all pages + CPU for all rows
    PageID num_pages = scan->GetNumPages();
    uint64_t num_rows = scan->GetEstimatedRows();
    
    double io_cost = num_pages * seq_io_cost;
    double cpu_cost = num_rows * cpu_cost_per_tuple;
    
    return io_cost + cpu_cost;
}

double CostModel::EstimateIndexScanCost(const PhysicalIndexScan* scan) const {
    uint64_t matching_rows = scan->GetEstimatedRows();
    
    // Get index stats
    const IndexStats* idx_stats = stats_manager_->GetIndexStats(scan->GetIndexName());
    
    int height = idx_stats ? idx_stats->height : 3;  // Default height
    
    double lookup_cost = height * random_io_cost;
    
    switch (scan->GetScanType()) {
        case IndexScanType::POINT_LOOKUP:
            // Cost = tree traversal + 1 data page read
            return lookup_cost + random_io_cost + cpu_cost_per_tuple;
        
        case IndexScanType::RANGE_SCAN: {
            // Cost = tree traversal + leaf page reads + data page reads
            double leaf_pages = matching_rows / 100.0;  // Estimate
            double data_page_reads = matching_rows;  // Worst case: 1 page per row
            
            return lookup_cost + 
                   leaf_pages * seq_io_cost + 
                   data_page_reads * random_io_cost +
                   matching_rows * cpu_cost_per_tuple;
        }
        
        case IndexScanType::FULL_SCAN: {
            // Full index scan - read all leaf pages
            PageID leaf_pages = idx_stats ? idx_stats->leaf_pages : 10;
            return lookup_cost + 
                   leaf_pages * seq_io_cost + 
                   matching_rows * random_io_cost +
                   matching_rows * cpu_cost_per_tuple;
        }
    }
    
    return 0.0;
}

double CostModel::EstimateFilterCost(const PhysicalFilter* filter) const {
    // Cost = child cost + predicate evaluation cost
    double child_cost = 0.0;
    if (!filter->GetChildren().empty()) {
        child_cost = EstimateCostRecursive(filter->GetChildren()[0].get());
    }
    
    uint64_t input_rows = filter->GetChildren()[0]->GetEstimatedRows();
    double filter_cost = input_rows * predicate_cost;
    
    return child_cost + filter_cost;
}

double CostModel::EstimateProjectionCost(const PhysicalProjection* proj) const {
    // Cost = child cost + minimal CPU cost
    double child_cost = 0.0;
    if (!proj->GetChildren().empty()) {
        child_cost = EstimateCostRecursive(proj->GetChildren()[0].get());
    }
    
    uint64_t rows = proj->GetEstimatedRows();
    return child_cost + rows * cpu_cost_per_tuple * 0.1;  // Cheap operation
}

double CostModel::EstimateNestedLoopJoinCost(const PhysicalNestedLoopJoin* join) const {
    const auto& children = join->GetChildren();
    if (children.size() < 2) return 0.0;
    
    double left_cost = EstimateCostRecursive(children[0].get());
    double right_cost = EstimateCostRecursive(children[1].get());
    
    uint64_t left_rows = children[0]->GetEstimatedRows();
    uint64_t right_rows = children[1]->GetEstimatedRows();
    
    // Nested loop: scan left once, scan right for each left row
    // Cost = left_cost + (left_rows × right_cost) + join comparison cost
    double total_cost = left_cost + 
                       left_rows * right_cost + 
                       left_rows * right_rows * predicate_cost;
    
    return total_cost;
}

std::string CostModel::CompareCosts(
    const PhysicalPlanNode* plan1, const std::string& name1,
    const PhysicalPlanNode* plan2, const std::string& name2) const {
    
    double cost1 = EstimateCost(plan1);
    double cost2 = EstimateCost(plan2);
    
    std::ostringstream oss;
    oss << "Cost Comparison:\n";
    oss << "  " << name1 << ": " << cost1 << "\n";
    oss << "  " << name2 << ": " << cost2 << "\n";
    oss << "  Winner: " << (cost1 < cost2 ? name1 : name2) << "\n";
    oss << "  Savings: " << std::abs(cost1 - cost2) << " ("
        << (std::abs(cost1 - cost2) / std::max(cost1, cost2) * 100) << "%)\n";
    
    return oss.str();
}

std::string CostModel::ExplainCostDecision(
    const PhysicalPlanNode* chosen,
    const PhysicalPlanNode* rejected,
    const std::string& context) const {
    
    double chosen_cost = EstimateCost(chosen);
    double rejected_cost = EstimateCost(rejected);
    
    std::ostringstream oss;
    oss << "Query Optimization Decision - " << context << ":\n";
    oss << "  Chosen plan cost: " << chosen_cost << "\n";
    oss << "  Rejected plan cost: " << rejected_cost << "\n";
    
    if (chosen->GetType() == PhysicalPlanType::TABLE_SCAN &&
        rejected->GetType() == PhysicalPlanType::INDEX_SCAN) {
        oss << "  Reason: Table scan preferred because:\n";
        oss << "    - High selectivity (many rows match predicate)\n";
        oss << "    - Sequential I/O more efficient than random I/O\n";
        oss << "    - Index lookup overhead not justified\n";
    }
    else if (chosen->GetType() == PhysicalPlanType::INDEX_SCAN &&
             rejected->GetType() == PhysicalPlanType::TABLE_SCAN) {
        oss << "  Reason: Index scan preferred because:\n";
        oss << "    - Low selectivity (few rows match predicate)\n";
        oss << "    - Avoids reading most table pages\n";
        oss << "    - Index provides efficient lookup\n";
    }
    
    return oss.str();
}

double CostModel::GetIndexScanThreshold(PageID table_pages, int index_height) const {
    // Point where index scan cost == table scan cost
    // index_cost = height * random_io + selectivity * table_pages * random_io
    // table_cost = table_pages * seq_io
    // Solve for selectivity:
    // height * random_io + selectivity * table_pages * random_io = table_pages * seq_io
    // selectivity = (table_pages * seq_io - height * random_io) / (table_pages * random_io)
    
    double table_scan_cost = table_pages * seq_io_cost;
    double index_overhead = index_height * random_io_cost;
    
    if (table_scan_cost <= index_overhead) {
        return 0.0;  // Always use table scan
    }
    
    double threshold = (table_scan_cost - index_overhead) / 
                       (table_pages * random_io_cost);
    
    return std::min(threshold, 1.0);
}

bool CostModel::ShouldUseIndexScan(
    double selectivity,
    PageID table_pages,
    int index_height,
    PageID index_leaf_pages) const {
    
    double threshold = GetIndexScanThreshold(table_pages, index_height);
    return selectivity < threshold;
}

std::string CostBreakdown::ToString() const {
    std::ostringstream oss;
    oss << "Cost Breakdown:\n";
    oss << "  I/O Cost: " << io_cost << " (" << pages_read << " pages)\n";
    oss << "  CPU Cost: " << cpu_cost << " (" << estimated_rows << " rows)\n";
    oss << "  Total: " << total_cost << "\n";
    return oss.str();
}

}  // namespace minidb
