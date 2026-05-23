#pragma once

#include "common/types.h"
#include <atomic>
#include <chrono>

namespace minidb {

/**
 * @brief Transaction states
 */
// TransactionState is defined in common/types.h

/**
 * @brief Transaction isolation levels
 */
enum class IsolationLevel {
    READ_UNCOMMITTED,
    READ_COMMITTED,
    REPEATABLE_READ,
    SERIALIZABLE
};

/**
 * @brief Transaction class
 * 
 * Represents a single database transaction with MVCC support.
 * 
 * Oracle Parallel: Similar to Oracle transaction with SCN
 */
class Transaction {
public:
    explicit Transaction(TransactionID txn_id, IsolationLevel isolation = IsolationLevel::SERIALIZABLE);
    
    // Getters
    TransactionID GetTransactionId() const { return txn_id_; }
    TransactionState GetState() const { return state_; }
    IsolationLevel GetIsolationLevel() const { return isolation_level_; }
    
    // Snapshot management
    TransactionID GetSnapshotTimestamp() const { return snapshot_ts_; }
    void SetSnapshotTimestamp(TransactionID ts) { snapshot_ts_ = ts; }
    
    // State transitions
    void SetState(TransactionState state) { state_ = state; }
    void Commit();
    void Abort();
    
    // Start time for timeout
    std::chrono::steady_clock::time_point GetStartTime() const { return start_time_; }
    
private:
    TransactionID txn_id_;
    TransactionState state_;
    IsolationLevel isolation_level_;
    
    // Snapshot timestamp for MVCC reads
    TransactionID snapshot_ts_;
    
    // Transaction start time
    std::chrono::steady_clock::time_point start_time_;
};

}  // namespace minidb
