#pragma once

#include "common/types.h"
#include "common/page.h"
#include "common/rid.h"
#include <cstring>
#include <vector>

namespace minidb {

/**
 * @brief Slotted Page Format for variable-length records
 * 
 * Page Layout:
 * +------------------------------------------+
 * | Header (12 bytes)                        |
 * +------------------------------------------+
 * | Slot Directory (grows downward)          |
 * | Slot[0], Slot[1], ... Slot[n-1]          |
 * +------------------------------------------+
 * |                                          |
 * |          Free Space                      |
 * |                                          |
 * +------------------------------------------+
 * | Record Data (grows upward from bottom)   |
 * +------------------------------------------+
 * 
 * This design allows records to be relocated within a page
 * without changing their RID (PageID, SlotID).
 * 
 * Oracle Parallel: Similar to Oracle's block format
 */

// Slot entry in the slot directory
struct Slot {
    uint16_t offset;  // Offset from page start (0 = empty slot)
    uint16_t length;  // Length of record
    
    bool IsEmpty() const { return offset == 0; }
};

// Page header structure
struct SlottedPageHeader {
    uint16_t num_slots;       // Number of slots in directory
    uint16_t num_records;     // Number of actual records
    uint16_t free_space_ptr;  // Pointer to start of free space (end of records)
    uint16_t free_space_end;  // End of free space (start of slot directory)
    PageID next_page;         // Next page in heap file (0 = none)
    
    static constexpr size_t SIZE = 12;
};

class SlottedPage {
public:
    /**
     * Initialize a slotted page (for new pages)
     */
    static void Init(Page* page);
    
    /**
     * Insert a record into the page
     * @param page The page to insert into
     * @param data Record data
     * @param length Record length
     * @param slot_id Output: slot ID of inserted record
     * @return true if successful, false if not enough space
     */
    static bool InsertRecord(Page* page, const char* data, uint16_t length, SlotID* slot_id);
    
    /**
     * Delete a record from the page
     * @param page The page to delete from
     * @param slot_id Slot ID of record to delete
     * @return true if successful
     */
    static bool DeleteRecord(Page* page, SlotID slot_id);
    
    /**
     * Update a record in place (if new data fits)
     * @param page The page
     * @param slot_id Slot ID of record
     * @param data New record data
     * @param length New record length
     * @return true if successful
     */
    static bool UpdateRecord(Page* page, SlotID slot_id, const char* data, uint16_t length);
    
    /**
     * Get a record from the page
     * @param page The page
     * @param slot_id Slot ID of record
     * @param data Output buffer (must be large enough)
     * @param length Output: actual length of record
     * @return true if successful
     */
    static bool GetRecord(const Page* page, SlotID slot_id, char* data, uint16_t* length);
    
    /**
     * Get pointer to record data (for read-only access)
     */
    static const char* GetRecordPtr(const Page* page, SlotID slot_id, uint16_t* length);
    
    /**
     * Get available free space in bytes
     */
    static uint16_t GetFreeSpace(const Page* page);
    
    /**
     * Get number of records in page
     */
    static uint16_t GetNumRecords(const Page* page);
    
    /**
     * Get number of slots (including empty ones)
     */
    static uint16_t GetNumSlots(const Page* page);
    
    /**
     * Check if a slot is valid and contains a record
     */
    static bool IsSlotValid(const Page* page, SlotID slot_id);
    
    /**
     * Get/set next page pointer
     */
    static PageID GetNextPage(const Page* page);
    static void SetNextPage(Page* page, PageID next_page);
    
    /**
     * Compact the page (defragment)
     * Moves all records to be contiguous, maximizing free space
     */
    static void Compact(Page* page);
    
    /**
     * Iterator helper: get first valid slot
     */
    static SlotID GetFirstSlot(const Page* page);
    
    /**
     * Iterator helper: get next valid slot
     */
    static SlotID GetNextSlot(const Page* page, SlotID current);

private:
    // Get header pointer
    static SlottedPageHeader* GetHeader(Page* page);
    static const SlottedPageHeader* GetHeader(const Page* page);
    
    // Get slot array pointer
    static Slot* GetSlots(Page* page);
    static const Slot* GetSlots(const Page* page);
    
    // Calculate slot directory size
    static size_t GetSlotDirectorySize(uint16_t num_slots);
    
    // Find an empty slot or allocate new one
    static SlotID FindOrAllocateSlot(Page* page);
};

}  // namespace minidb
