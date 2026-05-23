#pragma once

#include "common/types.h"
#include "common/rid.h"
#include "common/value.h"
#include "common/buffer_pool.h"
#include "common/page.h"
#include <string>
#include <vector>
#include <optional>

namespace minidb {

/**
 * @brief B+ Tree page types
 */
enum class BPlusTreePageType : uint8_t {
    INVALID_PAGE = 0,
    LEAF_PAGE = 1,
    INTERNAL_PAGE = 2
};

/**
 * @brief B+ Tree page header (common to internal and leaf nodes)
 */
struct BPlusTreePageHeader {
    BPlusTreePageType page_type;
    uint16_t size;              // Current number of keys
    uint16_t max_size;          // Maximum number of keys
    PageID parent_page_id;
    
    static constexpr size_t SIZE = 12;
};

// ============================================================================
// B+ Tree Internal Page
// ============================================================================

/**
 * @brief Internal node of B+ Tree
 * 
 * Stores keys and child pointers.
 * Layout: | Header | Key1 | Ptr0 | Key2 | Ptr1 | ... | KeyN | PtrN-1 |
 * 
 * For N keys, there are N+1 child pointers.
 */
class BPlusTreeInternalPage {
public:
    // Initialize page
    static void Init(Page* page, uint16_t max_size);
    
    // Getters
    static BPlusTreePageType GetPageType(const Page* page);
    static uint16_t GetSize(const Page* page);
    static uint16_t GetMaxSize(const Page* page);
    static PageID GetParentPageId(const Page* page);
    
    // Setters
    static void SetParentPageId(Page* page, PageID parent_id);
    
    // Key/Pointer operations
    static Value GetKey(const Page* page, int index);
    static void SetKey(Page* page, int index, const Value& key);
    static PageID GetPointer(const Page* page, int index);
    static void SetPointer(Page* page, int index, PageID page_id);
    
    // Search: find child pointer for given key
    static PageID Lookup(const Page* page, const Value& key);
    
    // Insert a key-pointer pair
    static bool Insert(Page* page, const Value& key, PageID left_child, PageID right_child);
    
    // Get insert position for a key
    static int GetInsertPosition(const Page* page, const Value& key);
    
    // Check if full
    static bool IsFull(const Page* page);
    
    // Split the page
    static Value Split(Page* page, Page* new_page);

private:
    static BPlusTreePageHeader* GetHeader(Page* page);
    static const BPlusTreePageHeader* GetHeader(const Page* page);
    static char* GetDataStart(Page* page);
    static const char* GetDataStart(const Page* page);
};

// ============================================================================
// B+ Tree Leaf Page  
// ============================================================================

/**
 * @brief Leaf node of B+ Tree
 * 
 * Stores key-value pairs (key → RID).
 * Leaves are linked for range scans.
 */
class BPlusTreeLeafPage {
public:
    // Initialize page
    static void Init(Page* page, uint16_t max_size);
    
    // Getters
    static BPlusTreePageType GetPageType(const Page* page);
    static uint16_t GetSize(const Page* page);
    static uint16_t GetMaxSize(const Page* page);
    static PageID GetParentPageId(const Page* page);
    static PageID GetNextPageId(const Page* page);
    
    // Setters
    static void SetParentPageId(Page* page, PageID parent_id);
    static void SetNextPageId(Page* page, PageID next_id);
    
    // Key/RID operations
    static Value GetKey(const Page* page, int index);
    static void SetKey(Page* page, int index, const Value& key);
    static RID GetRID(const Page* page, int index);
    static void SetRID(Page* page, int index, const RID& rid);
    
    // Lookup: find RID for exact key match
    static std::optional<RID> Lookup(const Page* page, const Value& key);
    
    // Insert a key-RID pair
    static bool Insert(Page* page, const Value& key, const RID& rid);
    
    // Delete a key
    static bool Delete(Page* page, const Value& key);
    
    // Get insert position
    static int GetInsertPosition(const Page* page, const Value& key);
    
    // Check if full
    static bool IsFull(const Page* page);
    
    // Split the page
    static Value Split(Page* page, Page* new_page);
    
