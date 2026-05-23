#pragma once

#include "execution/executor.h"
#include "parser/ast.h"

namespace minidb {

/**
 * @brief Nested Loop Join Executor
 * 
 * Performs O(n × m) nested loop join between two tables.
 * For each tuple from outer, scans all tuples from inner.
 */
class NestedLoopJoinExecutor : public Executor {
public:
    NestedLoopJoinExecutor(ExecutorPtr left, ExecutorPtr right,
                           const Expression* join_condition,
                           const Schema& output_schema);
    
    void Open() override;
    bool Next(Tuple* tuple) override;
    void Close() override;
    
    const Schema& GetOutputSchema() const override { return output_schema_; }

private:
    ExecutorPtr left_;
    ExecutorPtr right_;
    const Expression* join_condition_;
    Schema output_schema_;
    
    Tuple left_tuple_;
    bool has_left_tuple_;
    
    /**
     * Combine left and right tuples into output tuple
     */
    void CombineTuples(const Tuple& left, const Tuple& right, Tuple* output);
    
    /**
     * Evaluate join condition
     */
    bool EvaluateJoinCondition(const Tuple& left, const Tuple& right);
};

}  // namespace minidb
