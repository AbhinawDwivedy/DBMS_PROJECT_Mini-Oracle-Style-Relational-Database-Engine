#pragma once

#include "common/types.h"
#include "transaction/transaction.h"
#include <unordered_map>
#include <shared_mutex>
#include <atomic>
#include <memory>

namespace minidb {

/**
 * @brief Transaction Manager
 * 
 * Manages transaction lifecycle:
 * - Begin/Commit/Abort transactions
 * - Assign transaction IDs
 * - Track active transactions
 * 
 * Oracle Parallel: Similar to Oracle's transaction table
 */
class TransactionManager {
public:
    TransactionManager();
    ~TransactionManager();
    
    /**
     * Begin a new transaction
     */
    Transaction* BeginTransaction(IsolationLevel isolation = IsolationLevel::SERIALIZABLE);
    
    /**
     * Commit a transaction
     */
    void Commit(TransactionID txn_id);
    void Commit(Transaction* txn);
    
    /**
     * Abort a transaction
     */
    void Abort(TransactionID txn_id);
    void Abort(Transaction* txn);
    
    /**
     * Get a transaction by ID
     */
    Transaction* GetTransaction(TransactionID txn_id);
    
    /**
     * Get current global timestamp (for MVCC)
     */
    TransactionID GetCurrentTimestamp() const { return global_timestamp_.load(); }
    
    /**
     * Check if a transaction is active
     */
    bool IsActive(TransactionID txn_id) const;
    
    /**
     * Get the minimum active transaction ID (for garbage collection)
     */
    TransactionID GetMinActiveTransactionId() const;
    
private:
    std::atomic<TransactionID> next_txn_id_;
    std::atomic<TransactionID> global_timestamp_;
    
    std::unordered_map<TransactionID, std::unique_ptr<Transaction>> active_txns_;
    mutable std::shared_mutex txn_map_latch_;
    
    void RemoveTransaction(TransactionID txn_id);
    
    // Deadlock Detection
public:
    void AddDependency(TransactionID waiter, TransactionID holder);
    void RemoveDependency(TransactionID waiter, TransactionID holder);
    bool CheckDeadlock(TransactionID txn_id); // Returns true if deadlock detected

private:
    // Waits-For Graph: waiter -> set of holders
    std::unordered_map<TransactionID, std::unordered_set<TransactionID>> waits_for_;
    mutable std::mutex waits_for_latch_;
    
    bool HasCycle(TransactionID start_node);
};

}  // namespace minidb
