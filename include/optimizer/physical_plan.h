#pragma once

#include "common/types.h"
#include "common/rid.h"
#include "catalog/schema.h"
#include "parser/ast.h"
#include <memory>
#include <vector>
#include <string>

namespace minidb {

// ============================================================================
// Physical Plan Node Types
// ============================================================================

enum class PhysicalPlanType {
    TABLE_SCAN,
    INDEX_SCAN,
    FILTER,
    PROJECTION,
    NESTED_LOOP_JOIN,
    INVALID
};

/**
 * @brief Base class for physical plan nodes
 * 
 * Physical plans represent concrete execution strategies:
 * - TableScan: sequential heap file scan
 * - IndexScan: B+ tree index scan
 * - Filter: predicate evaluation
 * - NestedLoopJoin: O(n*m) join
 */
class PhysicalPlanNode {
public:
    virtual ~PhysicalPlanNode() = default;
    
    PhysicalPlanType GetType() const { return type_; }
    
    // Get output schema
    virtual const Schema& GetOutputSchema() const = 0;
    
    // Get estimated cost
    double GetEstimatedCost() const { return estimated_cost_; }
    void SetEstimatedCost(double cost) { estimated_cost_ = cost; }
    
    // Get estimated rows
    uint64_t GetEstimatedRows() const { return estimated_rows_; }
    void SetEstimatedRows(uint64_t rows) { estimated_rows_ = rows; }
    
    // ToString for EXPLAIN output
    virtual std::string ToString(int indent = 0) const = 0;
    
    // Children
    std::vector<std::unique_ptr<PhysicalPlanNode>>& GetChildren() { return children_; }
    const std::vector<std::unique_ptr<PhysicalPlanNode>>& GetChildren() const { return children_; }

protected:
    explicit PhysicalPlanNode(PhysicalPlanType type) : type_(type) {}
    
    PhysicalPlanType type_;
    std::vector<std::unique_ptr<PhysicalPlanNode>> children_;
    Schema output_schema_;
    double estimated_cost_ = 0.0;
    uint64_t estimated_rows_ = 0;
};

// ============================================================================
// Physical Table Scan
// ============================================================================

class PhysicalTableScan : public PhysicalPlanNode {
public:
    PhysicalTableScan(const std::string& table_name, TableID table_id,
                      const Schema& schema, PageID num_pages);
    
    const std::string& GetTableName() const { return table_name_; }
    TableID GetTableId() const { return table_id_; }
    PageID GetNumPages() const { return num_pages_; }
    
    const Schema& GetOutputSchema() const override { return output_schema_; }
    std::string ToString(int indent = 0) const override;

private:
    std::string table_name_;
    TableID table_id_;
    PageID num_pages_;
};

// ============================================================================
// Physical Index Scan
// ============================================================================

enum class IndexScanType {
    POINT_LOOKUP,    // Equality predicate
    RANGE_SCAN,      // Range predicate
    FULL_SCAN        // Full index scan
};

class PhysicalIndexScan : public PhysicalPlanNode {
public:
    PhysicalIndexScan(const std::string& table_name, TableID table_id,
                      const std::string& index_name, IndexID index_id,
                      const Schema& schema,
                      IndexScanType scan_type,
                      const Expression* predicate);
    
    const std::string& GetTableName() const { return table_name_; }
    const std::string& GetIndexName() const { return index_name_; }
    TableID GetTableId() const { return table_id_; }
    IndexID GetIndexId() const { return index_id_; }
    IndexScanType GetScanType() const { return scan_type_; }
    const Expression* GetPredicate() const { return predicate_; }
    
    const Schema& GetOutputSchema() const override { return output_schema_; }
    std::string ToString(int indent = 0) const override;

private:
    std::string table_name_;
    std::string index_name_;
    TableID table_id_;
    IndexID index_id_;
    IndexScanType scan_type_;
    const Expression* predicate_;
};

// ============================================================================
// Physical Filter
// ============================================================================

class PhysicalFilter : public PhysicalPlanNode {
public:
    PhysicalFilter(std::unique_ptr<PhysicalPlanNode> child,
                   std::unique_ptr<Expression> predicate);
    
    const Expression* GetPredicate() const { return predicate_.get(); }
    
    const Schema& GetOutputSchema() const override;
    std::string ToString(int indent = 0) const override;

private:
    std::unique_ptr<Expression> predicate_;
};

// ============================================================================
// Physical Projection
// ============================================================================

class PhysicalProjection : public PhysicalPlanNode {
public:
    PhysicalProjection(std::unique_ptr<PhysicalPlanNode> child,
                       std::vector<ColumnID> column_indices);
    
    const std::vector<ColumnID>& GetColumnIndices() const { return column_indices_; }
    
    const Schema& GetOutputSchema() const override { return output_schema_; }
    std::string ToString(int indent = 0) const override;

private:
    std::vector<ColumnID> column_indices_;
};

// ============================================================================
// Physical Nested Loop Join
// ============================================================================

class PhysicalNestedLoopJoin : public PhysicalPlanNode {
public:
    PhysicalNestedLoopJoin(std::unique_ptr<PhysicalPlanNode> left,
                           std::unique_ptr<PhysicalPlanNode> right,
                           std::unique_ptr<Expression> join_condition);
    
    const Expression* GetJoinCondition() const { return join_condition_.get(); }
    
    const Schema& GetOutputSchema() const override { return output_schema_; }
    std::string ToString(int indent = 0) const override;

private:
    std::unique_ptr<Expression> join_condition_;
    
    void BuildOutputSchema();
};

}  // namespace minidb
