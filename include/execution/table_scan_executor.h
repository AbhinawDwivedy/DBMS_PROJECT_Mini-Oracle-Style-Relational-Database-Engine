#pragma once

#include "execution/executor.h"
#include "storage/heap_file.h"

namespace minidb {

/**
 * @brief Table Scan Executor
 * 
 * Performs a sequential scan over a heap file.
 * Reads all tuples from all pages.
 */
class TableScanExecutor : public Executor {
public:
    TableScanExecutor(HeapFile* heap_file);
    
    void Open() override;
    bool Next(Tuple* tuple) override;
    void Close() override;
    void Reset() override;
    
    const Schema& GetOutputSchema() const override { return heap_file_->GetSchema(); }

private:
    HeapFile* heap_file_;
    RID current_rid_;
    bool started_;
};

}  // namespace minidb
