#include "execution/projection_executor.h"

namespace minidb {

ProjectionExecutor::ProjectionExecutor(ExecutorPtr child, 
                                       std::vector<ColumnID> columns,
                                       const Schema& output_schema)
    : child_(std::move(child))
    , columns_(std::move(columns))
    , output_schema_(output_schema) {}

void ProjectionExecutor::Open() {
    child_->Open();
}

bool ProjectionExecutor::Next(Tuple* tuple) {
    Tuple child_tuple;
    
    if (!child_->Next(&child_tuple)) {
        return false;
    }
    
    // Project only selected columns
    std::vector<Value> values;
    values.reserve(columns_.size());
    
    for (ColumnID col_idx : columns_) {
        values.push_back(child_tuple.GetValue(col_idx));
    }
    
    *tuple = Tuple(std::move(values));
    tuple->SetRID(child_tuple.GetRID());
    
    return true;
}

void ProjectionExecutor::Close() {
    child_->Close();
}

}  // namespace minidb
