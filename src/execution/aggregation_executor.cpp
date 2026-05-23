#include "execution/aggregation_executor.h"
#include <sstream>
#include <algorithm>

namespace minidb {

AggregationExecutor::AggregationExecutor(ExecutorPtr child, 
                                       const std::vector<std::string>& group_by,
                                       const std::unique_ptr<Expression>& having,
                                       const std::vector<Expression*>& aggregations)
    : child_(std::move(child))
    , group_by_(group_by)
    , having_(having.get())
    , aggregations_(std::vector<const Expression*>(aggregations.begin(), aggregations.end())) 
{
    // Build output schema
    std::vector<Column> cols;
    // 1. Group by columns
    for (const auto& col_name : group_by_) {
        // Simplified: assume generic type or look up from child
        // For now, let's say all group by cols are VARCHAR or Integer based on child?
        // In a real system, we'd look up the column in the child schema
        cols.emplace_back(col_name, DataType::VARCHAR, 255); 
    }
    // 2. Aggregation columns
    for (const auto* expr : aggregations_) {
        // Aggregations usually return Numbers (INT or DOUBLE)
        cols.emplace_back(expr->ToString(), DataType::DOUBLE, 8); 
    }
    output_schema_ = Schema(cols);
}

void AggregationExecutor::Open() {
    child_->Open();
    hash_table_.clear();
    
    Tuple tuple;
    const Schema& child_schema = child_->GetOutputSchema();
    
    while (child_->Next(&tuple)) {
        std::string key = MakeKey(tuple, child_schema);
        AggState& state = hash_table_[key];
        
        // Initialize group values if new
        if (state.count == 0) {
            for (const auto& col_name : group_by_) {
                int idx = child_schema.GetColumnIndex(col_name);
                if (idx != -1) {
                    state.group_values.push_back(tuple.GetValue(idx));
                }
            }
        }
        
        UpdateState(state, tuple, child_schema);
    }
    
    cursor_ = hash_table_.begin();
    is_open_ = true;
}

bool AggregationExecutor::Next(Tuple* tuple) {
    if (!is_open_) return false;
    
    while (cursor_ != hash_table_.end()) {
        const AggState& state = cursor_->second;
        cursor_++;
        
        // Apply HAVING clause here if implemented
        // if (having_ && !Evaluate(having_, state)) continue;
        
        *tuple = MakeOutputTuple(state);
        return true;
    }
    
    return false;
}

void AggregationExecutor::Close() {
    child_->Close();
    is_open_ = false;
}

std::string AggregationExecutor::MakeKey(const Tuple& tuple, const Schema& schema) {
    if (group_by_.empty()) return ""; // Global aggregation
    
    std::stringstream ss;
    for (const auto& col_name : group_by_) {
        int idx = schema.GetColumnIndex(col_name);
        if (idx != -1) {
            ss << tuple.GetValue(idx).ToString() << "|";
        }
    }
    return ss.str();
}

void AggregationExecutor::UpdateState(AggState& state, const Tuple& tuple, const Schema& schema) {
    state.count++;
    
    for (const auto* expr : aggregations_) {
        if (expr->type == ExpressionType::AGGREGATION) {
             const auto& agg = std::get<Aggregation>(expr->data);
             // Get value
             Value val;
             if (agg.column_name == "*") {
                 val = Value(1); // logical 1 for count
             } else {
                 int idx = schema.GetColumnIndex(agg.column_name);
                 if (idx != -1) val = tuple.GetValue(idx);
             }
             
             // Update logic
             if (agg.type == AggregationType::SUM || agg.type == AggregationType::AVG) {
                 // Try parsing as double/int
                 try {
                     // Very simple conversion
                     if (val.GetType() == DataType::INTEGER) state.sum += val.GetAs<int>();
                     else if (val.GetType() == DataType::DOUBLE) state.sum += val.GetAs<double>();
                 } catch (...) {}
             }
             // MIN/MAX logic specific to types... simplified here
        }
    }
}

Tuple AggregationExecutor::MakeOutputTuple(const AggState& state) {
    std::vector<Value> values;
    
    // Group values
    for (const auto& v : state.group_values) {
        values.push_back(v);
    }
    
    // Aggregation values
    for (const auto* expr : aggregations_) {
         if (expr->type == ExpressionType::AGGREGATION) {
             const auto& agg = std::get<Aggregation>(expr->data);
             if (agg.type == AggregationType::COUNT) {
                 values.emplace_back(static_cast<int>(state.count));
             } else if (agg.type == AggregationType::SUM) {
                 values.emplace_back(state.sum);
             } else if (agg.type == AggregationType::AVG) {
                 double avg = state.count > 0 ? state.sum / state.count : 0;
                 values.emplace_back(avg);
             } else {
                 values.emplace_back(0); // Stub for MIN/MAX (MIN_VAL/MAX_VAL)
             }
         }
    }
    
    return Tuple(values);
}

}  // namespace minidb
