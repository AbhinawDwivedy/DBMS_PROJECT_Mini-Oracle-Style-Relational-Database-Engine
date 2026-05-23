#include "storage/slotted_page.h"
#include <algorithm>
#include <vector>
#include <cstring>

namespace minidb {

void SlottedPage::Init(Page* page) {
    char* data = page->GetData();
    memset(data, 0, PAGE_SIZE);
    
    SlottedPageHeader* header = GetHeader(page);
    header->num_slots = 0;
    header->num_records = 0;
    header->free_space_ptr = PAGE_SIZE;  // Records grow up from bottom
    header->free_space_end = SlottedPageHeader::SIZE;  // Slots grow down from header
    header->next_page = INVALID_PAGE_ID;
    
    page->SetDirty(true);
}

SlottedPageHeader* SlottedPage::GetHeader(Page* page) {
    return reinterpret_cast<SlottedPageHeader*>(page->GetData());
}

const SlottedPageHeader* SlottedPage::GetHeader(const Page* page) {
    return reinterpret_cast<const SlottedPageHeader*>(page->GetData());
}

Slot* SlottedPage::GetSlots(Page* page) {
    char* data = page->GetData();
    return reinterpret_cast<Slot*>(data + SlottedPageHeader::SIZE);
}

const Slot* SlottedPage::GetSlots(const Page* page) {
    const char* data = page->GetData();
    return reinterpret_cast<const Slot*>(data + SlottedPageHeader::SIZE);
}

size_t SlottedPage::GetSlotDirectorySize(uint16_t num_slots) {
    return num_slots * sizeof(Slot);
}

uint16_t SlottedPage::GetFreeSpace(const Page* page) {
    const SlottedPageHeader* header = GetHeader(page);
    if (header->free_space_ptr <= header->free_space_end) {
        return 0;
    }
    return header->free_space_ptr - header->free_space_end;
}

uint16_t SlottedPage::GetNumRecords(const Page* page) {
    return GetHeader(page)->num_records;
}

uint16_t SlottedPage::GetNumSlots(const Page* page) {
    return GetHeader(page)->num_slots;
}

SlotID SlottedPage::FindOrAllocateSlot(Page* page) {
    SlottedPageHeader* header = GetHeader(page);
    Slot* slots = GetSlots(page);
    
    // Look for empty slot
    for (SlotID i = 0; i < header->num_slots; ++i) {
        if (slots[i].IsEmpty()) {
            return i;
        }
    }
    
    // Need to allocate new slot - check if space available
    size_t new_slot_end = header->free_space_end + sizeof(Slot);
    if (new_slot_end >= header->free_space_ptr) {
        return INVALID_SLOT_ID;  // No space for new slot
    }
    
    // Allocate new slot
    SlotID new_slot = header->num_slots;
    header->num_slots++;
    header->free_space_end = static_cast<uint16_t>(new_slot_end);
    
    slots[new_slot].offset = 0;
    slots[new_slot].length = 0;
    
    return new_slot;
}

bool SlottedPage::InsertRecord(Page* page, const char* data, uint16_t length, SlotID* slot_id) {
    SlottedPageHeader* header = GetHeader(page);
    
    // Calculate space needed
    size_t space_needed = length;
    
    // Check if we need a new slot
    SlotID target_slot = INVALID_SLOT_ID;
    Slot* slots = GetSlots(page);
    for (SlotID i = 0; i < header->num_slots; ++i) {
        if (slots[i].IsEmpty()) {
            target_slot = i;
            break;
        }
    }
    
    if (target_slot == INVALID_SLOT_ID) {
        space_needed += sizeof(Slot);  // Need new slot
    }
    
    // Check available space
    if (GetFreeSpace(page) < space_needed) {
        return false;
    }
    
    // Allocate slot if needed
    if (target_slot == INVALID_SLOT_ID) {
        target_slot = FindOrAllocateSlot(page);
        if (target_slot == INVALID_SLOT_ID) {
            return false;
        }
    }
    
    // Allocate space for record (grows up from bottom)
    header->free_space_ptr -= length;
    
    // Copy record data
    char* page_data = page->GetData();
    memcpy(page_data + header->free_space_ptr, data, length);
    
    // Update slot
    slots = GetSlots(page);  // Re-get in case of reallocation
    slots[target_slot].offset = header->free_space_ptr;
    slots[target_slot].length = length;
    
    header->num_records++;
    page->SetDirty(true);
    
    *slot_id = target_slot;
    return true;
}

bool SlottedPage::DeleteRecord(Page* page, SlotID slot_id) {
    SlottedPageHeader* header = GetHeader(page);
    
    if (slot_id >= header->num_slots) {
        return false;
    }
    
    Slot* slots = GetSlots(page);
    if (slots[slot_id].IsEmpty()) {
        return false;  // Already empty
    }
    
    // Mark slot as empty
    slots[slot_id].offset = 0;
    slots[slot_id].length = 0;
    
    header->num_records--;
    page->SetDirty(true);
    
    // Note: We don't reclaim space immediately - use Compact() for that
    return true;
}

bool SlottedPage::UpdateRecord(Page* page, SlotID slot_id, const char* data, uint16_t length) {
    SlottedPageHeader* header = GetHeader(page);
    
    if (slot_id >= header->num_slots) {
        return false;
    }
    
    Slot* slots = GetSlots(page);
    if (slots[slot_id].IsEmpty()) {
        return false;
    }
    
    // If new data fits in old slot, update in place
    if (length <= slots[slot_id].length) {
        char* page_data = page->GetData();
        memcpy(page_data + slots[slot_id].offset, data, length);
        slots[slot_id].length = length;
        page->SetDirty(true);
        return true;
    }
    
    // Need more space - delete and reinsert
    DeleteRecord(page, slot_id);
    Compact(page);  // Reclaim space
    
    SlotID new_slot;
    if (!InsertRecord(page, data, length, &new_slot)) {
        return false;
    }
    
    // Move to original slot if possible
    if (new_slot != slot_id && slot_id < header->num_slots) {
        slots = GetSlots(page);
        slots[slot_id] = slots[new_slot];
        slots[new_slot].offset = 0;
        slots[new_slot].length = 0;
    }
    
    return true;
}

bool SlottedPage::GetRecord(const Page* page, SlotID slot_id, char* data, uint16_t* length) {
    const SlottedPageHeader* header = GetHeader(page);
    
    if (slot_id >= header->num_slots) {
        return false;
    }
    
    const Slot* slots = GetSlots(page);
    if (slots[slot_id].IsEmpty()) {
        return false;
    }
    
    const char* page_data = page->GetData();
    memcpy(data, page_data + slots[slot_id].offset, slots[slot_id].length);
    *length = slots[slot_id].length;
    
    return true;
}

const char* SlottedPage::GetRecordPtr(const Page* page, SlotID slot_id, uint16_t* length) {
    const SlottedPageHeader* header = GetHeader(page);
    
    if (slot_id >= header->num_slots) {
        return nullptr;
    }
    
    const Slot* slots = GetSlots(page);
    if (slots[slot_id].IsEmpty()) {
        return nullptr;
    }
    
    *length = slots[slot_id].length;
    return page->GetData() + slots[slot_id].offset;
}

bool SlottedPage::IsSlotValid(const Page* page, SlotID slot_id) {
    const SlottedPageHeader* header = GetHeader(page);
    if (slot_id >= header->num_slots) {
        return false;
    }
    const Slot* slots = GetSlots(page);
    return !slots[slot_id].IsEmpty();
}

PageID SlottedPage::GetNextPage(const Page* page) {
    return GetHeader(page)->next_page;
}

void SlottedPage::SetNextPage(Page* page, PageID next_page) {
    GetHeader(page)->next_page = next_page;
    page->SetDirty(true);
}

void SlottedPage::Compact(Page* page) {
    SlottedPageHeader* header = GetHeader(page);
    Slot* slots = GetSlots(page);
    char* page_data = page->GetData();
    
    // Collect all valid records
    struct RecordInfo {
        SlotID slot_id;
        uint16_t length;
        std::vector<char> data;
    };
    
    std::vector<RecordInfo> records;
    for (SlotID i = 0; i < header->num_slots; ++i) {
        if (!slots[i].IsEmpty()) {
            RecordInfo info;
            info.slot_id = i;
            info.length = slots[i].length;
            info.data.resize(info.length);
            memcpy(info.data.data(), page_data + slots[i].offset, info.length);
            records.push_back(std::move(info));
        }
    }
    
    // Reset free space pointer
    header->free_space_ptr = PAGE_SIZE;
    
    // Rewrite records contiguously
    for (auto& record : records) {
        header->free_space_ptr -= record.length;
        memcpy(page_data + header->free_space_ptr, record.data.data(), record.length);
        slots[record.slot_id].offset = header->free_space_ptr;
        slots[record.slot_id].length = record.length;
    }
    
    page->SetDirty(true);
}

SlotID SlottedPage::GetFirstSlot(const Page* page) {
    const SlottedPageHeader* header = GetHeader(page);
    const Slot* slots = GetSlots(page);
    
    for (SlotID i = 0; i < header->num_slots; ++i) {
        if (!slots[i].IsEmpty()) {
            return i;
        }
    }
    return INVALID_SLOT_ID;
}

SlotID SlottedPage::GetNextSlot(const Page* page, SlotID current) {
    const SlottedPageHeader* header = GetHeader(page);
    const Slot* slots = GetSlots(page);
    
    for (SlotID i = current + 1; i < header->num_slots; ++i) {
        if (!slots[i].IsEmpty()) {
            return i;
        }
    }
    return INVALID_SLOT_ID;
}

}  // namespace minidb
