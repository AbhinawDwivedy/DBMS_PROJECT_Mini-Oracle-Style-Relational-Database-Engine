#pragma once

#include "common/types.h"
#include "parser/ast.h"
#include "catalog/schema.h"
#include <memory>
#include <vector>
#include <string>

namespace minidb {

// ============================================================================
// Logical Plan Node Types
// ============================================================================

enum class LogicalPlanType {
    SCAN,
    FILTER,
    PROJECTION,
    JOIN,
    INVALID
};

/**
 * @brief Base class for logical plan nodes
 * 
 * Logical plans represent relational algebra operations:
 * - Scan (table access)
 * - Filter (σ - selection)
 * - Projection (π)
 * - Join (⋈)
 */
class LogicalPlanNode {
public:
    virtual ~LogicalPlanNode() = default;
    
    LogicalPlanType GetType() const { return type_; }
    
    // Get output schema of this node
    virtual const Schema& GetOutputSchema() const = 0;
    
    // Get estimated cardinality (for cost estimation)
    virtual uint64_t EstimateCardinality() const = 0;
    
    // ToString for debugging
    virtual std::string ToString(int indent = 0) const = 0;
    
    // Children nodes
    std::vector<std::unique_ptr<LogicalPlanNode>>& GetChildren() { return children_; }
    const std::vector<std::unique_ptr<LogicalPlanNode>>& GetChildren() const { return children_; }

protected:
    explicit LogicalPlanNode(LogicalPlanType type) : type_(type) {}
    
    LogicalPlanType type_;
    std::vector<std::unique_ptr<LogicalPlanNode>> children_;
    Schema output_schema_;
};

// ============================================================================
// Logical Scan Node
// ============================================================================

class LogicalScan : public LogicalPlanNode {
public:
    LogicalScan(const std::string& table_name, TableID table_id, const Schema& schema);
    
    const std::string& GetTableName() const { return table_name_; }
    TableID GetTableId() const { return table_id_; }
    
    const Schema& GetOutputSchema() const override { return output_schema_; }
    uint64_t EstimateCardinality() const override { return estimated_rows_; }
    std::string ToString(int indent = 0) const override;
    
    void SetEstimatedRows(uint64_t rows) { estimated_rows_ = rows; }

private:
    std::string table_name_;
    TableID table_id_;
    uint64_t estimated_rows_ = 1000;  // Default estimate
};

// ============================================================================
// Logical Filter Node (Selection - σ)
// ============================================================================

class LogicalFilter : public LogicalPlanNode {
public:
    LogicalFilter(std::unique_ptr<LogicalPlanNode> child,
                  std::unique_ptr<Expression> predicate);
    
    const Expression* GetPredicate() const { return predicate_.get(); }
    
    const Schema& GetOutputSchema() const override;
    uint64_t EstimateCardinality() const override;
    std::string ToString(int indent = 0) const override;
    
    void SetSelectivity(double selectivity) { selectivity_ = selectivity; }
    double GetSelectivity() const { return selectivity_; }

private:
    std::unique_ptr<Expression> predicate_;
    double selectivity_ = 0.1;  // Default 10% selectivity
};

// ============================================================================
// Logical Projection Node (π)
// ============================================================================

class LogicalProjection : public LogicalPlanNode {
public:
    LogicalProjection(std::unique_ptr<LogicalPlanNode> child,
                      std::vector<std::string> columns);
    
    const std::vector<std::string>& GetColumns() const { return columns_; }
    
    const Schema& GetOutputSchema() const override { return output_schema_; }
    uint64_t EstimateCardinality() const override;
    std::string ToString(int indent = 0) const override;

private:
    std::vector<std::string> columns_;
};

// ============================================================================
// Logical Join Node (⋈)
// ============================================================================

enum class JoinType {
    INNER,
    LEFT,
    RIGHT,
    FULL
};

class LogicalJoin : public LogicalPlanNode {
public:
    LogicalJoin(std::unique_ptr<LogicalPlanNode> left,
                std::unique_ptr<LogicalPlanNode> right,
                std::unique_ptr<Expression> join_condition,
                JoinType join_type = JoinType::INNER);
    
    JoinType GetJoinType() const { return join_type_; }
    const Expression* GetJoinCondition() const { return join_condition_.get(); }
    
    const Schema& GetOutputSchema() const override { return output_schema_; }
    uint64_t EstimateCardinality() const override;
    std::string ToString(int indent = 0) const override;

private:
    JoinType join_type_;
    std::unique_ptr<Expression> join_condition_;
    
    void BuildOutputSchema();
};

// ============================================================================
// Logical Plan Builder
// ============================================================================

class Catalog;

/**
 * @brief Builds logical plan from parsed AST
 */
class LogicalPlanBuilder {
public:
    explicit LogicalPlanBuilder(Catalog* catalog);
    
    /**
     * Build a logical plan from a SELECT statement
     */
    std::unique_ptr<LogicalPlanNode> Build(const SelectStmt& stmt);

private:
    Catalog* catalog_;
    
    std::unique_ptr<LogicalPlanNode> BuildScan(const std::string& table_name);
    std::unique_ptr<LogicalPlanNode> BuildFilter(
        std::unique_ptr<LogicalPlanNode> child,
        const Expression* predicate);
    std::unique_ptr<LogicalPlanNode> BuildProjection(
        std::unique_ptr<LogicalPlanNode> child,
        const std::vector<std::string>& columns);
};

}  // namespace minidb
