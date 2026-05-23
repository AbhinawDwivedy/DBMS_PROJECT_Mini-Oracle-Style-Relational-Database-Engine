#pragma once

#include "execution/executor.h"
#include "parser/ast.h"

namespace minidb {

/**
 * @brief Selection Executor (Filter)
 * 
 * Applies a predicate to filter tuples from child executor.
 */
class SelectionExecutor : public Executor {
public:
    SelectionExecutor(ExecutorPtr child, const Expression* predicate);
    
    void Open() override;
    bool Next(Tuple* tuple) override;
    void Close() override;
    
    const Schema& GetOutputSchema() const override { return child_->GetOutputSchema(); }

private:
    ExecutorPtr child_;
    const Expression* predicate_;
    
    /**
     * Evaluate predicate against a tuple
     */
    bool EvaluatePredicate(const Tuple& tuple);
    
    /**
     * Evaluate an expression
     */
    Value EvaluateExpression(const Expression* expr, const Tuple& tuple);
    
    /**
     * Compare two values
     */
    bool CompareValues(const Value& left, ComparisonOp op, const Value& right);
};

}  // namespace minidb
