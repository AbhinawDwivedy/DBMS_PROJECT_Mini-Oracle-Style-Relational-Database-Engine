#pragma once

#include "common/types.h"
#include "common/rid.h"
#include "common/value.h"
#include "storage/tuple.h"
#include <memory>
#include <vector>
#include <unordered_map>
#include <shared_mutex>

namespace minidb {

/**
 * @brief Version metadata for MVCC
 */
struct VersionInfo {
    TransactionID create_ts;      // Transaction that created this version
    TransactionID delete_ts;      // Transaction that deleted (INVALID = not deleted)
    std::unique_ptr<Tuple> data;  // Tuple data
    VersionInfo* prev_version;    // Pointer to older version (version chain)
    
    VersionInfo() 
        : create_ts(INVALID_TXN_ID)
        , delete_ts(INVALID_TXN_ID)
        , prev_version(nullptr) {}
};

/**
 * @brief MVCC Manager
 * 
 * Manages multi-version concurrency control:
 * - Version chains for each tuple
 * - Visibility checks
 * - Garbage collection of old versions
 * 
 * Provides snapshot isolation where:
 * - Readers never block writers
 * - Writers never block readers
 * - Each transaction sees a consistent snapshot
 * 
 * Oracle Parallel: Similar to Oracle's UNDO-based read consistency
 */
class MVCCManager {
public:
    MVCCManager();
    ~MVCCManager();
    
    // ========================================================================
    // Version Management
    // ========================================================================
    
    /**
     * Create a new version when inserting
     * @return RID of the new tuple
     */
    void CreateVersion(const RID& rid, const Tuple& tuple, TransactionID txn_id);
    
    /**
     * Create a new version when updating
     */
    void UpdateVersion(const RID& rid, const Tuple& new_data, TransactionID txn_id);
    
    /**
     * Mark a version as deleted
     */
    void DeleteVersion(const RID& rid, TransactionID txn_id);
    
    // ========================================================================
    // Visibility
    // ========================================================================
    
    /**
     * Get visible version for a transaction
     * @param rid Record identifier
     * @param txn_id Transaction ID
     * @param snapshot_ts Snapshot timestamp
     * @param tuple Output tuple
     * @return true if a visible version exists
     */
    bool GetVisibleVersion(const RID& rid, TransactionID txn_id,
                           TransactionID snapshot_ts, Tuple* tuple);
    
    /**
     * Check if a version is visible to a transaction
     */
    bool IsVisible(const VersionInfo* version, TransactionID txn_id,
                   TransactionID snapshot_ts);
    
    // ========================================================================
    // Garbage Collection
    // ========================================================================
    
    /**
     * Remove old versions that are no longer needed
     * @param min_active Minimum active transaction ID
     */
    void GarbageCollect(TransactionID min_active);
    
private:
    // Version chains: RID -> head of version chain
    std::unordered_map<RID, VersionInfo*, RID::Hash> version_chains_;
    mutable std::shared_mutex version_latch_;
    
    // Memory pool for versions (simplified)
    std::vector<std::unique_ptr<VersionInfo>> version_pool_;
    
    VersionInfo* AllocateVersion();
    void FreeVersion(VersionInfo* version);
};

}  // namespace minidb
