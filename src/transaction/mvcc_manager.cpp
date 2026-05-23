#include "transaction/mvcc_manager.h"
#include <mutex>
#include <mutex>

namespace minidb {

MVCCManager::MVCCManager() {}

MVCCManager::~MVCCManager() {
    // Version pool automatically cleaned up
}

VersionInfo* MVCCManager::AllocateVersion() {
    auto version = std::make_unique<VersionInfo>();
    VersionInfo* ptr = version.get();
    version_pool_.push_back(std::move(version));
    return ptr;
}

void MVCCManager::CreateVersion(const RID& rid, const Tuple& tuple, 
                                 TransactionID txn_id) {
    std::unique_lock lock(version_latch_);
    
    VersionInfo* version = AllocateVersion();
    version->create_ts = txn_id;
    version->delete_ts = INVALID_TXN_ID;
    version->data = std::make_unique<Tuple>(tuple);
    version->prev_version = nullptr;
    
    version_chains_[rid] = version;
}

void MVCCManager::UpdateVersion(const RID& rid, const Tuple& new_data,
                                 TransactionID txn_id) {
    std::unique_lock lock(version_latch_);
    
    auto it = version_chains_.find(rid);
    if (it == version_chains_.end()) {
        // No existing version, create new
        lock.unlock();
        CreateVersion(rid, new_data, txn_id);
        return;
    }
    
    VersionInfo* old_version = it->second;
    
    // Mark old version as deleted by this transaction
    old_version->delete_ts = txn_id;
    
    // Create new version
    VersionInfo* new_version = AllocateVersion();
    new_version->create_ts = txn_id;
    new_version->delete_ts = INVALID_TXN_ID;
    new_version->data = std::make_unique<Tuple>(new_data);
    new_version->prev_version = old_version;
    
    // Update chain head
    version_chains_[rid] = new_version;
}

void MVCCManager::DeleteVersion(const RID& rid, TransactionID txn_id) {
    std::unique_lock lock(version_latch_);
    
    auto it = version_chains_.find(rid);
    if (it == version_chains_.end()) {
        return;  // Nothing to delete
    }
    
    VersionInfo* version = it->second;
    version->delete_ts = txn_id;
}

bool MVCCManager::GetVisibleVersion(const RID& rid, TransactionID txn_id,
                                     TransactionID snapshot_ts, Tuple* tuple) {
    std::shared_lock lock(version_latch_);
    
    auto it = version_chains_.find(rid);
    if (it == version_chains_.end()) {
        return false;
    }
    
    // Walk the version chain to find visible version
    VersionInfo* version = it->second;
    while (version) {
        if (IsVisible(version, txn_id, snapshot_ts)) {
            if (tuple && version->data) {
                *tuple = *version->data;
            }
            return true;
        }
        version = version->prev_version;
    }
    
    return false;
}

bool MVCCManager::IsVisible(const VersionInfo* version, TransactionID txn_id,
                             TransactionID snapshot_ts) {
    // A version is visible if:
    // 1. It was created by a committed transaction before our snapshot, AND
    // 2. It was not deleted before our snapshot, OR
    // 3. It was created by our own transaction
    
    if (!version) return false;
    
    // Own transaction's versions are always visible
    if (version->create_ts == txn_id) {
        // Unless we deleted it ourselves
        return version->delete_ts == INVALID_TXN_ID || version->delete_ts != txn_id;
    }
    
    // Version must be created before snapshot
    if (version->create_ts > snapshot_ts) {
        return false;
    }
    
    // Version must not be deleted, or deleted after snapshot
    if (version->delete_ts != INVALID_TXN_ID && version->delete_ts <= snapshot_ts) {
        return false;
    }
    
    return true;
}

void MVCCManager::GarbageCollect(TransactionID min_active) {
    std::unique_lock lock(version_latch_);
    
    for (auto& [rid, head] : version_chains_) {
        VersionInfo* current = head;
        VersionInfo* prev = nullptr;
        
        while (current) {
            // A version can be garbage collected if:
            // 1. It was deleted before min_active (no active txn can see it)
            // 2. There's a newer version that's also visible to min_active
            
            if (current->delete_ts != INVALID_TXN_ID && 
                current->delete_ts < min_active &&
                prev != nullptr) {
                // Can garbage collect this version
                prev->prev_version = current->prev_version;
                // Note: actual memory cleanup would need proper handling
                current = current->prev_version;
                continue;
            }
            
            prev = current;
            current = current->prev_version;
        }
    }
}

}  // namespace minidb
