#pragma once

#include "common/types.h"
#include "common/rid.h"
#include <cstdint>
#include <cstring>
#include <vector>

namespace minidb {

/**
 * @brief Log record types for WAL
 */
enum class LogRecordType : uint8_t {
    INVALID = 0,
    BEGIN,          // Transaction begin
    COMMIT,         // Transaction commit
    ABORT,          // Transaction abort
    INSERT,         // Insert a new record
    DELETE,         // Delete a record  
    UPDATE,         // Update a record
    CHECKPOINT,     // Checkpoint marker
    END             // Transaction end (after undo complete)
};

/**
 * @brief Log Record Header
 * 
 * Common header for all log records
 */
struct LogRecordHeader {
    uint32_t size;           // Total record size (including header)
    LSN lsn;                 // Log Sequence Number
    LSN prev_lsn;            // Previous LSN for this transaction
    TransactionID txn_id;    // Transaction ID
    LogRecordType type;      // Record type
    uint8_t padding[3];      // Alignment
    
    LogRecordHeader()
        : size(0), lsn(INVALID_LSN), prev_lsn(INVALID_LSN)
        , txn_id(INVALID_TXN_ID), type(LogRecordType::INVALID) {
        std::memset(padding, 0, sizeof(padding));
    }
};

static_assert(sizeof(LogRecordHeader) == 40, "LogRecordHeader should be 40 bytes");

/**
 * @brief Base Log Record
 */
class LogRecord {
public:
    LogRecord() = default;
    virtual ~LogRecord() = default;
    
    // Getters
    uint32_t GetSize() const { return header_.size; }
    LSN GetLSN() const { return header_.lsn; }
    LSN GetPrevLSN() const { return header_.prev_lsn; }
    TransactionID GetTxnId() const { return header_.txn_id; }
    LogRecordType GetType() const { return header_.type; }
    
    // Setters
    void SetLSN(LSN lsn) { header_.lsn = lsn; }
    void SetPrevLSN(LSN prev_lsn) { header_.prev_lsn = prev_lsn; }
    
    // Serialization
    virtual std::vector<uint8_t> Serialize() const = 0;
    virtual void Deserialize(const uint8_t* data) = 0;
    
protected:
    LogRecordHeader header_;
};

// ============================================================================
// Specific Log Record Types
// ============================================================================

/**
 * @brief BEGIN log record
 */
class BeginLogRecord : public LogRecord {
public:
    explicit BeginLogRecord(TransactionID txn_id);
    
    std::vector<uint8_t> Serialize() const override;
    void Deserialize(const uint8_t* data) override;
};

/**
 * @brief COMMIT log record
 */
class CommitLogRecord : public LogRecord {
public:
    explicit CommitLogRecord(TransactionID txn_id);
    
    std::vector<uint8_t> Serialize() const override;
    void Deserialize(const uint8_t* data) override;
};

/**
 * @brief ABORT log record
 */
class AbortLogRecord : public LogRecord {
public:
    explicit AbortLogRecord(TransactionID txn_id);
    
    std::vector<uint8_t> Serialize() const override;
    void Deserialize(const uint8_t* data) override;
};

/**
 * @brief INSERT log record
 * 
 * Format: [Header | TableID | RID | TupleSize | TupleData]
 */
class InsertLogRecord : public LogRecord {
public:
    InsertLogRecord(TransactionID txn_id, TableID table_id, 
                    const RID& rid, const std::vector<uint8_t>& tuple_data);
    InsertLogRecord() = default;
    
    TableID GetTableId() const { return table_id_; }
    RID GetRID() const { return rid_; }
    const std::vector<uint8_t>& GetTupleData() const { return tuple_data_; }
    
    std::vector<uint8_t> Serialize() const override;
    void Deserialize(const uint8_t* data) override;
    
private:
    TableID table_id_ = 0;
    RID rid_;
    std::vector<uint8_t> tuple_data_;
};

/**
 * @brief DELETE log record
 * 
 * Format: [Header | TableID | RID | TupleSize | TupleData]
 */
class DeleteLogRecord : public LogRecord {
public:
    DeleteLogRecord(TransactionID txn_id, TableID table_id,
                    const RID& rid, const std::vector<uint8_t>& tuple_data);
    DeleteLogRecord() = default;
    
    TableID GetTableId() const { return table_id_; }
    RID GetRID() const { return rid_; }
    const std::vector<uint8_t>& GetTupleData() const { return tuple_data_; }
    
    std::vector<uint8_t> Serialize() const override;
    void Deserialize(const uint8_t* data) override;
    
private:
    TableID table_id_ = 0;
    RID rid_;
    std::vector<uint8_t> tuple_data_;
};

/**
 * @brief UPDATE log record
 * 
 * Format: [Header | TableID | RID | OldSize | OldData | NewSize | NewData]
 */
class UpdateLogRecord : public LogRecord {
public:
    UpdateLogRecord(TransactionID txn_id, TableID table_id, const RID& rid,
                    const std::vector<uint8_t>& old_data,
                    const std::vector<uint8_t>& new_data);
    UpdateLogRecord() = default;
    
    TableID GetTableId() const { return table_id_; }
    RID GetRID() const { return rid_; }
    const std::vector<uint8_t>& GetOldData() const { return old_data_; }
    const std::vector<uint8_t>& GetNewData() const { return new_data_; }
    
    std::vector<uint8_t> Serialize() const override;
    void Deserialize(const uint8_t* data) override;
    
private:
    TableID table_id_ = 0;
    RID rid_;
    std::vector<uint8_t> old_data_;
    std::vector<uint8_t> new_data_;
};

/**
 * @brief CHECKPOINT log record
 * 
 * Format: [Header | NumActiveTxns | TxnID1 | TxnID2 | ...]
 */
class CheckpointLogRecord : public LogRecord {
public:
    explicit CheckpointLogRecord(const std::vector<TransactionID>& active_txns);
    CheckpointLogRecord() = default;
    
    const std::vector<TransactionID>& GetActiveTxns() const { return active_txns_; }
    
    std::vector<uint8_t> Serialize() const override;
    void Deserialize(const uint8_t* data) override;
    
private:
    std::vector<TransactionID> active_txns_;
};

}  // namespace minidb
