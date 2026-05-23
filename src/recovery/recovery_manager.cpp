#include "recovery/recovery_manager.h"
#include "catalog/catalog.h"
#include <fstream>

namespace minidb {

RecoveryManager::RecoveryManager(WALManager* wal_manager, BufferPoolManager* buffer_pool,
                                 TransactionManager* txn_manager, Catalog* catalog)
    : wal_manager_(wal_manager)
    , buffer_pool_(buffer_pool)
    , txn_manager_(txn_manager)
    , catalog_(catalog) {}

void RecoveryManager::Recover() {
    // ARIES-style recovery
    AnalysisPhase();
    RedoPhase();
    UndoPhase();
}

LSN RecoveryManager::LogBegin(TransactionID txn_id) {
    BeginLogRecord record(txn_id);
    return wal_manager_->AppendLogRecord(&record);
}

LSN RecoveryManager::LogCommit(TransactionID txn_id) {
    CommitLogRecord record(txn_id);
    LSN lsn = wal_manager_->AppendLogRecord(&record);
    // Force log to disk on commit
    wal_manager_->FlushToLSN(lsn);
    return lsn;
}

LSN RecoveryManager::LogAbort(TransactionID txn_id) {
    AbortLogRecord record(txn_id);
    return wal_manager_->AppendLogRecord(&record);
}

LSN RecoveryManager::LogInsert(TransactionID txn_id, TableID table_id,
                               const RID& rid, const std::vector<uint8_t>& tuple_data) {
    InsertLogRecord record(txn_id, table_id, rid, tuple_data);
    return wal_manager_->AppendLogRecord(&record);
}

LSN RecoveryManager::LogDelete(TransactionID txn_id, TableID table_id,
                               const RID& rid, const std::vector<uint8_t>& tuple_data) {
    DeleteLogRecord record(txn_id, table_id, rid, tuple_data);
    return wal_manager_->AppendLogRecord(&record);
}

LSN RecoveryManager::LogUpdate(TransactionID txn_id, TableID table_id, const RID& rid,
                               const std::vector<uint8_t>& old_data,
                               const std::vector<uint8_t>& new_data) {
    UpdateLogRecord record(txn_id, table_id, rid, old_data, new_data);
    return wal_manager_->AppendLogRecord(&record);
}

void RecoveryManager::Checkpoint() {
    // Get list of active transactions
    std::vector<TransactionID> active_txns;
    // Would iterate through transaction manager's active transactions
    
    CheckpointLogRecord record(active_txns);
    wal_manager_->AppendLogRecord(&record);
    wal_manager_->Flush();
}

// ============================================================================
// Recovery Phases
// ============================================================================

void RecoveryManager::AnalysisPhase() {
    // Scan log from beginning (or last checkpoint)
    size_t offset = 0;
    
    while (true) {
        auto record = wal_manager_->ReadLogRecord(offset);
        if (!record) break;
        
        TransactionID txn_id = record->GetTxnId();
        
        switch (record->GetType()) {
            case LogRecordType::BEGIN:
                active_txns_[txn_id] = TransactionInfo{txn_id, record->GetLSN(), false};
                break;
            
            case LogRecordType::COMMIT:
            case LogRecordType::ABORT:
                if (active_txns_.find(txn_id) != active_txns_.end()) {
                    active_txns_[txn_id].committed = true;
                }
                break;
            
            case LogRecordType::INSERT:
            case LogRecordType::DELETE:
            case LogRecordType::UPDATE:
                if (active_txns_.find(txn_id) != active_txns_.end()) {
                    active_txns_[txn_id].last_lsn = record->GetLSN();
                }
                break;
            
            case LogRecordType::CHECKPOINT:
                // Update active transaction list from checkpoint
                break;
            
            default:
                break;
        }
        
        offset += record->GetSize();
    }
}

void RecoveryManager::RedoPhase() {
    // Redo all actions from beginning
    size_t offset = 0;
    
    while (true) {
        auto record = wal_manager_->ReadLogRecord(offset);
        if (!record) break;
        
        switch (record->GetType()) {
            case LogRecordType::INSERT:
                RedoInsert(static_cast<InsertLogRecord*>(record.get()));
                break;
            
            case LogRecordType::DELETE:
                RedoDelete(static_cast<DeleteLogRecord*>(record.get()));
                break;
            
            case LogRecordType::UPDATE:
                RedoUpdate(static_cast<UpdateLogRecord*>(record.get()));
                break;
            
            default:
                break;
        }
        
        offset += record->GetSize();
    }
}

void RecoveryManager::UndoPhase() {
    // Undo all uncommitted transactions (reverse order)
    for (auto& [txn_id, info] : active_txns_) {
        if (info.committed) continue;
        
        // Follow prev_lsn chain to undo all actions
        LSN lsn = info.last_lsn;
        while (lsn != INVALID_LSN) {
            auto record = wal_manager_->ReadLogRecord(lsn - 1);  // Simplified offset
            if (!record) break;
            
            switch (record->GetType()) {
                case LogRecordType::INSERT:
                    UndoInsert(static_cast<InsertLogRecord*>(record.get()));
                    break;
                
                case LogRecordType::DELETE:
                    UndoDelete(static_cast<DeleteLogRecord*>(record.get()));
                    break;
                
                case LogRecordType::UPDATE:
                    UndoUpdate(static_cast<UpdateLogRecord*>(record.get()));
                    break;
                
                default:
                    break;
            }
            
            lsn = record->GetPrevLSN();
        }
    }
}

// ============================================================================
// Redo Helpers
// ============================================================================

void RecoveryManager::RedoInsert(const InsertLogRecord* record) {
    // Re-insert the tuple
    // catalog_->GetHeapFile(record->GetTableId())->InsertAtRID(
    //     record->GetRID(), record->GetTupleData());
}

void RecoveryManager::RedoDelete(const DeleteLogRecord* record) {
    // Re-delete the tuple
    // catalog_->GetHeapFile(record->GetTableId())->DeleteTuple(record->GetRID());
}

void RecoveryManager::RedoUpdate(const UpdateLogRecord* record) {
    // Re-apply the new value
    // catalog_->GetHeapFile(record->GetTableId())->UpdateTuple(
    //     record->GetRID(), record->GetNewData());
}

// ============================================================================
// Undo Helpers
// ============================================================================

void RecoveryManager::UndoInsert(const InsertLogRecord* record) {
    // Undo insert = delete
    // catalog_->GetHeapFile(record->GetTableId())->DeleteTuple(record->GetRID());
}

void RecoveryManager::UndoDelete(const DeleteLogRecord* record) {
    // Undo delete = insert
    // catalog_->GetHeapFile(record->GetTableId())->InsertAtRID(
    //     record->GetRID(), record->GetTupleData());
}

void RecoveryManager::UndoUpdate(const UpdateLogRecord* record) {
    // Undo update = apply old value
    // catalog_->GetHeapFile(record->GetTableId())->UpdateTuple(
    //     record->GetRID(), record->GetOldData());
}

}  // namespace minidb
