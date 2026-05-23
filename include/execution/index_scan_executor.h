#pragma once

#include "execution/executor.h"
#include "index/bplus_tree.h"
#include "storage/heap_file.h"
#include "common/value.h"

namespace minidb {

/**
 * @brief Index Scan Executor
 * 
 * Uses a B+ Tree index to find qualifying tuples.
 * Supports point lookups and range scans.
 */
class IndexScanExecutor : public Executor {
public:
    /**
     * Create index scan for equality predicate
     */
    IndexScanExecutor(BPlusTree* index, HeapFile* heap_file,
                      const Value& search_key);
    
    /**
     * Create index scan for range predicate
     */
    IndexScanExecutor(BPlusTree* index, HeapFile* heap_file,
                      const Value& start_key, const Value& end_key);
    
    void Open() override;
    bool Next(Tuple* tuple) override;
    void Close() override;
    void Reset() override;
    
    const Schema& GetOutputSchema() const override { return heap_file_->GetSchema(); }

private:
    BPlusTree* index_;
    HeapFile* heap_file_;
    
    Value start_key_;
    Value end_key_;
    bool has_end_key_;
    bool is_point_lookup_;
    
    std::optional<BPlusTreeIterator> iterator_;
    bool done_;
};

}  // namespace minidb