    // Find key >= given key (for range scan start)
    static int FindFirstGreaterOrEqual(const Page* page, const Value& key);

private:
    static BPlusTreePageHeader* GetHeader(Page* page);
    static const BPlusTreePageHeader* GetHeader(const Page* page);
    
    // Extra fields for leaf: next page pointer
    static constexpr size_t NEXT_PAGE_OFFSET = BPlusTreePageHeader::SIZE;
    static constexpr size_t DATA_START = NEXT_PAGE_OFFSET + sizeof(PageID);
    
    static char* GetDataStart(Page* page);
    static const char* GetDataStart(const Page* page);
};

// ============================================================================
// B+ Tree
// ============================================================================

class BPlusTreeIterator;

/**
 * @brief Disk-based B+ Tree index
 * 
 * Features:
 * - Variable-length key comparison
 * - Leaf linking for range scans
 * - Concurrent-safe operations (page-level locking via buffer pool)
 * 
 * Oracle Parallel: Similar to Oracle B-Tree indexes
 */
class BPlusTree {
public:
    BPlusTree(BufferPoolManager* buffer_pool, const std::string& filename,
              DataType key_type, size_t leaf_max_size = 128, 
              size_t internal_max_size = 128);
    ~BPlusTree();
    
    // ========================================================================
    // Point Operations
    // ========================================================================
    
    /**
     * Insert a key-RID pair into the tree
     */
    bool Insert(const Value& key, const RID& rid);
    
    /**
     * Delete a key from the tree
     */
    bool Delete(const Value& key);
    
    /**
     * Search for an exact key match
     * @return RID if found, empty optional if not
     */
    std::optional<RID> Search(const Value& key);
    
    // ========================================================================
    // Range Operations
    // ========================================================================
    
    /**
     * Create an iterator for range scan
     * @param start_key Start of range (inclusive)
     * @param end_key End of range (exclusive)
     */
    BPlusTreeIterator RangeScan(const Value& start_key, const Value& end_key);
    
    /**
     * Create an iterator for scan from key to end
     */
    BPlusTreeIterator ScanFrom(const Value& start_key);
    
    /**
     * Create an iterator for full scan
     */
    BPlusTreeIterator FullScan();
    
    // ========================================================================
    // Statistics
    // ========================================================================
    
    // Get tree height
    int GetHeight() const { return height_; }
    
    // Get number of leaf pages (for cost estimation)
    PageID GetLeafPageCount() const { return leaf_count_; }
    
    // Check if tree is empty
    bool IsEmpty() const { return root_page_id_ == INVALID_PAGE_ID; }

private:
    BufferPoolManager* buffer_pool_;
    std::string filename_;
    DataType key_type_;
    
    PageID root_page_id_;
    size_t leaf_max_size_;
    size_t internal_max_size_;
    
    int height_;
    PageID leaf_count_;
    
    // Find the leaf page that would contain the key
    PageID FindLeafPage(const Value& key);
    
    // Insert into leaf, potentially causing splits up the tree
    bool InsertIntoLeaf(Page* leaf_page, const Value& key, const RID& rid);
    
    // Insert into parent after child split
    void InsertIntoParent(Page* old_page, const Value& key, Page* new_page);
    
    // Create new root after root split
    void CreateNewRoot(Page* old_root, const Value& key, Page* new_child);
    
    // Allocate a new page
    PageID AllocateNewPage();
};

// ============================================================================
// B+ Tree Iterator
// ============================================================================

/**
 * @brief Iterator for B+ Tree range scans
 */
class BPlusTreeIterator {
public:
    BPlusTreeIterator(BufferPoolManager* buffer_pool, const std::string& filename,
                      PageID start_page, int start_index,
                      const Value& end_key, bool has_end_key);
    
    bool HasNext();
    std::pair<Value, RID> Next();
    void End();

private:
    BufferPoolManager* buffer_pool_;
    std::string filename_;
    
    PageID current_page_id_;
    int current_index_;
    
    Value end_key_;
    bool has_end_key_;
    bool finished_;
    
    void AdvanceToNext();
};

}  // namespace minidb
