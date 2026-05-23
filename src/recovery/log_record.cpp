#include "recovery/log_record.h"

namespace minidb {

// ============================================================================
// Helper for serialization
// ============================================================================

template<typename T>
void WriteToBuffer(std::vector<uint8_t>& buffer, const T& value) {
    const uint8_t* data = reinterpret_cast<const uint8_t*>(&value);
    buffer.insert(buffer.end(), data, data + sizeof(T));
}

template<typename T>
T ReadFromBuffer(const uint8_t*& data) {
    T value;
    std::memcpy(&value, data, sizeof(T));
    data += sizeof(T);
    return value;
}

// ============================================================================
// BeginLogRecord
// ============================================================================

BeginLogRecord::BeginLogRecord(TransactionID txn_id) {
    header_.type = LogRecordType::BEGIN;
    header_.txn_id = txn_id;
    header_.size = sizeof(LogRecordHeader);
}

std::vector<uint8_t> BeginLogRecord::Serialize() const {
    std::vector<uint8_t> buffer;
    buffer.reserve(sizeof(LogRecordHeader));
    WriteToBuffer(buffer, header_);
    return buffer;
}

void BeginLogRecord::Deserialize(const uint8_t* data) {
    header_ = ReadFromBuffer<LogRecordHeader>(data);
}

// ============================================================================
// CommitLogRecord
// ============================================================================

CommitLogRecord::CommitLogRecord(TransactionID txn_id) {
    header_.type = LogRecordType::COMMIT;
    header_.txn_id = txn_id;
    header_.size = sizeof(LogRecordHeader);
}

std::vector<uint8_t> CommitLogRecord::Serialize() const {
    std::vector<uint8_t> buffer;
    WriteToBuffer(buffer, header_);
    return buffer;
}

void CommitLogRecord::Deserialize(const uint8_t* data) {
    header_ = ReadFromBuffer<LogRecordHeader>(data);
}

// ============================================================================
// AbortLogRecord
// ============================================================================

AbortLogRecord::AbortLogRecord(TransactionID txn_id) {
    header_.type = LogRecordType::ABORT;
    header_.txn_id = txn_id;
    header_.size = sizeof(LogRecordHeader);
}

std::vector<uint8_t> AbortLogRecord::Serialize() const {
    std::vector<uint8_t> buffer;
    WriteToBuffer(buffer, header_);
    return buffer;
}

void AbortLogRecord::Deserialize(const uint8_t* data) {
    header_ = ReadFromBuffer<LogRecordHeader>(data);
}

// ============================================================================
// InsertLogRecord
// ============================================================================

InsertLogRecord::InsertLogRecord(TransactionID txn_id, TableID table_id,
                                 const RID& rid, const std::vector<uint8_t>& tuple_data)
    : table_id_(table_id), rid_(rid), tuple_data_(tuple_data) {
    header_.type = LogRecordType::INSERT;
    header_.txn_id = txn_id;
    header_.size = sizeof(LogRecordHeader) + sizeof(TableID) + sizeof(RID) + 
                   sizeof(uint32_t) + static_cast<uint32_t>(tuple_data.size());
}

std::vector<uint8_t> InsertLogRecord::Serialize() const {
    std::vector<uint8_t> buffer;
    WriteToBuffer(buffer, header_);
    WriteToBuffer(buffer, table_id_);
    WriteToBuffer(buffer, rid_);
    uint32_t tuple_size = static_cast<uint32_t>(tuple_data_.size());
    WriteToBuffer(buffer, tuple_size);
    buffer.insert(buffer.end(), tuple_data_.begin(), tuple_data_.end());
    return buffer;
}

void InsertLogRecord::Deserialize(const uint8_t* data) {
    header_ = ReadFromBuffer<LogRecordHeader>(data);
    table_id_ = ReadFromBuffer<TableID>(data);
    rid_ = ReadFromBuffer<RID>(data);
    uint32_t tuple_size = ReadFromBuffer<uint32_t>(data);
    tuple_data_.resize(tuple_size);
    std::memcpy(tuple_data_.data(), data, tuple_size);
}

// ============================================================================
// DeleteLogRecord
// ============================================================================

DeleteLogRecord::DeleteLogRecord(TransactionID txn_id, TableID table_id,
                                 const RID& rid, const std::vector<uint8_t>& tuple_data)
    : table_id_(table_id), rid_(rid), tuple_data_(tuple_data) {
    header_.type = LogRecordType::DELETE;
    header_.txn_id = txn_id;
    header_.size = sizeof(LogRecordHeader) + sizeof(TableID) + sizeof(RID) +
                   sizeof(uint32_t) + static_cast<uint32_t>(tuple_data.size());
}

std::vector<uint8_t> DeleteLogRecord::Serialize() const {
    std::vector<uint8_t> buffer;
    WriteToBuffer(buffer, header_);
    WriteToBuffer(buffer, table_id_);
    WriteToBuffer(buffer, rid_);
    uint32_t tuple_size = static_cast<uint32_t>(tuple_data_.size());
    WriteToBuffer(buffer, tuple_size);
    buffer.insert(buffer.end(), tuple_data_.begin(), tuple_data_.end());
    return buffer;
}

void DeleteLogRecord::Deserialize(const uint8_t* data) {
    header_ = ReadFromBuffer<LogRecordHeader>(data);
    table_id_ = ReadFromBuffer<TableID>(data);
    rid_ = ReadFromBuffer<RID>(data);
    uint32_t tuple_size = ReadFromBuffer<uint32_t>(data);
    tuple_data_.resize(tuple_size);
    std::memcpy(tuple_data_.data(), data, tuple_size);
}

// ============================================================================
// UpdateLogRecord
// ============================================================================

UpdateLogRecord::UpdateLogRecord(TransactionID txn_id, TableID table_id,
                                 const RID& rid,
                                 const std::vector<uint8_t>& old_data,
                                 const std::vector<uint8_t>& new_data)
    : table_id_(table_id), rid_(rid), old_data_(old_data), new_data_(new_data) {
    header_.type = LogRecordType::UPDATE;
    header_.txn_id = txn_id;
    header_.size = sizeof(LogRecordHeader) + sizeof(TableID) + sizeof(RID) +
                   sizeof(uint32_t) * 2 + 
                   static_cast<uint32_t>(old_data.size() + new_data.size());
}

std::vector<uint8_t> UpdateLogRecord::Serialize() const {
    std::vector<uint8_t> buffer;
    WriteToBuffer(buffer, header_);
    WriteToBuffer(buffer, table_id_);
    WriteToBuffer(buffer, rid_);
    
    uint32_t old_size = static_cast<uint32_t>(old_data_.size());
    WriteToBuffer(buffer, old_size);
    buffer.insert(buffer.end(), old_data_.begin(), old_data_.end());
    
    uint32_t new_size = static_cast<uint32_t>(new_data_.size());
    WriteToBuffer(buffer, new_size);
    buffer.insert(buffer.end(), new_data_.begin(), new_data_.end());
    
    return buffer;
}

void UpdateLogRecord::Deserialize(const uint8_t* data) {
    header_ = ReadFromBuffer<LogRecordHeader>(data);
    table_id_ = ReadFromBuffer<TableID>(data);
    rid_ = ReadFromBuffer<RID>(data);
    
    uint32_t old_size = ReadFromBuffer<uint32_t>(data);
    old_data_.resize(old_size);
    std::memcpy(old_data_.data(), data, old_size);
    data += old_size;
    
    uint32_t new_size = ReadFromBuffer<uint32_t>(data);
    new_data_.resize(new_size);
    std::memcpy(new_data_.data(), data, new_size);
}

// ============================================================================
// CheckpointLogRecord
// ============================================================================

CheckpointLogRecord::CheckpointLogRecord(const std::vector<TransactionID>& active_txns)
    : active_txns_(active_txns) {
    header_.type = LogRecordType::CHECKPOINT;
    header_.txn_id = INVALID_TXN_ID;
    header_.size = sizeof(LogRecordHeader) + sizeof(uint32_t) +
                   static_cast<uint32_t>(active_txns.size() * sizeof(TransactionID));
}

std::vector<uint8_t> CheckpointLogRecord::Serialize() const {
    std::vector<uint8_t> buffer;
    WriteToBuffer(buffer, header_);
    uint32_t num_txns = static_cast<uint32_t>(active_txns_.size());
    WriteToBuffer(buffer, num_txns);
    for (TransactionID txn_id : active_txns_) {
        WriteToBuffer(buffer, txn_id);
    }
    return buffer;
}

void CheckpointLogRecord::Deserialize(const uint8_t* data) {
    header_ = ReadFromBuffer<LogRecordHeader>(data);
    uint32_t num_txns = ReadFromBuffer<uint32_t>(data);
    active_txns_.resize(num_txns);
    for (uint32_t i = 0; i < num_txns; ++i) {
        active_txns_[i] = ReadFromBuffer<TransactionID>(data);
    }
}

}  // namespace minidb
