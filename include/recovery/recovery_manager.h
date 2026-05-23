#pragma once

#include "common/types.h"
#include "recovery/wal_manager.h"
#include "recovery/log_record.h"
#include "storage/heap_file.h"
#include "common/buffer_pool.h"
#include "transaction/transaction_manager.h"
#include <string>
#include <vector>
#include <unordered_set>
#include <unordered_map>

namespace minidb {

class Catalog;

/**
 * @brief Recovery Manager
 * 
 * Handles crash recovery using ARIES-style algorithm:
 * 1. Analysis Phase: Scan log to identify active transactions
 * 2. Redo Phase: Replay all logged actions
 * 3. Undo Phase: Rollback uncommitted transactions
 * 
 * Oracle Parallel: Similar to Oracle's crash recovery process
 */
class RecoveryManager {
public:
    RecoveryManager(WALManager* wal_manager, BufferPoolManager* buffer_pool,
                    TransactionManager* txn_manager, Catalog* catalog);
    
    /**
     * Perform crash recovery
     * Called during database startup
     */
    void Recover();
    
    /**
     * Log a BEGIN record
     */
    LSN LogBegin(TransactionID txn_id);
    
    /**
     * Log a COMMIT record
     */
    LSN LogCommit(TransactionID txn_id);
    
    /**
     * Log an ABORT record
     */
    LSN LogAbort(TransactionID txn_id);
    
    /**
     * Log an INSERT record
     */
    LSN LogInsert(TransactionID txn_id, TableID table_id,
                  const RID& rid, const std::vector<uint8_t>& tuple_data);
    
    /**
     * Log a DELETE record
     */
    LSN LogDelete(TransactionID txn_id, TableID table_id,
                  const RID& rid, const std::vector<uint8_t>& tuple_data);
    
    /**
     * Log an UPDATE record
     */
    LSN LogUpdate(TransactionID txn_id, TableID table_id, const RID& rid,
                  const std::vector<uint8_t>& old_data,
                  const std::vector<uint8_t>& new_data);
    
    /**
     * Create a checkpoint
     */
    void Checkpoint();

private:
    WALManager* wal_manager_;
    BufferPoolManager* buffer_pool_;
    TransactionManager* txn_manager_;
    Catalog* catalog_;
    
    // Recovery data structures
    struct TransactionInfo {
        TransactionID txn_id;
        LSN last_lsn;
        bool committed;
    };
    
    std::unordered_map<TransactionID, TransactionInfo> active_txns_;
    
    // ========================================================================
    // Recovery Phases
    // ========================================================================
    
    /**
     * Analysis Phase
     * Scan the log to determine:
     * - Active transactions at crash time
     * - Dirty pages
     */
    void AnalysisPhase();
    
    /**
     * Redo Phase
     * Replay all logged actions to restore database state
     */
    void RedoPhase();
    
    /**
     * Undo Phase
     * Rollback all uncommitted transactions
     */
    void UndoPhase();
    
    // ========================================================================
    // Redo/Undo Helpers
    // ========================================================================
    
    void RedoInsert(const InsertLogRecord* record);
    void RedoDelete(const DeleteLogRecord* record);
    void RedoUpdate(const UpdateLogRecord* record);
    
    void UndoInsert(const InsertLogRecord* record);
    void UndoDelete(const DeleteLogRecord* record);
    void UndoUpdate(const UpdateLogRecord* record);
};

}  // namespace minidb
