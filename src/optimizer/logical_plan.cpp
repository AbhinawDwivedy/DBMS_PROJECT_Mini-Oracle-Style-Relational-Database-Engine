#include "optimizer/logical_plan.h"
#include <sstream>

namespace minidb {

// ============================================================================
// LogicalScan
// ============================================================================

LogicalScan::LogicalScan(const std::string& table_name, TableID table_id, 
                         const Schema& schema)
    : LogicalPlanNode(LogicalPlanType::SCAN)
    , table_name_(table_name)
    , table_id_(table_id) {
    output_schema_ = schema;
}

std::string LogicalScan::ToString(int indent) const {
    std::ostringstream oss;
    oss << std::string(indent * 2, ' ') << "LogicalScan(table=" << table_name_
        << ", estimated_rows=" << estimated_rows_ << ")";
    return oss.str();
}

// ============================================================================
// LogicalFilter
// ============================================================================

LogicalFilter::LogicalFilter(std::unique_ptr<LogicalPlanNode> child,
                             std::unique_ptr<Expression> predicate)
    : LogicalPlanNode(LogicalPlanType::FILTER)
    , predicate_(std::move(predicate)) {
    children_.push_back(std::move(child));
    output_schema_ = children_[0]->GetOutputSchema();
}

const Schema& LogicalFilter::GetOutputSchema() const {
    return children_[0]->GetOutputSchema();
}

uint64_t LogicalFilter::EstimateCardinality() const {
    return static_cast<uint64_t>(
        children_[0]->EstimateCardinality() * selectivity_
    );
}

std::string LogicalFilter::ToString(int indent) const {
    std::ostringstream oss;
    oss << std::string(indent * 2, ' ') << "LogicalFilter(predicate="
        << predicate_->ToString() << ", selectivity=" << selectivity_ << ")\n";
    oss << children_[0]->ToString(indent + 1);
    return oss.str();
}

// ============================================================================
// LogicalProjection
// ============================================================================

LogicalProjection::LogicalProjection(std::unique_ptr<LogicalPlanNode> child,
                                     std::vector<std::string> columns)
    : LogicalPlanNode(LogicalPlanType::PROJECTION)
    , columns_(std::move(columns)) {
    children_.push_back(std::move(child));
    
    // Build output schema with only projected columns
    const Schema& input_schema = children_[0]->GetOutputSchema();
    std::vector<Column> output_cols;
    
    for (const auto& col_name : columns_) {
        int idx = input_schema.GetColumnIndex(col_name);
        if (idx >= 0) {
            output_cols.push_back(input_schema.GetColumn(static_cast<ColumnID>(idx)));
        }
    }
    
    output_schema_ = Schema(std::move(output_cols));
}

uint64_t LogicalProjection::EstimateCardinality() const {
    return children_[0]->EstimateCardinality();
}

std::string LogicalProjection::ToString(int indent) const {
    std::ostringstream oss;
    oss << std::string(indent * 2, ' ') << "LogicalProjection(columns=[";
    for (size_t i = 0; i < columns_.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << columns_[i];
    }
    oss << "])\n";
    oss << children_[0]->ToString(indent + 1);
    return oss.str();
}

// ============================================================================
// LogicalJoin
// ============================================================================

LogicalJoin::LogicalJoin(std::unique_ptr<LogicalPlanNode> left,
                         std::unique_ptr<LogicalPlanNode> right,
                         std::unique_ptr<Expression> join_condition,
                         JoinType join_type)
    : LogicalPlanNode(LogicalPlanType::JOIN)
    , join_type_(join_type)
    , join_condition_(std::move(join_condition)) {
    children_.push_back(std::move(left));
    children_.push_back(std::move(right));
    BuildOutputSchema();
}

void LogicalJoin::BuildOutputSchema() {
    std::vector<Column> output_cols;
    
    // Add columns from left child
    const Schema& left_schema = children_[0]->GetOutputSchema();
    for (ColumnID i = 0; i < left_schema.GetColumnCount(); ++i) {
        output_cols.push_back(left_schema.GetColumn(i));
    }
    
    // Add columns from right child
    const Schema& right_schema = children_[1]->GetOutputSchema();
    for (ColumnID i = 0; i < right_schema.GetColumnCount(); ++i) {
        output_cols.push_back(right_schema.GetColumn(i));
    }
    
    output_schema_ = Schema(std::move(output_cols));
}

uint64_t LogicalJoin::EstimateCardinality() const {
    // Simple estimate: assume 10% join selectivity
    uint64_t left = children_[0]->EstimateCardinality();
    uint64_t right = children_[1]->EstimateCardinality();
    return static_cast<uint64_t>(left * right * 0.1);
}

std::string LogicalJoin::ToString(int indent) const {
    std::ostringstream oss;
    oss << std::string(indent * 2, ' ') << "LogicalJoin(type=";
    switch (join_type_) {
        case JoinType::INNER: oss << "INNER"; break;
        case JoinType::LEFT: oss << "LEFT"; break;
        case JoinType::RIGHT: oss << "RIGHT"; break;
        case JoinType::FULL: oss << "FULL"; break;
    }
    if (join_condition_) {
        oss << ", condition=" << join_condition_->ToString();
    }
    oss << ")\n";
    oss << children_[0]->ToString(indent + 1) << "\n";
    oss << children_[1]->ToString(indent + 1);
    return oss.str();
}

// ============================================================================
// LogicalPlanBuilder
// ============================================================================

LogicalPlanBuilder::LogicalPlanBuilder(Catalog* catalog)
    : catalog_(catalog) {}

std::unique_ptr<LogicalPlanNode> LogicalPlanBuilder::Build(const SelectStmt& stmt) {
    // Start with scan nodes for each table
    if (stmt.tables.empty()) {
        return nullptr;
    }
    
    std::unique_ptr<LogicalPlanNode> plan = BuildScan(stmt.tables[0]);
    
    // Add joins for multiple tables
    for (size_t i = 1; i < stmt.tables.size(); ++i) {
        auto right = BuildScan(stmt.tables[i]);
        plan = std::make_unique<LogicalJoin>(
            std::move(plan), std::move(right), nullptr, JoinType::INNER
        );
    }
    
    // Add filter if WHERE clause exists
    if (stmt.where_clause) {
        plan = BuildFilter(std::move(plan), stmt.where_clause.get());
    }
    
    // Add projection if specific columns requested
    if (!stmt.columns.empty()) {
        plan = BuildProjection(std::move(plan), stmt.columns);
    }
    
    return plan;
}

std::unique_ptr<LogicalPlanNode> LogicalPlanBuilder::BuildScan(
    const std::string& table_name) {
    // Would normally look up table in catalog
    TableID table_id = 0;  // Placeholder
    Schema schema;  // Would get from catalog
    
    return std::make_unique<LogicalScan>(table_name, table_id, schema);
}

std::unique_ptr<LogicalPlanNode> LogicalPlanBuilder::BuildFilter(
    std::unique_ptr<LogicalPlanNode> child, const Expression* predicate) {
    // Clone predicate (simplified)
    // Clone predicate
    auto pred_copy = predicate->Clone();
    
    return std::make_unique<LogicalFilter>(std::move(child), std::move(pred_copy));
}

std::unique_ptr<LogicalPlanNode> LogicalPlanBuilder::BuildProjection(
    std::unique_ptr<LogicalPlanNode> child, const std::vector<std::string>& columns) {
    return std::make_unique<LogicalProjection>(std::move(child), columns);
}

}  // namespace minidb
