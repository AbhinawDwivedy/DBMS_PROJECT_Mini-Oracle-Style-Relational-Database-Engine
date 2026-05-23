#include "index/bplus_tree.h"
#include <algorithm>
#include <cstring>

namespace minidb {

// ============================================================================
// BPlusTreeInternalPage Implementation
// ============================================================================

BPlusTreePageHeader* BPlusTreeInternalPage::GetHeader(Page* page) {
    return reinterpret_cast<BPlusTreePageHeader*>(page->GetData());
}

const BPlusTreePageHeader* BPlusTreeInternalPage::GetHeader(const Page* page) {
    return reinterpret_cast<const BPlusTreePageHeader*>(page->GetData());
}

char* BPlusTreeInternalPage::GetDataStart(Page* page) {
    return page->GetData() + BPlusTreePageHeader::SIZE;
}

const char* BPlusTreeInternalPage::GetDataStart(const Page* page) {
    return page->GetData() + BPlusTreePageHeader::SIZE;
}

void BPlusTreeInternalPage::Init(Page* page, uint16_t max_size) {
    BPlusTreePageHeader* header = GetHeader(page);
    header->page_type = BPlusTreePageType::INTERNAL_PAGE;
    header->size = 0;
    header->max_size = max_size;
    header->parent_page_id = INVALID_PAGE_ID;
    page->SetDirty(true);
}

BPlusTreePageType BPlusTreeInternalPage::GetPageType(const Page* page) {
    return GetHeader(page)->page_type;
}

uint16_t BPlusTreeInternalPage::GetSize(const Page* page) {
    return GetHeader(page)->size;
}

uint16_t BPlusTreeInternalPage::GetMaxSize(const Page* page) {
    return GetHeader(page)->max_size;
}

PageID BPlusTreeInternalPage::GetParentPageId(const Page* page) {
    return GetHeader(page)->parent_page_id;
}

void BPlusTreeInternalPage::SetParentPageId(Page* page, PageID parent_id) {
    GetHeader(page)->parent_page_id = parent_id;
    page->SetDirty(true);
}

// For simplicity, we store fixed-size entries: 8-byte key + 4-byte pointer
// In production, would handle variable-length keys
constexpr size_t INTERNAL_ENTRY_SIZE = 12;  // 8-byte key + 4-byte pointer

Value BPlusTreeInternalPage::GetKey(const Page* page, int index) {
    const char* data = GetDataStart(page) + index * INTERNAL_ENTRY_SIZE;
    int64_t key_val;
    memcpy(&key_val, data, sizeof(key_val));
    return Value(static_cast<int32_t>(key_val));
}

void BPlusTreeInternalPage::SetKey(Page* page, int index, const Value& key) {
    char* data = GetDataStart(page) + index * INTERNAL_ENTRY_SIZE;
    int64_t key_val = key.GetInteger();
    memcpy(data, &key_val, sizeof(key_val));
    page->SetDirty(true);
}

PageID BPlusTreeInternalPage::GetPointer(const Page* page, int index) {
    // Pointer 0 is before first key, Pointer i is after key i-1
    if (index == 0) {
        const char* data = GetDataStart(page) - sizeof(PageID);  // Before first key
        // Actually store first pointer at a fixed location
        const char* first_ptr = page->GetData() + PAGE_SIZE - sizeof(PageID);
        PageID ptr;
        memcpy(&ptr, first_ptr, sizeof(ptr));
        return ptr;
    }
    const char* data = GetDataStart(page) + (index - 1) * INTERNAL_ENTRY_SIZE + 8;
    PageID ptr;
    memcpy(&ptr, data, sizeof(ptr));
    return ptr;
}

void BPlusTreeInternalPage::SetPointer(Page* page, int index, PageID page_id) {
    if (index == 0) {
        char* first_ptr = page->GetData() + PAGE_SIZE - sizeof(PageID);
        memcpy(first_ptr, &page_id, sizeof(page_id));
    } else {
        char* data = GetDataStart(page) + (index - 1) * INTERNAL_ENTRY_SIZE + 8;
        memcpy(data, &page_id, sizeof(page_id));
    }
    page->SetDirty(true);
}

PageID BPlusTreeInternalPage::Lookup(const Page* page, const Value& key) {
    int size = GetSize(page);
    if (size == 0) {
        return GetPointer(page, 0);
    }
    
    // Binary search for the correct child
    int left = 0, right = size - 1;
    while (left <= right) {
        int mid = (left + right) / 2;
        Value mid_key = GetKey(page, mid);
        
        if (key < mid_key) {
            right = mid - 1;
        } else {
            left = mid + 1;
        }
    }
    
    return GetPointer(page, left);
}

bool BPlusTreeInternalPage::IsFull(const Page* page) {
    return GetSize(page) >= GetMaxSize(page);
}

int BPlusTreeInternalPage::GetInsertPosition(const Page* page, const Value& key) {
    int size = GetSize(page);
    int pos = 0;
    while (pos < size && GetKey(page, pos) < key) {
        pos++;
    }
    return pos;
}

bool BPlusTreeInternalPage::Insert(Page* page, const Value& key, 
                                   PageID left_child, PageID right_child) {
    if (IsFull(page)) {
        return false;
    }
    
    BPlusTreePageHeader* header = GetHeader(page);
    int pos = GetInsertPosition(page, key);
    
    // Shift existing entries
    for (int i = header->size; i > pos; --i) {
        SetKey(page, i, GetKey(page, i - 1));
        SetPointer(page, i + 1, GetPointer(page, i));
    }
    
    // Insert new key and pointer
    SetKey(page, pos, key);
    if (header->size == 0) {
        SetPointer(page, 0, left_child);
    }
    SetPointer(page, pos + 1, right_child);
    
    header->size++;
    page->SetDirty(true);
    return true;
}

Value BPlusTreeInternalPage::Split(Page* page, Page* new_page) {
    BPlusTreePageHeader* header = GetHeader(page);
    uint16_t max_size = header->max_size;
    
    // Initialize new page
    Init(new_page, max_size);
    
    int mid = header->size / 2;
    Value mid_key = GetKey(page, mid);
    
    // Move entries after mid to new page
    BPlusTreePageHeader* new_header = GetHeader(new_page);
    SetPointer(new_page, 0, GetPointer(page, mid + 1));
    
    for (int i = mid + 1; i < header->size; ++i) {
        SetKey(new_page, new_header->size, GetKey(page, i));
        SetPointer(new_page, new_header->size + 1, GetPointer(page, i + 1));
        new_header->size++;
    }
    
    header->size = mid;
    page->SetDirty(true);
    new_page->SetDirty(true);
    
    return mid_key;
}

// ============================================================================
// BPlusTreeLeafPage Implementation
// ============================================================================

BPlusTreePageHeader* BPlusTreeLeafPage::GetHeader(Page* page) {
    return reinterpret_cast<BPlusTreePageHeader*>(page->GetData());
}

const BPlusTreePageHeader* BPlusTreeLeafPage::GetHeader(const Page* page) {
    return reinterpret_cast<const BPlusTreePageHeader*>(page->GetData());
}

char* BPlusTreeLeafPage::GetDataStart(Page* page) {
    return page->GetData() + DATA_START;
}

const char* BPlusTreeLeafPage::GetDataStart(const Page* page) {
    return page->GetData() + DATA_START;
}

void BPlusTreeLeafPage::Init(Page* page, uint16_t max_size) {
    BPlusTreePageHeader* header = GetHeader(page);
    header->page_type = BPlusTreePageType::LEAF_PAGE;
    header->size = 0;
    header->max_size = max_size;
    header->parent_page_id = INVALID_PAGE_ID;
    SetNextPageId(page, INVALID_PAGE_ID);
    page->SetDirty(true);
}

BPlusTreePageType BPlusTreeLeafPage::GetPageType(const Page* page) {
    return GetHeader(page)->page_type;
}

uint16_t BPlusTreeLeafPage::GetSize(const Page* page) {
    return GetHeader(page)->size;
}

uint16_t BPlusTreeLeafPage::GetMaxSize(const Page* page) {
    return GetHeader(page)->max_size;
}

PageID BPlusTreeLeafPage::GetParentPageId(const Page* page) {
    return GetHeader(page)->parent_page_id;
}

void BPlusTreeLeafPage::SetParentPageId(Page* page, PageID parent_id) {
    GetHeader(page)->parent_page_id = parent_id;
    page->SetDirty(true);
}

PageID BPlusTreeLeafPage::GetNextPageId(const Page* page) {
    PageID next;
    memcpy(&next, page->GetData() + NEXT_PAGE_OFFSET, sizeof(next));
    return next;
}

void BPlusTreeLeafPage::SetNextPageId(Page* page, PageID next_id) {
    memcpy(page->GetData() + NEXT_PAGE_OFFSET, &next_id, sizeof(next_id));
    page->SetDirty(true);
}

// Leaf entry: 8-byte key + 6-byte RID
constexpr size_t LEAF_ENTRY_SIZE = 14;

Value BPlusTreeLeafPage::GetKey(const Page* page, int index) {
    const char* data = GetDataStart(page) + index * LEAF_ENTRY_SIZE;
    int64_t key_val;
    memcpy(&key_val, data, sizeof(key_val));
    return Value(static_cast<int32_t>(key_val));
}

void BPlusTreeLeafPage::SetKey(Page* page, int index, const Value& key) {
    char* data = GetDataStart(page) + index * LEAF_ENTRY_SIZE;
    int64_t key_val = key.GetInteger();
    memcpy(data, &key_val, sizeof(key_val));
    page->SetDirty(true);
}

RID BPlusTreeLeafPage::GetRID(const Page* page, int index) {
    const char* data = GetDataStart(page) + index * LEAF_ENTRY_SIZE + 8;
    RID rid;
    rid.DeserializeFrom(data);
    return rid;
}

void BPlusTreeLeafPage::SetRID(Page* page, int index, const RID& rid) {
    char* data = GetDataStart(page) + index * LEAF_ENTRY_SIZE + 8;
    rid.SerializeTo(data);
    page->SetDirty(true);
}

std::optional<RID> BPlusTreeLeafPage::Lookup(const Page* page, const Value& key) {
    int size = GetSize(page);
    
    // Binary search
    int left = 0, right = size - 1;
    while (left <= right) {
        int mid = (left + right) / 2;
        Value mid_key = GetKey(page, mid);
        
        if (mid_key == key) {
            return GetRID(page, mid);
        } else if (key < mid_key) {
            right = mid - 1;
        } else {
            left = mid + 1;
        }
    }
    
    return std::nullopt;
}

bool BPlusTreeLeafPage::IsFull(const Page* page) {
    return GetSize(page) >= GetMaxSize(page);
}

int BPlusTreeLeafPage::GetInsertPosition(const Page* page, const Value& key) {
    int size = GetSize(page);
    int left = 0, right = size;
    
    while (left < right) {
        int mid = (left + right) / 2;
        if (GetKey(page, mid) < key) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    
    return left;
}

bool BPlusTreeLeafPage::Insert(Page* page, const Value& key, const RID& rid) {
    if (IsFull(page)) {
        return false;
    }
    
    BPlusTreePageHeader* header = GetHeader(page);
    int pos = GetInsertPosition(page, key);
    
    // Shift existing entries
    for (int i = header->size; i > pos; --i) {
        SetKey(page, i, GetKey(page, i - 1));
        SetRID(page, i, GetRID(page, i - 1));
    }
    
    // Insert new entry
    SetKey(page, pos, key);
    SetRID(page, pos, rid);
    
    header->size++;
    page->SetDirty(true);
    return true;
}

bool BPlusTreeLeafPage::Delete(Page* page, const Value& key) {
    BPlusTreePageHeader* header = GetHeader(page);
    
    // Find key
    int pos = -1;
    for (int i = 0; i < header->size; ++i) {
        if (GetKey(page, i) == key) {
            pos = i;
            break;
        }
    }
    
    if (pos == -1) {
        return false;
    }
    
    // Shift entries
    for (int i = pos; i < header->size - 1; ++i) {
        SetKey(page, i, GetKey(page, i + 1));
        SetRID(page, i, GetRID(page, i + 1));
    }
    
    header->size--;
    page->SetDirty(true);
    return true;
}

Value BPlusTreeLeafPage::Split(Page* page, Page* new_page) {
    BPlusTreePageHeader* header = GetHeader(page);
    uint16_t max_size = header->max_size;
    
    // Initialize new page
    Init(new_page, max_size);
    
    int mid = header->size / 2;
    
    // Move entries from mid to new page
    BPlusTreePageHeader* new_header = GetHeader(new_page);
    for (int i = mid; i < header->size; ++i) {
        SetKey(new_page, new_header->size, GetKey(page, i));
        SetRID(new_page, new_header->size, GetRID(page, i));
        new_header->size++;
    }
    
    // Update sibling links
    SetNextPageId(new_page, GetNextPageId(page));
    SetNextPageId(page, new_page->GetPageId());
    
    header->size = mid;
    page->SetDirty(true);
    new_page->SetDirty(true);
    
    return GetKey(new_page, 0);
}

int BPlusTreeLeafPage::FindFirstGreaterOrEqual(const Page* page, const Value& key) {
    int size = GetSize(page);
    int left = 0, right = size;
    
    while (left < right) {
        int mid = (left + right) / 2;
        if (GetKey(page, mid) < key) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    
    return left;
}

// ============================================================================
// BPlusTree Implementation
// ============================================================================

BPlusTree::BPlusTree(BufferPoolManager* buffer_pool, const std::string& filename,
                     DataType key_type, size_t leaf_max_size, size_t internal_max_size)
    : buffer_pool_(buffer_pool)
    , filename_(filename)
    , key_type_(key_type)
    , root_page_id_(INVALID_PAGE_ID)
    , leaf_max_size_(leaf_max_size)
    , internal_max_size_(internal_max_size)
    , height_(0)
    , leaf_count_(0) {}

BPlusTree::~BPlusTree() {
    // Pages flushed by buffer pool
}

PageID BPlusTree::AllocateNewPage() {
    PageID page_id;
    Page* page = buffer_pool_->NewPage(filename_, &page_id);
    if (page) {
        buffer_pool_->UnpinPage(filename_, page_id, false);
        return page_id;
    }
    return INVALID_PAGE_ID;
}

PageID BPlusTree::FindLeafPage(const Value& key) {
    if (root_page_id_ == INVALID_PAGE_ID) {
        return INVALID_PAGE_ID;
    }
    
    PageID current_page_id = root_page_id_;
    
    while (true) {
        Page* page = buffer_pool_->FetchPage(filename_, current_page_id);
        if (!page) return INVALID_PAGE_ID;
        
        BPlusTreePageType type = BPlusTreeInternalPage::GetPageType(page);
        
        if (type == BPlusTreePageType::LEAF_PAGE) {
            buffer_pool_->UnpinPage(filename_, current_page_id, false);
            return current_page_id;
        }
        
        PageID next_page_id = BPlusTreeInternalPage::Lookup(page, key);
        buffer_pool_->UnpinPage(filename_, current_page_id, false);
        current_page_id = next_page_id;
    }
}

std::optional<RID> BPlusTree::Search(const Value& key) {
    PageID leaf_page_id = FindLeafPage(key);
    if (leaf_page_id == INVALID_PAGE_ID) {
        return std::nullopt;
    }
    
    Page* page = buffer_pool_->FetchPage(filename_, leaf_page_id);
    if (!page) return std::nullopt;
    
    std::optional<RID> result = BPlusTreeLeafPage::Lookup(page, key);
    buffer_pool_->UnpinPage(filename_, leaf_page_id, false);
    
    return result;
}

bool BPlusTree::Insert(const Value& key, const RID& rid) {
    // Empty tree - create first leaf
    if (root_page_id_ == INVALID_PAGE_ID) {
        PageID new_page_id;
        Page* new_page = buffer_pool_->NewPage(filename_, &new_page_id);
        if (!new_page) return false;
        
        BPlusTreeLeafPage::Init(new_page, static_cast<uint16_t>(leaf_max_size_));
        BPlusTreeLeafPage::Insert(new_page, key, rid);
        
        root_page_id_ = new_page_id;
        height_ = 1;
        leaf_count_ = 1;
        
        buffer_pool_->UnpinPage(filename_, new_page_id, true);
        return true;
    }
    
    // Find leaf page
    PageID leaf_page_id = FindLeafPage(key);
    Page* leaf_page = buffer_pool_->FetchPage(filename_, leaf_page_id);
    if (!leaf_page) return false;
    
    // Try to insert
    if (!BPlusTreeLeafPage::IsFull(leaf_page)) {
        bool success = BPlusTreeLeafPage::Insert(leaf_page, key, rid);
        buffer_pool_->UnpinPage(filename_, leaf_page_id, true);
        return success;
    }
    
    // Need to split
    PageID new_page_id;
    Page* new_page = buffer_pool_->NewPage(filename_, &new_page_id);
    if (!new_page) {
        buffer_pool_->UnpinPage(filename_, leaf_page_id, false);
        return false;
    }
    
    // Split leaf and insert
    Value split_key = BPlusTreeLeafPage::Split(leaf_page, new_page);
    leaf_count_++;
    
    // Insert into correct page
    if (key < split_key) {
        BPlusTreeLeafPage::Insert(leaf_page, key, rid);
    } else {
        BPlusTreeLeafPage::Insert(new_page, key, rid);
    }
    
    // Insert split key into parent
    InsertIntoParent(leaf_page, split_key, new_page);
    
    buffer_pool_->UnpinPage(filename_, leaf_page_id, true);
    buffer_pool_->UnpinPage(filename_, new_page_id, true);
    
    return true;
}

void BPlusTree::InsertIntoParent(Page* old_page, const Value& key, Page* new_page) {
    PageID old_page_id = old_page->GetPageId();
    PageID new_page_id = new_page->GetPageId();
    
    PageID parent_id = BPlusTreeLeafPage::GetParentPageId(old_page);
    
    if (parent_id == INVALID_PAGE_ID) {
        // Old page was root - create new root
        CreateNewRoot(old_page, key, new_page);
        return;
    }
    
    Page* parent_page = buffer_pool_->FetchPage(filename_, parent_id);
    if (!parent_page) return;
    
    if (!BPlusTreeInternalPage::IsFull(parent_page)) {
        BPlusTreeInternalPage::Insert(parent_page, key, old_page_id, new_page_id);
        BPlusTreeLeafPage::SetParentPageId(new_page, parent_id);
        buffer_pool_->UnpinPage(filename_, parent_id, true);
        return;
    }
    
    // Need to split parent
    PageID new_internal_id;
    Page* new_internal = buffer_pool_->NewPage(filename_, &new_internal_id);
    
    Value parent_split_key = BPlusTreeInternalPage::Split(parent_page, new_internal);
    
    // Insert into correct internal page
    if (key < parent_split_key) {
        BPlusTreeInternalPage::Insert(parent_page, key, old_page_id, new_page_id);
    } else {
        BPlusTreeInternalPage::Insert(new_internal, key, old_page_id, new_page_id);
    }
    
    InsertIntoParent(parent_page, parent_split_key, new_internal);
    
    buffer_pool_->UnpinPage(filename_, parent_id, true);
    buffer_pool_->UnpinPage(filename_, new_internal_id, true);
}

void BPlusTree::CreateNewRoot(Page* old_root, const Value& key, Page* new_child) {
    PageID new_root_id;
    Page* new_root = buffer_pool_->NewPage(filename_, &new_root_id);
    if (!new_root) return;
    
    BPlusTreeInternalPage::Init(new_root, static_cast<uint16_t>(internal_max_size_));
    BPlusTreeInternalPage::SetPointer(new_root, 0, old_root->GetPageId());
    BPlusTreeInternalPage::Insert(new_root, key, old_root->GetPageId(), new_child->GetPageId());
    
    BPlusTreeLeafPage::SetParentPageId(old_root, new_root_id);
    BPlusTreeLeafPage::SetParentPageId(new_child, new_root_id);
    
    root_page_id_ = new_root_id;
    height_++;
    
    buffer_pool_->UnpinPage(filename_, new_root_id, true);
}

bool BPlusTree::Delete(const Value& key) {
    PageID leaf_page_id = FindLeafPage(key);
    if (leaf_page_id == INVALID_PAGE_ID) {
        return false;
    }
    
    Page* page = buffer_pool_->FetchPage(filename_, leaf_page_id);
    if (!page) return false;
    
    bool success = BPlusTreeLeafPage::Delete(page, key);
    buffer_pool_->UnpinPage(filename_, leaf_page_id, success);
    
    // Note: Full delete with rebalancing would require more complex logic
    return success;
}

BPlusTreeIterator BPlusTree::RangeScan(const Value& start_key, const Value& end_key) {
    PageID leaf_id = FindLeafPage(start_key);
    int start_idx = 0;
    
    if (leaf_id != INVALID_PAGE_ID) {
        Page* page = buffer_pool_->FetchPage(filename_, leaf_id);
        if (page) {
            start_idx = BPlusTreeLeafPage::FindFirstGreaterOrEqual(page, start_key);
            buffer_pool_->UnpinPage(filename_, leaf_id, false);
        }
    }
    
    return BPlusTreeIterator(buffer_pool_, filename_, leaf_id, start_idx, end_key, true);
}

BPlusTreeIterator BPlusTree::ScanFrom(const Value& start_key) {
    PageID leaf_id = FindLeafPage(start_key);
    int start_idx = 0;
    
    if (leaf_id != INVALID_PAGE_ID) {
        Page* page = buffer_pool_->FetchPage(filename_, leaf_id);
        if (page) {
            start_idx = BPlusTreeLeafPage::FindFirstGreaterOrEqual(page, start_key);
            buffer_pool_->UnpinPage(filename_, leaf_id, false);
        }
    }
    
    return BPlusTreeIterator(buffer_pool_, filename_, leaf_id, start_idx, Value(), false);
}

BPlusTreeIterator BPlusTree::FullScan() {
    // Find leftmost leaf
    PageID current = root_page_id_;
    
    while (current != INVALID_PAGE_ID) {
        Page* page = buffer_pool_->FetchPage(filename_, current);
        if (!page) break;
        
        if (BPlusTreeInternalPage::GetPageType(page) == BPlusTreePageType::LEAF_PAGE) {
            buffer_pool_->UnpinPage(filename_, current, false);
            break;
        }
        
        PageID next = BPlusTreeInternalPage::GetPointer(page, 0);
        buffer_pool_->UnpinPage(filename_, current, false);
        current = next;
    }
    
    return BPlusTreeIterator(buffer_pool_, filename_, current, 0, Value(), false);
}

// ============================================================================
// BPlusTreeIterator Implementation
// ============================================================================

BPlusTreeIterator::BPlusTreeIterator(BufferPoolManager* buffer_pool, 
                                     const std::string& filename,
                                     PageID start_page, int start_index,
                                     const Value& end_key, bool has_end_key)
    : buffer_pool_(buffer_pool)
    , filename_(filename)
    , current_page_id_(start_page)
    , current_index_(start_index)
    , end_key_(end_key)
    , has_end_key_(has_end_key)
    , finished_(start_page == INVALID_PAGE_ID) {}

bool BPlusTreeIterator::HasNext() {
    if (finished_) return false;
    if (current_page_id_ == INVALID_PAGE_ID) return false;
    
    Page* page = buffer_pool_->FetchPage(filename_, current_page_id_);
    if (!page) {
        finished_ = true;
        return false;
    }
    
    int size = BPlusTreeLeafPage::GetSize(page);
    
    if (current_index_ >= size) {
        // Move to next page
        PageID next = BPlusTreeLeafPage::GetNextPageId(page);
        buffer_pool_->UnpinPage(filename_, current_page_id_, false);
        
        if (next == INVALID_PAGE_ID) {
            finished_ = true;
            return false;
        }
        
        current_page_id_ = next;
        current_index_ = 0;
        return HasNext();
    }
    
    // Check end key
    if (has_end_key_) {
        Value key = BPlusTreeLeafPage::GetKey(page, current_index_);
        if (!(key < end_key_) && key != end_key_) {
            buffer_pool_->UnpinPage(filename_, current_page_id_, false);
            finished_ = true;
            return false;
        }
    }
    
    buffer_pool_->UnpinPage(filename_, current_page_id_, false);
    return true;
}

std::pair<Value, RID> BPlusTreeIterator::Next() {
    if (finished_ || current_page_id_ == INVALID_PAGE_ID) {
        return {Value(), RID()};
    }
    
    Page* page = buffer_pool_->FetchPage(filename_, current_page_id_);
    if (!page) {
        finished_ = true;
        return {Value(), RID()};
    }
    
    Value key = BPlusTreeLeafPage::GetKey(page, current_index_);
    RID rid = BPlusTreeLeafPage::GetRID(page, current_index_);
    
    current_index_++;
    
    buffer_pool_->UnpinPage(filename_, current_page_id_, false);
    
    return {key, rid};
}

void BPlusTreeIterator::End() {
    finished_ = true;
    current_page_id_ = INVALID_PAGE_ID;
}

}  // namespace minidb
