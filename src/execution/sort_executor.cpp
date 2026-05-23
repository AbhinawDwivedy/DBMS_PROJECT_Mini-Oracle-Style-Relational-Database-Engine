#include "execution/sort_executor.h"

namespace minidb {

void SortExecutor::Open() {
    child_->Open();
    tuples_.clear();
    cursor_ = 0;
    
    Tuple tuple;
    while (child_->Next(&tuple)) {
        tuples_.push_back(tuple);
    }
    
    const Schema& schema = child_->GetOutputSchema();
    
    std::sort(tuples_.begin(), tuples_.end(), 
        [&](const Tuple& a, const Tuple& b) {
            for (const auto& ob : order_by_) {
                int idx = schema.GetColumnIndex(ob.column);
                if (idx == -1) continue;
                
                Value va = a.GetValue(idx);
                Value vb = b.GetValue(idx);
                
                if (va == vb) continue;
                
                if (ob.ascending) {
                    return va < vb;
                } else {
                    return va > vb;
                }
            }
            return false; // Equal
        });
}

bool SortExecutor::Next(Tuple* tuple) {
    if (cursor_ >= tuples_.size()) {
        return false;
    }
    *tuple = tuples_[cursor_++];
    return true;
}

void SortExecutor::Close() {
    child_->Close();
    tuples_.clear();
}

}  // namespace minidb
