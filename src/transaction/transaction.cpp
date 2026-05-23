#include "transaction/transaction.h"

namespace minidb {

Transaction::Transaction(TransactionID txn_id, IsolationLevel isolation)
    : txn_id_(txn_id)
    , state_(TransactionState::GROWING)
    , isolation_level_(isolation)
    , snapshot_ts_(txn_id)  // Default: snapshot at transaction start
    , start_time_(std::chrono::steady_clock::now()) {}

void Transaction::Commit() {
    state_ = TransactionState::COMMITTED;
}

void Transaction::Abort() {
    state_ = TransactionState::ABORTED;
}

}  // namespace minidb
