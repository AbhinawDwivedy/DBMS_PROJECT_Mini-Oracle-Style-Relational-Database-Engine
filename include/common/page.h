#pragma once

#include "common/types.h"
#include <cstring>
#include <atomic>
#include <shared_mutex>

namespace minidb {

/**
 * @brief Page abstraction for buffer pool management
 * 
 * Represents a single page in the buffer pool. Tracks:
 * - Page ID (disk location)
 * - Pin count (number of users)
 * - Dirty flag (needs write-back)
 * - LSN (for recovery)
 */
class Page {
public:
    Page() { Reset(); }
    
    // ========================================================================
    // Data Access
    // ========================================================================
    
    // Get raw data pointer (const)
    const char* GetData() const { return data_; }
    
    // Get raw data pointer (mutable)
    char* GetData() { return data_; }
    
    // ========================================================================
    // Page Metadata
    // ========================================================================
    
    PageID GetPageId() const { return page_id_; }
    void SetPageId(PageID page_id) { page_id_ = page_id; }
    
    // Pin count management
    int GetPinCount() const { return pin_count_.load(); }
    
    void Pin() { pin_count_.fetch_add(1); }
    
    void Unpin() {
        int count = pin_count_.fetch_sub(1);
        if (count <= 0) {
            pin_count_.store(0);
        }
    }
    
    // Dirty flag
    bool IsDirty() const { return is_dirty_; }
    void SetDirty(bool dirty) { is_dirty_ = dirty; }
    
    // LSN for WAL recovery
    LSN GetLSN() const { return lsn_; }
    void SetLSN(LSN lsn) { lsn_ = lsn; }
    
    // ========================================================================
    // Locking
    // ========================================================================
    
    void RLock() { latch_.lock_shared(); }
    void RUnlock() { latch_.unlock_shared(); }
    void WLock() { latch_.lock(); }
    void WUnlock() { latch_.unlock(); }
    
    // ========================================================================
    // Lifecycle
    // ========================================================================
    
    void Reset() {
        page_id_ = INVALID_PAGE_ID;
        pin_count_.store(0);
        is_dirty_ = false;
        lsn_ = INVALID_LSN;
        memset(data_, 0, PAGE_SIZE);
    }
    
    // ========================================================================
    // Size
    // ========================================================================
    
    static constexpr size_t GetPageSize() { return PAGE_SIZE; }

private:
    // Page data - fixed size buffer
    char data_[PAGE_SIZE];
    
    // Page identifier
    PageID page_id_ = INVALID_PAGE_ID;
    
    // Pin count for buffer pool
    std::atomic<int> pin_count_{0};
    
    // Dirty flag
    bool is_dirty_ = false;
    
    // Log Sequence Number (for recovery)
    LSN lsn_ = INVALID_LSN;
    
    // Read-write latch for concurrency
    mutable std::shared_mutex latch_;
};

}  // namespace minidb
