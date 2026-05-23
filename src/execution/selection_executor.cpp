#include "execution/selection_executor.h"

namespace minidb {

SelectionExecutor::SelectionExecutor(ExecutorPtr child, const Expression* predicate)
    : child_(std::move(child))
    , predicate_(predicate) {}

void SelectionExecutor::Open() {
    child_->Open();
}

bool SelectionExecutor::Next(Tuple* tuple) {
    while (child_->Next(tuple)) {
        if (EvaluatePredicate(*tuple)) {
            return true;
        }
    }
    return false;
}

void SelectionExecutor::Close() {
    child_->Close();
}

bool SelectionExecutor::EvaluatePredicate(const Tuple& tuple) {
    if (!predicate_) {
        return true;  // No predicate means all rows pass
    }
    
    Value result = EvaluateExpression(predicate_, tuple);
    return result.IsTrue();
}

Value SelectionExecutor::EvaluateExpression(const Expression* expr, 
                                            const Tuple& tuple) {
    switch (expr->type) {
        case ExpressionType::COLUMN_REF: {
            const auto& col = std::get<ColumnRef>(expr->data);
            const Schema& schema = child_->GetOutputSchema();
            int idx = schema.GetColumnIndex(col.column_name);
            if (idx >= 0) {
                return tuple.GetValue(static_cast<ColumnID>(idx));
            }
            return Value();  // NULL for missing column
        }
        
        case ExpressionType::CONSTANT:
            return std::get<Constant>(expr->data).value;
        
        case ExpressionType::COMPARISON: {
            const auto& comp = std::get<std::unique_ptr<Comparison>>(expr->data);
            Value left = EvaluateExpression(comp->left.get(), tuple);
            Value right = EvaluateExpression(comp->right.get(), tuple);
            bool result = CompareValues(left, comp->op, right);
            return Value(result);
        }
        
        case ExpressionType::AND: {
            const auto& andExpr = std::get<std::unique_ptr<AndExpr>>(expr->data);
            Value left = EvaluateExpression(andExpr->left.get(), tuple);
            if (!left.IsTrue()) return Value(false);
            return EvaluateExpression(andExpr->right.get(), tuple);
        }
        
        case ExpressionType::OR: {
            const auto& orExpr = std::get<std::unique_ptr<OrExpr>>(expr->data);
            Value left = EvaluateExpression(orExpr->left.get(), tuple);
            if (left.IsTrue()) return Value(true);
            return EvaluateExpression(orExpr->right.get(), tuple);
        }
        
        default:
            return Value();
    }
}

bool SelectionExecutor::CompareValues(const Value& left, ComparisonOp op, 
                                      const Value& right) {
    // Special handling for IS NULL / IS NOT NULL checks 
    // They must proceed even if operands are NULL
    if (op == ComparisonOp::IS_NULL || op == ComparisonOp::IS_NOT_NULL) {
        return left.Compare(right, op);
    }
    
    // For other operators, if any operand is NULL, result is NULL (treated as false)
    if (left.IsNull() || right.IsNull()) {
        return false;
    }
    return left.Compare(right, op);
}

}  // namespace minidb
