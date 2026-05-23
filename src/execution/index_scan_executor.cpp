#include "execution/index_scan_executor.h"

namespace minidb {

IndexScanExecutor::IndexScanExecutor(BPlusTree* index, HeapFile* heap_file,
                                     const Value& search_key)
    : index_(index)
    , heap_file_(heap_file)
    , start_key_(search_key)
    , has_end_key_(false)
    , is_point_lookup_(true)
    , done_(false) {}

IndexScanExecutor::IndexScanExecutor(BPlusTree* index, HeapFile* heap_file,
                                     const Value& start_key, const Value& end_key)
    : index_(index)
    , heap_file_(heap_file)
    , start_key_(start_key)
    , end_key_(end_key)
    , has_end_key_(true)
    , is_point_lookup_(false)
    , done_(false) {}

void IndexScanExecutor::Open() {
    done_ = false;
    // iterator_ = index_->ScanFrom(start_key_); // Assuming ScanFrom is the intent for point/start
    // Actually, constructor sets is_point_lookup_ etc.
    // If point lookup, we want ScanFrom(start_key_).
    // If range, also starts at start_key.
    iterator_ = index_->ScanFrom(start_key_);
}

bool IndexScanExecutor::Next(Tuple* tuple) {
    if (done_ || !iterator_) {
        return false;
    }
    
    while (iterator_->HasNext()) {
        auto [key, rid] = iterator_->Next();
        
        // Check if we've exceeded the range
        if (has_end_key_ && key.Compare(end_key_, ComparisonOp::GREATER_THAN)) {
            done_ = true;
            return false;
        }
        
        // For point lookup, check exact match
        if (is_point_lookup_ && key.Compare(start_key_, ComparisonOp::NOT_EQUAL)) {
            done_ = true;
            return false;
        }
        
        // Fetch tuple from heap file
        if (heap_file_->GetTuple(rid, tuple)) {
            tuple->SetRID(rid);
            return true;
        }
        // If tuple not found, continue to next
    }
    
    done_ = true;
    return false;
}

void IndexScanExecutor::Close() {
    iterator_.reset();
    done_ = false;
}

void IndexScanExecutor::Reset() {
    Close();
    Open();
}

}  // namespace minidb
