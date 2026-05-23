#include "storage/heap_file.h"
#include <cstring>

namespace minidb {

HeapFile::HeapFile(BufferPoolManager* buffer_pool, const std::string& filename,
                   TableID table_id, const Schema& schema)
    : buffer_pool_(buffer_pool)
    , filename_(filename)
    , table_id_(table_id)
    , schema_(schema)
    , num_pages_(0)
    , first_page_id_(INVALID_PAGE_ID)
    , free_page_list_(INVALID_PAGE_ID) {
    
    // Check if file exists
    PageID existing_pages = buffer_pool_->GetPoolSize();  // Will be replaced with file check
    
    if (num_pages_ == 0) {
        // New file - create first page
        first_page_id_ = AllocateNewPage();
    }
}

HeapFile::~HeapFile() {
    Flush();
}

PageID HeapFile::AllocateNewPage() {
    PageID new_page_id;
    Page* page = buffer_pool_->NewPage(filename_, &new_page_id);
    
    if (!page) {
        return INVALID_PAGE_ID;
    }
    
    // Initialize as slotted page
    SlottedPage::Init(page);
    
    // Link to previous page if exists
    if (num_pages_ > 0) {
        Page* prev_page = buffer_pool_->FetchPage(filename_, num_pages_ - 1);
        if (prev_page) {
            SlottedPage::SetNextPage(prev_page, new_page_id);
            buffer_pool_->UnpinPage(filename_, num_pages_ - 1, true);
        }
    }
    
    buffer_pool_->UnpinPage(filename_, new_page_id, true);
    num_pages_++;
    
    return new_page_id;
}

std::vector<char> HeapFile::SerializeTuple(const Tuple& tuple) {
    size_t size = tuple.GetSerializedSize(schema_);
    std::vector<char> data(size);
    tuple.SerializeTo(data.data(), schema_);
    return data;
}

RID HeapFile::InsertTuple(const Tuple& tuple) {
    std::vector<char> data = SerializeTuple(tuple);
    size_t record_size = data.size();
    
    // Find page with space
    PageID page_id = FindPageWithSpace(record_size);
    
    if (page_id == INVALID_PAGE_ID) {
        // Need new page
        page_id = AllocateNewPage();
        if (page_id == INVALID_PAGE_ID) {
            return RID();  // Failed
        }
    }
    
    // Fetch page and insert
    Page* page = buffer_pool_->FetchPage(filename_, page_id);
    if (!page) {
        return RID();
    }
    
    SlotID slot_id;
    bool success = SlottedPage::InsertRecord(page, data.data(), 
                                             static_cast<uint16_t>(record_size), &slot_id);
    
    buffer_pool_->UnpinPage(filename_, page_id, success);
    
    if (success) {
        return RID(page_id, slot_id);
    }
    return RID();
}

bool HeapFile::DeleteTuple(const RID& rid) {
    if (!rid.IsValid()) {
        return false;
    }
    
    Page* page = buffer_pool_->FetchPage(filename_, rid.GetPageId());
    if (!page) {
        return false;
    }
    
    bool success = SlottedPage::DeleteRecord(page, rid.GetSlotId());
    buffer_pool_->UnpinPage(filename_, rid.GetPageId(), success);
    
    return success;
}

bool HeapFile::UpdateTuple(const RID& rid, const Tuple& new_tuple) {
    if (!rid.IsValid()) {
        return false;
    }
    
    std::vector<char> data = SerializeTuple(new_tuple);
    
    Page* page = buffer_pool_->FetchPage(filename_, rid.GetPageId());
    if (!page) {
        return false;
    }
    
    bool success = SlottedPage::UpdateRecord(page, rid.GetSlotId(), 
                                             data.data(), 
                                             static_cast<uint16_t>(data.size()));
    
    buffer_pool_->UnpinPage(filename_, rid.GetPageId(), success);
    
    return success;
}

bool HeapFile::GetTuple(const RID& rid, Tuple* tuple) {
    if (!rid.IsValid()) {
        return false;
    }
    
    Page* page = buffer_pool_->FetchPage(filename_, rid.GetPageId());
    if (!page) {
        return false;
    }
    
    uint16_t length;
    const char* data = SlottedPage::GetRecordPtr(page, rid.GetSlotId(), &length);
    
    if (!data) {
        buffer_pool_->UnpinPage(filename_, rid.GetPageId(), false);
        return false;
    }
    
    tuple->DeserializeFrom(data, schema_);
    tuple->SetRID(rid);
    
    buffer_pool_->UnpinPage(filename_, rid.GetPageId(), false);
    return true;
}

PageID HeapFile::FindPageWithSpace(size_t size) {
    // Linear search for page with space
    // In production, would use a free space map
    for (PageID pid = 0; pid < num_pages_; ++pid) {
        Page* page = buffer_pool_->FetchPage(filename_, pid);
        if (!page) continue;
        
        uint16_t free_space = SlottedPage::GetFreeSpace(page);
        buffer_pool_->UnpinPage(filename_, pid, false);
        
        // Need space for record + slot entry
        if (free_space >= size + sizeof(Slot)) {
            return pid;
        }
    }
    
    return INVALID_PAGE_ID;
}

RID HeapFile::GetFirstRID() {
    for (PageID pid = 0; pid < num_pages_; ++pid) {
        Page* page = buffer_pool_->FetchPage(filename_, pid);
        if (!page) continue;
        
        SlotID slot = SlottedPage::GetFirstSlot(page);
        buffer_pool_->UnpinPage(filename_, pid, false);
        
        if (slot != INVALID_SLOT_ID) {
            return RID(pid, slot);
        }
    }
    
    return RID();
}

RID HeapFile::GetNextRID(const RID& current) {
    if (!current.IsValid()) {
        return RID();
    }
    
    // Try next slot in current page
    Page* page = buffer_pool_->FetchPage(filename_, current.GetPageId());
    if (page) {
        SlotID next_slot = SlottedPage::GetNextSlot(page, current.GetSlotId());
        buffer_pool_->UnpinPage(filename_, current.GetPageId(), false);
        
        if (next_slot != INVALID_SLOT_ID) {
            return RID(current.GetPageId(), next_slot);
        }
    }
    
    // Try next pages
    for (PageID pid = current.GetPageId() + 1; pid < num_pages_; ++pid) {
        page = buffer_pool_->FetchPage(filename_, pid);
        if (!page) continue;
        
        SlotID slot = SlottedPage::GetFirstSlot(page);
        buffer_pool_->UnpinPage(filename_, pid, false);
        
        if (slot != INVALID_SLOT_ID) {
            return RID(pid, slot);
        }
    }
    
    return RID();
}

uint64_t HeapFile::EstimateRecordCount() const {
    uint64_t total = 0;
    
    for (PageID pid = 0; pid < num_pages_; ++pid) {
        Page* page = buffer_pool_->FetchPage(filename_, pid);
        if (page) {
            total += SlottedPage::GetNumRecords(page);
            buffer_pool_->UnpinPage(filename_, pid, false);
        }
    }
    
    return total;
}

void HeapFile::Flush() {
    buffer_pool_->FlushFile(filename_);
}

// ============================================================================
// HeapFileIterator
// ============================================================================

HeapFileIterator::HeapFileIterator(HeapFile* heap_file)
    : heap_file_(heap_file), started_(false) {}

void HeapFileIterator::Begin() {
    current_rid_ = heap_file_->GetFirstRID();
    started_ = true;
}

bool HeapFileIterator::HasNext() {
    if (!started_) {
        Begin();
    }
    return current_rid_.IsValid();
}

Tuple HeapFileIterator::Next() {
    if (!current_rid_.IsValid()) {
        return Tuple();
    }
    
    Tuple tuple;
    heap_file_->GetTuple(current_rid_, &tuple);
    current_rid_ = heap_file_->GetNextRID(current_rid_);
    
    return tuple;
}

void HeapFileIterator::End() {
    current_rid_ = RID();
    started_ = false;
}

}  // namespace minidb
