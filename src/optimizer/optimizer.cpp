#include "optimizer/optimizer.h"
#include "catalog/catalog.h"
#include <sstream>
#include <algorithm>

namespace minidb {

// ============================================================================
// PlanEnumerator Implementation
// ============================================================================

PlanEnumerator::PlanEnumerator(Catalog* catalog, StatisticsManager* stats_manager,
                               const CostModel* cost_model)
    : catalog_(catalog)
    , stats_manager_(stats_manager)
    , cost_model_(cost_model) {}

std::vector<CandidatePlan> PlanEnumerator::EnumeratePlans(
    const LogicalPlanNode* logical_plan) {
    
    std::vector<CandidatePlan> candidates;
    
    switch (logical_plan->GetType()) {
        case LogicalPlanType::SCAN: {
            auto scan = static_cast<const LogicalScan*>(logical_plan);
            return EnumerateScanPlans(scan);
        }
        
        case LogicalPlanType::FILTER: {
            auto filter = static_cast<const LogicalFilter*>(logical_plan);
            const auto& children = logical_plan->GetChildren();
            if (!children.empty() && 
                children[0]->GetType() == LogicalPlanType::SCAN) {
                auto scan = static_cast<const LogicalScan*>(children[0].get());
                return EnumerateScanWithFilter(scan, filter);
            }
            // Regular filter
            auto child_plans = EnumeratePlans(children[0].get());
            for (auto& child : child_plans) {
                auto pred_copy = std::make_unique<Expression>();
                // *pred_copy = *filter->GetPredicate();
                
                auto phys_filter = std::make_unique<PhysicalFilter>(
                    std::move(child.plan), std::move(pred_copy));
                
                CandidatePlan plan;
                plan.plan = std::move(phys_filter);
                plan.cost = cost_model_->EstimateCost(plan.plan.get());
                plan.description = "Filter on " + child.description;
                candidates.push_back(std::move(plan));
            }
            break;
        }
        
        case LogicalPlanType::PROJECTION: {
            const auto& children = logical_plan->GetChildren();
            auto child_plans = EnumeratePlans(children[0].get());
            
            for (auto& child : child_plans) {
                std::vector<ColumnID> indices;
                auto proj = std::make_unique<PhysicalProjection>(
                    std::move(child.plan), indices);
                
                CandidatePlan plan;
                plan.plan = std::move(proj);
                plan.cost = cost_model_->EstimateCost(plan.plan.get());
                plan.description = "Projection on " + child.description;
                candidates.push_back(std::move(plan));
            }
            break;
        }
        
        case LogicalPlanType::JOIN: {
            auto join = static_cast<const LogicalJoin*>(logical_plan);
            return EnumerateJoinPlans(join);
        }
        
        default:
            break;
    }
    
    return candidates;
}

std::vector<CandidatePlan> PlanEnumerator::EnumerateScanPlans(
    const LogicalScan* scan) {
    
    std::vector<CandidatePlan> candidates;
    
    // Option 1: Table Scan
    auto table_scan = CreateTableScanPlan(scan);
    CandidatePlan ts_plan;
    ts_plan.plan = std::move(table_scan);
    ts_plan.cost = cost_model_->EstimateCost(ts_plan.plan.get());
    ts_plan.description = "TableScan(" + scan->GetTableName() + ")";
    candidates.push_back(std::move(ts_plan));
    
    return candidates;
}

std::vector<CandidatePlan> PlanEnumerator::EnumerateScanWithFilter(
    const LogicalScan* scan, const LogicalFilter* filter) {
    
    std::vector<CandidatePlan> candidates;
    const std::string& table_name = scan->GetTableName();
    
    // Option 1: Table Scan + Filter
    {
        auto table_scan = CreateTableScanPlan(scan);
        auto pred_copy = std::make_unique<Expression>();
        
        auto phys_filter = std::make_unique<PhysicalFilter>(
            std::move(table_scan), std::move(pred_copy));
        
        CandidatePlan plan;
        plan.plan = std::move(phys_filter);
        plan.cost = cost_model_->EstimateCost(plan.plan.get());
        plan.description = "TableScan(" + table_name + ") + Filter";
        candidates.push_back(std::move(plan));
    }
    
    // Option 2: Index Scan (if applicable index exists)
    // Check if predicate can use an index
    const Expression* pred = filter->GetPredicate();
    if (pred && pred->type == ExpressionType::COMPARISON) {
        // Get indexes for this table
        // For each matching index, create an IndexScan plan
        // This is simplified - real implementation would check catalog
        
        auto index_scan = std::make_unique<PhysicalIndexScan>(
            table_name, scan->GetTableId(),
            "idx_" + table_name, 0,
            scan->GetOutputSchema(),
            IndexScanType::RANGE_SCAN,
            pred
        );
        
        CandidatePlan plan;
        plan.plan = std::move(index_scan);
        plan.cost = cost_model_->EstimateCost(plan.plan.get());
        plan.description = "IndexScan(" + table_name + ")";
        candidates.push_back(std::move(plan));
    }
    
    return candidates;
}

std::vector<CandidatePlan> PlanEnumerator::EnumerateJoinPlans(
    const LogicalJoin* join) {
    
    std::vector<CandidatePlan> candidates;
    const auto& children = join->GetChildren();
    
    if (children.size() < 2) return candidates;
    
    // Get plans for left and right children
    auto left_plans = EnumeratePlans(children[0].get());
    auto right_plans = EnumeratePlans(children[1].get());
    
    // For each combination, create nested loop join
    for (auto& left : left_plans) {
        for (auto& right : right_plans) {
            auto nlj = std::make_unique<PhysicalNestedLoopJoin>(
                std::move(left.plan), std::move(right.plan), nullptr);
            
            CandidatePlan plan;
            plan.plan = std::move(nlj);
            plan.cost = cost_model_->EstimateCost(plan.plan.get());
            plan.description = "NLJ(" + left.description + " × " + right.description + ")";
            candidates.push_back(std::move(plan));
        }
    }
    
    return candidates;
}

std::unique_ptr<PhysicalPlanNode> PlanEnumerator::CreateTableScanPlan(
    const LogicalScan* scan) {
    
    const TableStats* stats = stats_manager_->GetTableStats(scan->GetTableName());
    PageID num_pages = stats ? stats->page_count : 10;
    
    auto table_scan = std::make_unique<PhysicalTableScan>(
        scan->GetTableName(),
        scan->GetTableId(),
        scan->GetOutputSchema(),
        num_pages
    );
    
    table_scan->SetEstimatedRows(scan->EstimateCardinality());
    return table_scan;
}

// ============================================================================
// QueryOptimizer Implementation
// ============================================================================

QueryOptimizer::QueryOptimizer(Catalog* catalog, StatisticsManager* stats_manager)
    : catalog_(catalog)
    , stats_manager_(stats_manager)
    , cost_model_(stats_manager)
    , enumerator_(catalog, stats_manager, &cost_model_) {}

std::unique_ptr<PhysicalPlanNode> QueryOptimizer::Optimize(
    const LogicalPlanNode* logical_plan) {
    
    // Enumerate all candidate plans
    last_candidates_ = enumerator_.EnumeratePlans(logical_plan);
    
    if (last_candidates_.empty()) {
        return nullptr;
    }
    
    // Find minimum cost plan
    last_chosen_index_ = 0;
    double min_cost = last_candidates_[0].cost;
    
    for (size_t i = 1; i < last_candidates_.size(); ++i) {
        if (last_candidates_[i].cost < min_cost) {
            min_cost = last_candidates_[i].cost;
            last_chosen_index_ = i;
        }
    }
    
    // Move out the chosen plan
    return std::move(last_candidates_[last_chosen_index_].plan);
}

std::string QueryOptimizer::Explain(const LogicalPlanNode* logical_plan) {
    auto plan = Optimize(logical_plan);
    
    if (!plan) {
        return "No valid execution plan found.";
    }
    
    return FormatExplain(plan.get(), last_candidates_, last_chosen_index_);
}

std::string QueryOptimizer::ExplainVerbose(const LogicalPlanNode* logical_plan) {
    verbose_explain_ = true;
    std::string result = Explain(logical_plan);
    verbose_explain_ = false;
    return result;
}

std::string QueryOptimizer::FormatExplain(
    const PhysicalPlanNode* plan,
    const std::vector<CandidatePlan>& candidates,
    size_t chosen_index) const {
    
    std::ostringstream oss;
    
    oss << "╔══════════════════════════════════════════════════════════════════╗\n";
    oss << "║                      QUERY EXECUTION PLAN                        ║\n";
    oss << "╚══════════════════════════════════════════════════════════════════╝\n\n";
    
    // Show chosen plan
    oss << "CHOSEN PLAN:\n";
    oss << "  " << plan->ToString() << "\n\n";
    
    oss << "ESTIMATED COST: " << plan->GetEstimatedCost() << "\n";
    oss << "ESTIMATED ROWS: " << plan->GetEstimatedRows() << "\n\n";
    
    if (verbose_explain_ && candidates.size() > 1) {
        oss << "─────────────────────────────────────────────────────────────────\n";
        oss << "CONSIDERED ALTERNATIVES:\n\n";
        
        for (size_t i = 0; i < candidates.size(); ++i) {
            if (i == chosen_index) continue;
            
            oss << "  Plan " << (i + 1) << ": " << candidates[i].description << "\n";
            oss << "    Cost: " << candidates[i].cost << "\n";
            oss << "    Reason rejected: cost " 
                << (candidates[i].cost - candidates[chosen_index].cost)
                << " higher than chosen plan\n\n";
        }
    }
    
    oss << "─────────────────────────────────────────────────────────────────\n";
    oss << "OPTIMIZER NOTES:\n";
    
    if (plan->GetType() == PhysicalPlanType::TABLE_SCAN) {
        oss << "  • Using full table scan\n";
        oss << "  • Sequential I/O preferred over random I/O\n";
    } else if (plan->GetType() == PhysicalPlanType::INDEX_SCAN) {
        oss << "  • Using index scan for efficient lookup\n";
        oss << "  • Low selectivity makes index beneficial\n";
    }
    
    return oss.str();
}

// ============================================================================
// ExplainPrinter Implementation
// ============================================================================

std::string ExplainPrinter::PrintPlan(const PhysicalPlanNode* plan) {
    return FormatNode(plan, 0);
}

std::string ExplainPrinter::PrintPlanWithCosts(const PhysicalPlanNode* plan) {
    return plan->ToString();
}

std::string ExplainPrinter::PrintPlanComparison(
    const std::vector<CandidatePlan>& candidates,
    size_t chosen_index) {
    
    std::ostringstream oss;
    oss << "Plan Comparison:\n";
    oss << "───────────────────\n";
    
    for (size_t i = 0; i < candidates.size(); ++i) {
        oss << (i == chosen_index ? "→ " : "  ");
        oss << "Plan " << (i + 1) << ": " << candidates[i].description;
        oss << " (cost=" << candidates[i].cost << ")\n";
    }
    
    return oss.str();
}

std::string ExplainPrinter::FormatNode(const PhysicalPlanNode* node, int indent) {
    std::ostringstream oss;
    oss << Indent(indent) << GetNodeTypeName(node->GetType());
    
    const auto& children = node->GetChildren();
    for (const auto& child : children) {
        oss << "\n" << FormatNode(child.get(), indent + 1);
    }
    
    return oss.str();
}

std::string ExplainPrinter::GetNodeTypeName(PhysicalPlanType type) {
    switch (type) {
        case PhysicalPlanType::TABLE_SCAN: return "TABLE SCAN";
        case PhysicalPlanType::INDEX_SCAN: return "INDEX SCAN";
        case PhysicalPlanType::FILTER: return "FILTER";
        case PhysicalPlanType::PROJECTION: return "PROJECTION";
        case PhysicalPlanType::NESTED_LOOP_JOIN: return "NESTED LOOP JOIN";
        default: return "UNKNOWN";
    }
}

std::string ExplainPrinter::Indent(int level) {
    return std::string(level * 2, ' ');
}

}  // namespace minidb
