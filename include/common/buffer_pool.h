#pragma once

#include "common/types.h"
#include "common/page.h"
#include "common/file_manager.h"
#include <unordered_map>
#include <list>
#include <vector>
#include <mutex>
#include <memory>
#include <string>

namespace minidb {

/**
 * @brief Buffer Pool Manager with LRU eviction
 * 
 * Manages a pool of in-memory pages, fetching from disk as needed
 * and evicting using LRU (Least Recently Used) policy.
 * 
 * Oracle Parallel: Similar to Oracle's buffer cache (SGA)
 */
class BufferPoolManager {
public:
    /**
     * Create a buffer pool manager
     * @param pool_size Number of pages in the pool
     * @param file_manager Pointer to the file manager for disk I/O
     */
    BufferPoolManager(size_t pool_size, FileManager* file_manager);
    
    ~BufferPoolManager();
    
    // Disable copy
    BufferPoolManager(const BufferPoolManager&) = delete;
    BufferPoolManager& operator=(const BufferPoolManager&) = delete;
    
    // ========================================================================
    // Page Operations
    // ========================================================================
    
    /**
     * Fetch a page from the buffer pool
     * If not in pool, reads from disk and may evict another page
     * @param filename File containing the page
     * @param page_id Page to fetch
     * @return Pointer to the page, or nullptr if failed
     */
    Page* FetchPage(const std::string& filename, PageID page_id);
    
    /**
     * Unpin a page (decrement reference count)
     * @param filename File containing the page
     * @param page_id Page to unpin
     * @param is_dirty Whether the page was modified
     * @return true if successful
     */
    bool UnpinPage(const std::string& filename, PageID page_id, bool is_dirty);
    
    /**
     * Create a new page in a file
     * @param filename File to create page in
     * @param page_id Output parameter for new page ID
     * @return Pointer to the new page
     */
    Page* NewPage(const std::string& filename, PageID* page_id);
    
    /**
     * Delete a page from a file
     * @param filename File containing the page
     * @param page_id Page to delete
     * @return true if successful
     */
    bool DeletePage(const std::string& filename, PageID page_id);
    
    /**
     * Flush a specific page to disk
     */
    bool FlushPage(const std::string& filename, PageID page_id);
    
    /**
     * Flush all pages of a file
     */
    void FlushFile(const std::string& filename);
    
    /**
     * Flush all dirty pages
     */
    void FlushAll();
    
    // ========================================================================
    // Statistics
    // ========================================================================
    
    size_t GetPoolSize() const { return pool_size_; }
    size_t GetFreeFrameCount();
    
    // Hit rate statistics
    double GetHitRate() const {
        uint64_t total = hit_count_ + miss_count_;
        return total == 0 ? 0.0 : static_cast<double>(hit_count_) / total;
    }
    
    uint64_t GetHitCount() const { return hit_count_; }
    uint64_t GetMissCount() const { return miss_count_; }
    
    void ResetStats() {
        hit_count_ = 0;
        miss_count_ = 0;
    }

private:
    // Pool configuration
    size_t pool_size_;
    FileManager* file_manager_;
    
    // Page storage
    std::vector<std::unique_ptr<Page>> pages_;
    
    // Free frame list
    std::list<FrameID> free_list_;
    
    // LRU list (most recently used at front)
    std::list<FrameID> lru_list_;
    
    // Map from (filename, page_id) to frame_id
    struct PageKey {
        std::string filename;
        PageID page_id;
        
        bool operator==(const PageKey& other) const {
            return filename == other.filename && page_id == other.page_id;
        }
    };
    
    struct PageKeyHash {
        size_t operator()(const PageKey& key) const {
            return std::hash<std::string>()(key.filename) ^ 
                   (std::hash<PageID>()(key.page_id) << 1);
        }
    };
    
    std::unordered_map<PageKey, FrameID, PageKeyHash> page_table_;
    
    // Map from frame_id to LRU list iterator
    std::unordered_map<FrameID, std::list<FrameID>::iterator> lru_map_;
    
    // Map from frame_id to page key
    std::unordered_map<FrameID, PageKey> frame_to_key_;
    
    // Synchronization
    std::mutex latch_;
    
    // Statistics
    uint64_t hit_count_ = 0;
    uint64_t miss_count_ = 0;
    
    // ========================================================================
    // Private Methods
    // ========================================================================
    
    /**
     * Get a free frame, evicting if necessary
     * @return Frame ID, or INVALID_FRAME_ID if all pinned
     */
    FrameID GetFreeFrame();
    
    /**
     * Evict a page using LRU policy
     * @return Frame ID of evicted page
     */
    FrameID EvictPage();
    
    /**
     * Update LRU position for a frame
     */
    void UpdateLRU(FrameID frame_id);
    
    /**
     * Remove from LRU list
     */
    void RemoveFromLRU(FrameID frame_id);
};

}  // namespace minidb
