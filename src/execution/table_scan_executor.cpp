#include "execution/table_scan_executor.h"

namespace minidb {

TableScanExecutor::TableScanExecutor(HeapFile* heap_file)
    : heap_file_(heap_file)
    , started_(false) {}

void TableScanExecutor::Open() {
    started_ = false;
}

bool TableScanExecutor::Next(Tuple* tuple) {
    if (!started_) {
        // Get first RID
        current_rid_ = heap_file_->GetFirstRID();
        started_ = true;
    } else {
        // Get next RID
        current_rid_ = heap_file_->GetNextRID(current_rid_);
    }
    
    // Check if exhausted
    if (!current_rid_.IsValid()) {
        return false;
    }
    
    // Read the tuple
    if (!heap_file_->GetTuple(current_rid_, tuple)) {
        // Try to get next on failure
        return Next(tuple);
    }
    
    tuple->SetRID(current_rid_);
    return true;
}

void TableScanExecutor::Close() {
    started_ = false;
}

void TableScanExecutor::Reset() {
    started_ = false;
}

}  // namespace minidb
