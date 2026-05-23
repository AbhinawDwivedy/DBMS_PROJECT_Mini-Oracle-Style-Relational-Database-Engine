#pragma once

#include "common/types.h"
#include "common/rid.h"
#include "common/buffer_pool.h"
#include "storage/slotted_page.h"
#include "storage/tuple.h"
#include "catalog/schema.h"
#include <string>
#include <vector>

namespace minidb {

/**
 * @brief Heap File for unordered record storage
 * 
 * A heap file stores records in an unordered fashion.
 * Records are inserted into the first page with available space.
 * 
 * Oracle Parallel: Similar to Oracle heap-organized tables
 */
class HeapFile {
public:
    HeapFile(BufferPoolManager* buffer_pool, const std::string& filename, 
             TableID table_id, const Schema& schema);
    ~HeapFile();
    
    // ========================================================================
    // Record Operations
    // ========================================================================
    
    /**
     * Insert a tuple into the heap file
     * @param tuple The tuple to insert
     * @return RID of the inserted record
     */
    RID InsertTuple(const Tuple& tuple);
    
    /**
     * Delete a tuple from the heap file
     * @param rid RID of the tuple to delete
     * @return true if successful
     */
    bool DeleteTuple(const RID& rid);
    
    /**
     * Update a tuple in the heap file
     * @param rid RID of the tuple to update
     * @param new_tuple New tuple data
     * @return true if successful (may fail if new tuple is larger)
     */
    bool UpdateTuple(const RID& rid, const Tuple& new_tuple);
    
    /**
     * Get a tuple by RID
     * @param rid RID of the tuple
     * @param tuple Output tuple
     * @return true if found
     */
    bool GetTuple(const RID& rid, Tuple* tuple);
    
    // ========================================================================
    // Iteration
    // ========================================================================
    
    /**
     * Get RID of first record
     */
    RID GetFirstRID();
    
    /**
     * Get next RID after the given one
     */
    RID GetNextRID(const RID& current);
    
    // ========================================================================
    // Statistics
    // ========================================================================
    
    // Get number of pages in the file
    PageID GetNumPages() const { return num_pages_; }
    
    // Estimate number of records (for cost estimation)
    uint64_t EstimateRecordCount() const;
    
    // Get table ID
    TableID GetTableId() const { return table_id_; }
    
    // Get schema
    const Schema& GetSchema() const { return schema_; }
    
    // ========================================================================
    // File Operations
    // ========================================================================
    
    void Flush();

private:
    BufferPoolManager* buffer_pool_;
    std::string filename_;
    TableID table_id_;
    Schema schema_;
    
    PageID num_pages_;
    PageID first_page_id_;
    
    // Free page list header
    PageID free_page_list_;
    
    /**
     * Find a page with enough space for a record
     * @param size Required space in bytes
     * @return Page ID, or INVALID_PAGE_ID if need new page
     */
    PageID FindPageWithSpace(size_t size);
    
    /**
     * Allocate a new page in the heap file
     */
    PageID AllocateNewPage();
    
    /**
     * Serialize tuple for storage
     */
    std::vector<char> SerializeTuple(const Tuple& tuple);
};

// ============================================================================
// Heap File Iterator
// ============================================================================

class HeapFileIterator {
public:
    HeapFileIterator(HeapFile* heap_file);
    
    void Begin();
    bool HasNext();
    Tuple Next();
    void End();
    
private:
    HeapFile* heap_file_;
    RID current_rid_;
    bool started_;
};

}  // namespace minidb
