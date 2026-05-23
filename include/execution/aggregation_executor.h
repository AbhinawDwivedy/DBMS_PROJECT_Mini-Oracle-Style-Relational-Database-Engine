#pragma once

#include "execution/executor.h"
#include "parser/ast.h"
#include <unordered_map>
#include <vector>
#include <string>

namespace minidb {

class AggregationExecutor : public Executor {
public:
    AggregationExecutor(ExecutorPtr child, 
                       const std::vector<std::string>& group_by,
                       const std::unique_ptr<Expression>& having,
                       const std::vector<Expression*>& aggregations);

    void Open() override;
    bool Next(Tuple* tuple) override;
    void Close() override;
    const Schema& GetOutputSchema() const override { return output_schema_; }
    void Reset() override { Open(); }

private:
    struct AggState {
        int64_t count = 0;
        double sum = 0.0;
        double min_val = 1e9; // Simplified
        double max_val = -1e9; // Simplified
        // Add more as needed
        std::vector<Value> group_values;
    };

    // Evaluate grouping key for a tuple
    std::string MakeKey(const Tuple& tuple, const Schema& schema);
    
    // Update aggregation state for a tuple
    void UpdateState(AggState& state, const Tuple& tuple, const Schema& schema);
    
    // Generate output tuple from state
    Tuple MakeOutputTuple(const AggState& state);

    ExecutorPtr child_;
    std::vector<std::string> group_by_;
    // We store raw pointers to expressions owned by the SelectStmt
    // In a real DB, we'd copy or use shared_ptr
    const Expression* having_; 
    std::vector<const Expression*> aggregations_;
    
    Schema output_schema_;
    std::unordered_map<std::string, AggState> hash_table_;
    std::unordered_map<std::string, AggState>::iterator cursor_;
    bool is_open_;
};

}  // namespace minidb
