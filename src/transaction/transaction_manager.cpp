#include "transaction/transaction_manager.h"
#include <mutex>
#include <mutex>

namespace minidb {

TransactionManager::TransactionManager()
    : next_txn_id_(1)
    , global_timestamp_(1) {}

TransactionManager::~TransactionManager() {
    // Clean up any remaining transactions
    std::unique_lock lock(txn_map_latch_);
    active_txns_.clear();
}

Transaction* TransactionManager::BeginTransaction(IsolationLevel isolation) {
    TransactionID txn_id = next_txn_id_.fetch_add(1);
    TransactionID snapshot_ts = global_timestamp_.load();
    
    auto txn = std::make_unique<Transaction>(txn_id, isolation);
    txn->SetSnapshotTimestamp(snapshot_ts);
    
    Transaction* txn_ptr = txn.get();
    
    {
        std::unique_lock lock(txn_map_latch_);
        active_txns_[txn_id] = std::move(txn);
    }
    
    return txn_ptr;
}

void TransactionManager::Commit(TransactionID txn_id) {
    Transaction* txn = GetTransaction(txn_id);
    if (txn) {
        Commit(txn);
    }
}

void TransactionManager::Commit(Transaction* txn) {
    if (!txn) return;
    
    // Advance global timestamp
    global_timestamp_.fetch_add(1);
    
    txn->Commit();
    RemoveTransaction(txn->GetTransactionId());
}

void TransactionManager::Abort(TransactionID txn_id) {
    Transaction* txn = GetTransaction(txn_id);
    if (txn) {
        Abort(txn);
    }
}

void TransactionManager::Abort(Transaction* txn) {
    if (!txn) return;
    
    txn->Abort();
    RemoveTransaction(txn->GetTransactionId());
}

Transaction* TransactionManager::GetTransaction(TransactionID txn_id) {
    std::shared_lock lock(txn_map_latch_);
    auto it = active_txns_.find(txn_id);
    return it != active_txns_.end() ? it->second.get() : nullptr;
}

bool TransactionManager::IsActive(TransactionID txn_id) const {
    std::shared_lock lock(txn_map_latch_);
    return active_txns_.find(txn_id) != active_txns_.end();
}

TransactionID TransactionManager::GetMinActiveTransactionId() const {
    std::shared_lock lock(txn_map_latch_);
    
    if (active_txns_.empty()) {
        return global_timestamp_.load();
    }
    
    TransactionID min_id = INVALID_TXN_ID;
    for (const auto& [id, txn] : active_txns_) {
        if (min_id == INVALID_TXN_ID || id < min_id) {
            min_id = id;
        }
    }
    
    return min_id;
}

void TransactionManager::RemoveTransaction(TransactionID txn_id) {
    std::unique_lock lock(txn_map_latch_);
    active_txns_.erase(txn_id);
}

}

void TransactionManager::AddDependency(TransactionID waiter, TransactionID holder) {
    std::lock_guard<std::mutex> lock(waits_for_latch_);
    waits_for_[waiter].insert(holder);
}

void TransactionManager::RemoveDependency(TransactionID waiter, TransactionID holder) {
    std::lock_guard<std::mutex> lock(waits_for_latch_);
    if (waits_for_.find(waiter) != waits_for_.end()) {
        waits_for_[waiter].erase(holder);
        if (waits_for_[waiter].empty()) {
            waits_for_.erase(waiter);
        }
    }
}

bool TransactionManager::CheckDeadlock(TransactionID txn_id) {
    std::lock_guard<std::mutex> lock(waits_for_latch_);
    return HasCycle(txn_id);
}

bool TransactionManager::HasCycle(TransactionID start_node) {
    std::unordered_set<TransactionID> visited;
    std::unordered_set<TransactionID> recursion_stack;
    
    // DFS helper
    std::function<bool(TransactionID)> dfs = [&](TransactionID node) -> bool {
        visited.insert(node);
        recursion_stack.insert(node);
        
        if (waits_for_.count(node)) {
            for (TransactionID neighbor : waits_for_[node]) {
                if (recursion_stack.count(neighbor)) return true; // Cycle detected
                if (visited.count(neighbor)) continue;
                if (dfs(neighbor)) return true;
            }
        }
        
        recursion_stack.erase(node);
        return false;
    };
    
    return dfs(start_node);
}

}  // namespace minidb
