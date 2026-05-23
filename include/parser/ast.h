#pragma once

#include "common/types.h"
#include "common/value.h"
#include <string>
#include <vector>
#include <memory>
#include <variant>

namespace minidb {

// ============================================================================
// AST Node Types
// ============================================================================

// Forward declarations
struct SelectStmt;
struct InsertStmt;
struct DeleteStmt;
struct UpdateStmt;
struct CreateTableStmt;
struct CreateIndexStmt;
struct Expression;

enum class AggregationType {
    NONE,
    COUNT,
    SUM,
    AVG,
    AVG,
    MIN_VAL,
    MAX_VAL
};

/**
 * @brief Statement types
 */
enum class StatementType {
    SELECT,
    INSERT,
    DELETE,
    UPDATE,
    CREATE_TABLE,
    CREATE_INDEX,
    EXPLAIN,
    INVALID
};

// ============================================================================
// Expression AST
// ============================================================================

enum class ExpressionType {
    COLUMN_REF,
    CONSTANT,
    COMPARISON,
    AND,
    AND,
    OR,
    AGGREGATION,
    INVALID
};

struct Aggregation {
    AggregationType type;
    std::string column_name;  // "*" for COUNT(*)
};

struct ColumnRef {
    std::string table_name;  // Optional table alias
    std::string column_name;
};

struct Constant {
    Value value;
};

struct Comparison {
    std::unique_ptr<Expression> left;
    ComparisonOp op;
    std::unique_ptr<Expression> right;
};

struct AndExpr {
    std::unique_ptr<Expression> left;
    std::unique_ptr<Expression> right;
};

struct OrExpr {
    std::unique_ptr<Expression> left;
    std::unique_ptr<Expression> right;
};

struct Expression {
    ExpressionType type;
    std::variant<
        ColumnRef,
        Constant,
        std::unique_ptr<Comparison>,
        std::unique_ptr<AndExpr>,
        Constant,
        std::unique_ptr<Comparison>,
        std::unique_ptr<AndExpr>,
        std::unique_ptr<OrExpr>,
        Aggregation
    > data;
    
    Expression() : type(ExpressionType::INVALID) {}
    
    static std::unique_ptr<Expression> MakeColumnRef(
        const std::string& table, const std::string& column) {
        auto expr = std::make_unique<Expression>();
        expr->type = ExpressionType::COLUMN_REF;
        expr->data = ColumnRef{table, column};
        return expr;
    }
    
    static std::unique_ptr<Expression> MakeConstant(const Value& value) {
        auto expr = std::make_unique<Expression>();
        expr->type = ExpressionType::CONSTANT;
        expr->data = Constant{value};
        return expr;
    }
    
    static std::unique_ptr<Expression> MakeComparison(
        std::unique_ptr<Expression> left, ComparisonOp op, 
        std::unique_ptr<Expression> right) {
        auto expr = std::make_unique<Expression>();
        expr->type = ExpressionType::COMPARISON;
        auto comp = std::make_unique<Comparison>();
        comp->left = std::move(left);
        comp->op = op;
        comp->right = std::move(right);
        expr->data = std::move(comp);
        return expr;
    }
    
    std::string ToString() const;

    std::unique_ptr<Expression> Clone() const {
        auto expr = std::make_unique<Expression>();
        expr->type = type;
        if (type == ExpressionType::COLUMN_REF) {
            expr->data = std::get<ColumnRef>(data);
        } else if (type == ExpressionType::CONSTANT) {
            expr->data = std::get<Constant>(data);
        } else if (type == ExpressionType::COMPARISON) {
            const auto& comp = std::get<std::unique_ptr<Comparison>>(data);
            auto new_comp = std::make_unique<Comparison>();
            new_comp->left = comp->left->Clone();
            new_comp->op = comp->op;
            new_comp->right = comp->right->Clone();
            expr->data = std::move(new_comp);
        } else if (type == ExpressionType::AND) {
            const auto& andExpr = std::get<std::unique_ptr<AndExpr>>(data);
            auto new_and = std::make_unique<AndExpr>();
            new_and->left = andExpr->left->Clone();
            new_and->right = andExpr->right->Clone();
            expr->data = std::move(new_and);
        } else if (type == ExpressionType::OR) {
            const auto& orExpr = std::get<std::unique_ptr<OrExpr>>(data);
            auto new_or = std::make_unique<OrExpr>();
            new_or->left = orExpr->left->Clone();
            new_or->right = orExpr->right->Clone();
            expr->data = std::move(new_or);
        } else if (type == ExpressionType::AGGREGATION) {
            expr->data = std::get<Aggregation>(data);
        }
        return expr;
    }
    
    static std::unique_ptr<Expression> MakeAggregation(AggregationType type, const std::string& col_name) {
        auto expr = std::make_unique<Expression>();
        expr->type = ExpressionType::AGGREGATION;
        expr->data = Aggregation{type, col_name};
        return expr;
    }
};

// ============================================================================
// Column Definition (for CREATE TABLE)
// ============================================================================

struct ColumnDef {
    std::string name;
    DataType type;
    uint32_t length;  // For VARCHAR
    bool nullable;
    bool primary_key;
    
    ColumnDef() : type(DataType::INVALID), length(0), nullable(true), primary_key(false) {}
};

// ============================================================================
// Statement AST Nodes
// ============================================================================

struct SelectStmt {
    std::vector<std::string> columns;  // Empty = SELECT *
    std::vector<std::string> tables;
    std::unique_ptr<Expression> where_clause;
    
    // Group By
    std::vector<std::string> group_by;
    std::unique_ptr<Expression> having;
    
    // Order By
    struct OrderBy {
        std::string column;
        bool ascending = true;
    };
    std::vector<OrderBy> order_by;
    
    // Limit
    int limit = -1;
    
    bool is_explain;
    
    SelectStmt() : is_explain(false) {}
};

struct InsertStmt {
    std::string table_name;
    std::vector<std::string> columns;  // Optional column list
    std::vector<Value> values;
};

struct CreateTableStmt {
    std::string table_name;
    std::vector<ColumnDef> columns;
};

struct CreateIndexStmt {
    std::string index_name;
    std::string table_name;
    std::vector<std::string> columns;
};

struct DeleteStmt {
    std::string table_name;
    std::unique_ptr<Expression> where_clause;
};

struct SetClause {
    std::string column_name;
    Value value;
};

struct UpdateStmt {
    std::string table_name;
    std::vector<SetClause> set_clauses;
    std::unique_ptr<Expression> where_clause;
};

// ============================================================================
// Top-level Statement
// ============================================================================

struct Statement {
    StatementType type;
    std::variant<
        std::unique_ptr<SelectStmt>,
        std::unique_ptr<InsertStmt>,
        std::unique_ptr<DeleteStmt>,
        std::unique_ptr<UpdateStmt>,
        std::unique_ptr<CreateTableStmt>,
        std::unique_ptr<CreateIndexStmt>
    > data;
    
    Statement() : type(StatementType::INVALID) {}
};

}  // namespace minidb
