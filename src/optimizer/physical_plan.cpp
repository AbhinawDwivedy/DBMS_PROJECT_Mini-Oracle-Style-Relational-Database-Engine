#include "optimizer/physical_plan.h"
#include <sstream>

namespace minidb {

// ============================================================================
// PhysicalTableScan
// ============================================================================

PhysicalTableScan::PhysicalTableScan(const std::string& table_name, TableID table_id,
                                     const Schema& schema, PageID num_pages)
    : PhysicalPlanNode(PhysicalPlanType::TABLE_SCAN)
    , table_name_(table_name)
    , table_id_(table_id)
    , num_pages_(num_pages) {
    output_schema_ = schema;
}

std::string PhysicalTableScan::ToString(int indent) const {
    std::ostringstream oss;
    oss << std::string(indent * 2, ' ') 
        << "TableScan(table=" << table_name_ 
        << ", pages=" << num_pages_
        << ", est_rows=" << estimated_rows_
        << ", cost=" << estimated_cost_ << ")";
    return oss.str();
}

// ============================================================================
// PhysicalIndexScan
// ============================================================================

PhysicalIndexScan::PhysicalIndexScan(const std::string& table_name, TableID table_id,
                                     const std::string& index_name, IndexID index_id,
                                     const Schema& schema,
                                     IndexScanType scan_type,
                                     const Expression* predicate)
    : PhysicalPlanNode(PhysicalPlanType::INDEX_SCAN)
    , table_name_(table_name)
    , index_name_(index_name)
    , table_id_(table_id)
    , index_id_(index_id)
    , scan_type_(scan_type)
    , predicate_(predicate) {
    output_schema_ = schema;
}

std::string PhysicalIndexScan::ToString(int indent) const {
    std::ostringstream oss;
    oss << std::string(indent * 2, ' ')
        << "IndexScan(table=" << table_name_
        << ", index=" << index_name_
        << ", type=";
    
    switch (scan_type_) {
        case IndexScanType::POINT_LOOKUP: oss << "POINT"; break;
        case IndexScanType::RANGE_SCAN: oss << "RANGE"; break;
        case IndexScanType::FULL_SCAN: oss << "FULL"; break;
    }
    
    oss << ", est_rows=" << estimated_rows_
        << ", cost=" << estimated_cost_ << ")";
    return oss.str();
}

// ============================================================================
// PhysicalFilter
// ============================================================================

PhysicalFilter::PhysicalFilter(std::unique_ptr<PhysicalPlanNode> child,
                               std::unique_ptr<Expression> predicate)
    : PhysicalPlanNode(PhysicalPlanType::FILTER)
    , predicate_(std::move(predicate)) {
    children_.push_back(std::move(child));
}

const Schema& PhysicalFilter::GetOutputSchema() const {
    return children_[0]->GetOutputSchema();
}

std::string PhysicalFilter::ToString(int indent) const {
    std::ostringstream oss;
    oss << std::string(indent * 2, ' ')
        << "Filter(predicate=" << predicate_->ToString()
        << ", est_rows=" << estimated_rows_
        << ", cost=" << estimated_cost_ << ")\n";
    oss << children_[0]->ToString(indent + 1);
    return oss.str();
}

// ============================================================================
// PhysicalProjection
// ============================================================================

PhysicalProjection::PhysicalProjection(std::unique_ptr<PhysicalPlanNode> child,
                                       std::vector<ColumnID> column_indices)
    : PhysicalPlanNode(PhysicalPlanType::PROJECTION)
    , column_indices_(std::move(column_indices)) {
    children_.push_back(std::move(child));
    
    // Build output schema
    const Schema& input_schema = children_[0]->GetOutputSchema();
    std::vector<Column> output_cols;
    for (ColumnID idx : column_indices_) {
        output_cols.push_back(input_schema.GetColumn(idx));
    }
    output_schema_ = Schema(std::move(output_cols));
}

std::string PhysicalProjection::ToString(int indent) const {
    std::ostringstream oss;
    oss << std::string(indent * 2, ' ')
        << "Projection(columns=[";
    for (size_t i = 0; i < column_indices_.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << column_indices_[i];
    }
    oss << "], est_rows=" << estimated_rows_ << ")\n";
    oss << children_[0]->ToString(indent + 1);
    return oss.str();
}

// ============================================================================
// PhysicalNestedLoopJoin
// ============================================================================

PhysicalNestedLoopJoin::PhysicalNestedLoopJoin(
    std::unique_ptr<PhysicalPlanNode> left,
    std::unique_ptr<PhysicalPlanNode> right,
    std::unique_ptr<Expression> join_condition)
    : PhysicalPlanNode(PhysicalPlanType::NESTED_LOOP_JOIN)
    , join_condition_(std::move(join_condition)) {
    children_.push_back(std::move(left));
    children_.push_back(std::move(right));
    BuildOutputSchema();
}

void PhysicalNestedLoopJoin::BuildOutputSchema() {
    std::vector<Column> output_cols;
    
    const Schema& left_schema = children_[0]->GetOutputSchema();
    for (ColumnID i = 0; i < left_schema.GetColumnCount(); ++i) {
        output_cols.push_back(left_schema.GetColumn(i));
    }
    
    const Schema& right_schema = children_[1]->GetOutputSchema();
    for (ColumnID i = 0; i < right_schema.GetColumnCount(); ++i) {
        output_cols.push_back(right_schema.GetColumn(i));
    }
    
    output_schema_ = Schema(std::move(output_cols));
}

std::string PhysicalNestedLoopJoin::ToString(int indent) const {
    std::ostringstream oss;
    oss << std::string(indent * 2, ' ')
        << "NestedLoopJoin(";
    if (join_condition_) {
        oss << "condition=" << join_condition_->ToString();
    }
    oss << ", est_rows=" << estimated_rows_
        << ", cost=" << estimated_cost_ << ")\n";
    oss << children_[0]->ToString(indent + 1) << "\n";
    oss << children_[1]->ToString(indent + 1);
    return oss.str();
}

}  // namespace minidb
