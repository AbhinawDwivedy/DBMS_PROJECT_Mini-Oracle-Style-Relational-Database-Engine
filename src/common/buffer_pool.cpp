#include "common/buffer_pool.h"
#include <algorithm>

namespace minidb {

BufferPoolManager::BufferPoolManager(size_t pool_size, FileManager* file_manager)
    : pool_size_(pool_size), file_manager_(file_manager) {
    
    // Initialize page pool
    pages_.reserve(pool_size_);
    for (size_t i = 0; i < pool_size_; ++i) {
        pages_.push_back(std::make_unique<Page>());
    }
    
    // Initialize free list with all frames
    for (FrameID i = 0; i < pool_size_; ++i) {
        free_list_.push_back(i);
    }
}

BufferPoolManager::~BufferPoolManager() {
    FlushAll();
}

Page* BufferPoolManager::FetchPage(const std::string& filename, PageID page_id) {
    std::lock_guard<std::mutex> lock(latch_);
    
    PageKey key{filename, page_id};
    
    // Check if page is already in buffer pool
    auto it = page_table_.find(key);
    if (it != page_table_.end()) {
        FrameID frame_id = it->second;
        pages_[frame_id]->Pin();
        UpdateLRU(frame_id);
        ++hit_count_;
        return pages_[frame_id].get();
    }
    
    // Page not in pool - need to fetch from disk
    ++miss_count_;
    
    // Get a free frame
    FrameID frame_id = GetFreeFrame();
    if (frame_id == INVALID_FRAME_ID) {
        return nullptr;  // All pages pinned
    }
    
    // Read page from disk
    Page& page = *pages_[frame_id];
    if (!file_manager_->ReadPage(filename, page_id, page.GetData())) {
        // Read failed - return frame to free list
        free_list_.push_back(frame_id);
        return nullptr;
    }
    
    // Set up page metadata
    page.SetPageId(page_id);
    page.Pin();
    page.SetDirty(false);
    
    // Update mappings
    page_table_[key] = frame_id;
    frame_to_key_[frame_id] = key;
    UpdateLRU(frame_id);
    
    return &page;
}

bool BufferPoolManager::UnpinPage(const std::string& filename, PageID page_id, bool is_dirty) {
    std::lock_guard<std::mutex> lock(latch_);
    
    PageKey key{filename, page_id};
    
    auto it = page_table_.find(key);
    if (it == page_table_.end()) {
        return false;  // Page not in pool
    }
    
    FrameID frame_id = it->second;
    Page& page = *pages_[frame_id];
    
    if (page.GetPinCount() <= 0) {
        return false;  // Already unpinned
    }
    
    page.Unpin();
    
    if (is_dirty) {
        page.SetDirty(true);
    }
    
    return true;
}

Page* BufferPoolManager::NewPage(const std::string& filename, PageID* page_id) {
    std::lock_guard<std::mutex> lock(latch_);
    
    // Get a free frame
    FrameID frame_id = GetFreeFrame();
    if (frame_id == INVALID_FRAME_ID) {
        return nullptr;
    }
    
    // Allocate new page on disk
    *page_id = file_manager_->AllocatePage(filename);
    if (*page_id == INVALID_PAGE_ID) {
        free_list_.push_back(frame_id);
        return nullptr;
    }
    
    // Initialize the page
    Page& page = *pages_[frame_id];
    page.Reset();
    page.SetPageId(*page_id);
    page.Pin();
    page.SetDirty(true);  // New page needs to be written
    
    // Update mappings
    PageKey key{filename, *page_id};
    page_table_[key] = frame_id;
    frame_to_key_[frame_id] = key;
    UpdateLRU(frame_id);
    
    return &page;
}

bool BufferPoolManager::DeletePage(const std::string& filename, PageID page_id) {
    std::lock_guard<std::mutex> lock(latch_);
    
    PageKey key{filename, page_id};
    
    auto it = page_table_.find(key);
    if (it == page_table_.end()) {
        return true;  // Not in pool, nothing to do
    }
    
    FrameID frame_id = it->second;
    Page& page = *pages_[frame_id];
    
    if (page.GetPinCount() > 0) {
        return false;  // Cannot delete pinned page
    }
    
    // Remove from mappings
    page_table_.erase(it);
    frame_to_key_.erase(frame_id);
    RemoveFromLRU(frame_id);
    
    // Reset page and add frame to free list
    page.Reset();
    free_list_.push_back(frame_id);
    
    return true;
}

bool BufferPoolManager::FlushPage(const std::string& filename, PageID page_id) {
    std::lock_guard<std::mutex> lock(latch_);
    
    PageKey key{filename, page_id};
    
    auto it = page_table_.find(key);
    if (it == page_table_.end()) {
        return false;
    }
    
    FrameID frame_id = it->second;
    Page& page = *pages_[frame_id];
    
    if (page.IsDirty()) {
        if (!file_manager_->WritePage(filename, page_id, page.GetData())) {
            return false;
        }
        page.SetDirty(false);
    }
    
    return true;
}

void BufferPoolManager::FlushFile(const std::string& filename) {
    std::lock_guard<std::mutex> lock(latch_);
    
    for (auto& [key, frame_id] : page_table_) {
        if (key.filename == filename) {
            Page& page = *pages_[frame_id];
            if (page.IsDirty()) {
                file_manager_->WritePage(key.filename, key.page_id, page.GetData());
                page.SetDirty(false);
            }
        }
    }
    
    file_manager_->FlushFile(filename);
}

void BufferPoolManager::FlushAll() {
    std::lock_guard<std::mutex> lock(latch_);
    
    for (auto& [key, frame_id] : page_table_) {
        Page& page = *pages_[frame_id];
        if (page.IsDirty()) {
            file_manager_->WritePage(key.filename, key.page_id, page.GetData());
            page.SetDirty(false);
        }
    }
    
    file_manager_->FlushAll();
}

size_t BufferPoolManager::GetFreeFrameCount() {
    std::lock_guard<std::mutex> lock(latch_);
    return free_list_.size();
}

FrameID BufferPoolManager::GetFreeFrame() {
    // First, check free list
    if (!free_list_.empty()) {
        FrameID frame_id = free_list_.front();
        free_list_.pop_front();
        return frame_id;
    }
    
    // No free frames - need to evict
    return EvictPage();
}

FrameID BufferPoolManager::EvictPage() {
    // Find an unpinned page using LRU
    for (auto it = lru_list_.rbegin(); it != lru_list_.rend(); ++it) {
        FrameID frame_id = *it;
        Page& page = *pages_[frame_id];
        
        if (page.GetPinCount() == 0) {
            // Found evictable page
            
            // Flush if dirty
            if (page.IsDirty()) {
                auto key_it = frame_to_key_.find(frame_id);
                if (key_it != frame_to_key_.end()) {
                    file_manager_->WritePage(
                        key_it->second.filename, 
                        key_it->second.page_id, 
                        page.GetData()
                    );
                }
            }
            
            // Remove from page table
            auto key_it = frame_to_key_.find(frame_id);
            if (key_it != frame_to_key_.end()) {
                page_table_.erase(key_it->second);
                frame_to_key_.erase(key_it);
            }
            
            // Remove from LRU
            RemoveFromLRU(frame_id);
            
            // Reset page
            page.Reset();
            
            return frame_id;
        }
    }
    
    // All pages pinned
    return INVALID_FRAME_ID;
}

void BufferPoolManager::UpdateLRU(FrameID frame_id) {
    // Remove from current position
    RemoveFromLRU(frame_id);
    
    // Add to front (most recently used)
    lru_list_.push_front(frame_id);
    lru_map_[frame_id] = lru_list_.begin();
}

void BufferPoolManager::RemoveFromLRU(FrameID frame_id) {
    auto it = lru_map_.find(frame_id);
    if (it != lru_map_.end()) {
        lru_list_.erase(it->second);
        lru_map_.erase(it);
    }
}

}  // namespace minidb
