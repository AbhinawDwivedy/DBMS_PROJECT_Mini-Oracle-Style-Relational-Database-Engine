#include "execution/nested_loop_join_executor.h"

namespace minidb {

NestedLoopJoinExecutor::NestedLoopJoinExecutor(ExecutorPtr left, ExecutorPtr right,
                                               const Expression* join_condition,
                                               const Schema& output_schema)
    : left_(std::move(left))
    , right_(std::move(right))
    , join_condition_(join_condition)
    , output_schema_(output_schema)
    , has_left_tuple_(false) {}

void NestedLoopJoinExecutor::Open() {
    left_->Open();
    right_->Open();
    has_left_tuple_ = false;
}

bool NestedLoopJoinExecutor::Next(Tuple* tuple) {
    Tuple right_tuple;
    
    while (true) {
        // If we don't have a left tuple, get one
        if (!has_left_tuple_) {
            if (!left_->Next(&left_tuple_)) {
                return false;  // Left exhausted
            }
            has_left_tuple_ = true;
            right_->Reset();  // Restart right for new left tuple
        }
        
        // Try to get a matching right tuple
        while (right_->Next(&right_tuple)) {
            // Check join condition
            if (EvaluateJoinCondition(left_tuple_, right_tuple)) {
                CombineTuples(left_tuple_, right_tuple, tuple);
                return true;
            }
        }
        
        // Right exhausted for this left tuple, move to next left
        has_left_tuple_ = false;
    }
}

void NestedLoopJoinExecutor::Close() {
    left_->Close();
    right_->Close();
    has_left_tuple_ = false;
}

void NestedLoopJoinExecutor::CombineTuples(const Tuple& left, const Tuple& right, 
                                           Tuple* output) {
    std::vector<Value> values;
    
    // Add all values from left tuple
    const Schema& left_schema = left_->GetOutputSchema();
    for (ColumnID i = 0; i < left_schema.GetColumnCount(); ++i) {
        values.push_back(left.GetValue(i));
    }
    
    // Add all values from right tuple
    const Schema& right_schema = right_->GetOutputSchema();
    for (ColumnID i = 0; i < right_schema.GetColumnCount(); ++i) {
        values.push_back(right.GetValue(i));
    }
    
    *output = Tuple(std::move(values));
}

bool NestedLoopJoinExecutor::EvaluateJoinCondition(const Tuple& left, 
                                                   const Tuple& right) {
    if (!join_condition_) {
        return true;  // Cross join if no condition
    }
    
    // Create combined tuple for evaluation
    Tuple combined;
    CombineTuples(left, right, &combined);
    
    // Create a temporary schema that combines left and right schemas
    std::vector<Column> cols;
    const Schema& left_schema = left_->GetOutputSchema();
    const Schema& right_schema = right_->GetOutputSchema();
    
    for (uint32_t i = 0; i < left_schema.GetColumnCount(); ++i) {
        cols.push_back(left_schema.GetColumn(i));
    }
    for (uint32_t i = 0; i < right_schema.GetColumnCount(); ++i) {
        cols.push_back(right_schema.GetColumn(i));
    }
    Schema combined_schema(cols);
    
    // Evaluate condition
    // We need a helper to evaluate expression against a tuple + schema
    // Since we don't have a static Evaluate method in Expression yet, let's borrow logic from SelectionExecutor
    // OR we can implement a quick evaluator here or in Expression
    
    // Quick evaluator for basic comparisons (A.id = B.id)
    if (join_condition_->type == ExpressionType::COMPARISON) {
        const auto& comp = std::get<std::unique_ptr<Comparison>>(join_condition_->data);
        
        Value v_left, v_right;
        
        // Evaluate Left side
        if (comp->left->type == ExpressionType::COLUMN_REF) {
            const auto& col = std::get<ColumnRef>(comp->left->data);
            int idx = combined_schema.GetColumnIndex(col.column_name);
            if (idx != -1) v_left = combined.GetValue(idx);
        } else if (comp->left->type == ExpressionType::CONSTANT) {
             v_left = std::get<Constant>(comp->left->data).value;
        }
        
        // Evaluate Right side
        if (comp->right->type == ExpressionType::COLUMN_REF) {
            const auto& col = std::get<ColumnRef>(comp->right->data);
            int idx = combined_schema.GetColumnIndex(col.column_name);
            if (idx != -1) v_right = combined.GetValue(idx);
        } else if (comp->right->type == ExpressionType::CONSTANT) {
             v_right = std::get<Constant>(comp->right->data).value;
        }
        
        return v_left.Compare(v_right, comp->op);
    }
    
    return true; // Use default for complex expressions for now (not fully implemented)
}

}  // namespace minidb
