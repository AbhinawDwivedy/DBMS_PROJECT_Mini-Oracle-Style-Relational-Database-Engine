#pragma once

#include "common/types.h"
#include <functional>
#include <string>
#include <sstream>

namespace minidb {

/**
 * @brief Record Identifier (RID)
 * 
 * A RID uniquely identifies a record's physical location on disk.
 * It consists of a page ID and a slot ID within that page.
 * 
 * This is similar to Oracle's ROWID concept, providing a stable
 * way to reference records regardless of their actual byte offset.
 */
class RID {
public:
    RID() : page_id_(INVALID_PAGE_ID), slot_id_(INVALID_SLOT_ID) {}
    
    RID(PageID page_id, SlotID slot_id) 
        : page_id_(page_id), slot_id_(slot_id) {}
    
    // Accessors
    PageID GetPageId() const { return page_id_; }
    SlotID GetSlotId() const { return slot_id_; }
    
    // Mutators
    void SetPageId(PageID page_id) { page_id_ = page_id; }
    void SetSlotId(SlotID slot_id) { slot_id_ = slot_id; }
    void Set(PageID page_id, SlotID slot_id) {
        page_id_ = page_id;
        slot_id_ = slot_id;
    }
    
    // Validity check
    bool IsValid() const {
        return page_id_ != INVALID_PAGE_ID && slot_id_ != INVALID_SLOT_ID;
    }
    
    // Comparison operators
    bool operator==(const RID& other) const {
        return page_id_ == other.page_id_ && slot_id_ == other.slot_id_;
    }
    
    bool operator!=(const RID& other) const {
        return !(*this == other);
    }
    
    bool operator<(const RID& other) const {
        if (page_id_ != other.page_id_) {
            return page_id_ < other.page_id_;
        }
        return slot_id_ < other.slot_id_;
    }
    
    bool operator<=(const RID& other) const {
        return *this < other || *this == other;
    }
    
    bool operator>(const RID& other) const {
        return !(*this <= other);
    }
    
    bool operator>=(const RID& other) const {
        return !(*this < other);
    }
    
    // Convert to string for debugging
    std::string ToString() const {
        std::ostringstream oss;
        oss << "(" << page_id_ << ", " << slot_id_ << ")";
        return oss.str();
    }
    
    // Serialize to bytes (for B+ tree storage)
    void SerializeTo(char* dest) const {
        memcpy(dest, &page_id_, sizeof(PageID));
        memcpy(dest + sizeof(PageID), &slot_id_, sizeof(SlotID));
    }
    
    // Deserialize from bytes
    void DeserializeFrom(const char* src) {
        memcpy(&page_id_, src, sizeof(PageID));
        memcpy(&slot_id_, src + sizeof(PageID), sizeof(SlotID));
    }
    
    // Size in bytes when serialized
    static constexpr size_t SerializedSize() {
        return sizeof(PageID) + sizeof(SlotID);
    }

    struct Hash {
        size_t operator()(const RID& rid) const {
             return std::hash<uint64_t>()(
                (static_cast<uint64_t>(rid.GetPageId()) << 32) | rid.GetSlotId()
            );
        }
    };

private:
    PageID page_id_;
    SlotID slot_id_;
};

}  // namespace minidb

// Hash function for RID (for use in unordered containers)
namespace std {
template <>
struct hash<minidb::RID> {
    size_t operator()(const minidb::RID& rid) const {
        return hash<uint64_t>()(
            (static_cast<uint64_t>(rid.GetPageId()) << 32) | rid.GetSlotId()
        );
    }
};
}  // namespace std
