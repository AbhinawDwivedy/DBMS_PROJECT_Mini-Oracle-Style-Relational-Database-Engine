#include "recovery/wal_manager.h"
#include <filesystem>

namespace minidb {

WALManager::WALManager(const std::string& log_dir)
    : current_lsn_(1)
    , flushed_lsn_(0) {
    
    // Ensure log directory exists
    std::filesystem::create_directories(log_dir);
    
    log_path_ = log_dir + "/wal.log";
    
    // Open log file in append mode
    log_file_.open(log_path_, std::ios::binary | std::ios::app);
    
    // Initialize log buffer
    auto& config = Config::GetInstance();
    log_buffer_.resize(config.log_buffer_size);
    buffer_offset_ = 0;
}

WALManager::~WALManager() {
    Flush();
    if (log_file_.is_open()) {
        log_file_.close();
    }
}

LSN WALManager::AppendLogRecord(LogRecord* record) {
    std::lock_guard<std::mutex> lock(log_latch_);
    
    // Assign LSN
    LSN lsn = current_lsn_.fetch_add(1);
    record->SetLSN(lsn);
    
    // Set prev_lsn for transaction chain
    LSN prev_lsn = GetLastLSN(record->GetTxnId());
    record->SetPrevLSN(prev_lsn);
    SetLastLSN(record->GetTxnId(), lsn);
    
    // Serialize and write to buffer
    std::vector<uint8_t> data = record->Serialize();
    WriteToBuffer(data);
    
    return lsn;
}

void WALManager::WriteToBuffer(const std::vector<uint8_t>& data) {
    // Check if buffer has enough space
    if (buffer_offset_ + data.size() > log_buffer_.size()) {
        FlushBuffer();
    }
    
    // Copy to buffer
    std::memcpy(log_buffer_.data() + buffer_offset_, data.data(), data.size());
    buffer_offset_ += data.size();
}

void WALManager::FlushBuffer() {
    if (buffer_offset_ == 0) return;
    
    // Write buffer to file
    log_file_.write(reinterpret_cast<const char*>(log_buffer_.data()), buffer_offset_);
    log_file_.flush();
    
    // Update flushed LSN
    flushed_lsn_.store(current_lsn_.load() - 1);
    
    // Reset buffer
    buffer_offset_ = 0;
}

void WALManager::FlushToLSN(LSN target_lsn) {
    std::lock_guard<std::mutex> lock(log_latch_);
    
    if (target_lsn > flushed_lsn_.load()) {
        FlushBuffer();
    }
}

void WALManager::Flush() {
    std::lock_guard<std::mutex> lock(log_latch_);
    FlushBuffer();
}

std::unique_ptr<LogRecord> WALManager::ReadLogRecord(size_t offset) {
    // Open log file for reading
    std::ifstream file(log_path_, std::ios::binary);
    if (!file.is_open()) {
        return nullptr;
    }
    
    file.seekg(static_cast<std::streamoff>(offset));
    
    // Read header first
    LogRecordHeader header;
    file.read(reinterpret_cast<char*>(&header), sizeof(header));
    
    if (file.gcount() < static_cast<std::streamsize>(sizeof(header))) {
        return nullptr;
    }
    
    // Read full record
    file.seekg(static_cast<std::streamoff>(offset));
    std::vector<uint8_t> data(header.size);
    file.read(reinterpret_cast<char*>(data.data()), header.size);
    
    // Deserialize based on type
    std::unique_ptr<LogRecord> record;
    switch (header.type) {
        case LogRecordType::BEGIN:
            record = std::make_unique<BeginLogRecord>(header.txn_id);
            break;
        case LogRecordType::COMMIT:
            record = std::make_unique<CommitLogRecord>(header.txn_id);
            break;
        case LogRecordType::ABORT:
            record = std::make_unique<AbortLogRecord>(header.txn_id);
            break;
        case LogRecordType::INSERT:
            record = std::make_unique<InsertLogRecord>();
            break;
        case LogRecordType::DELETE:
            record = std::make_unique<DeleteLogRecord>();
            break;
        case LogRecordType::UPDATE:
            record = std::make_unique<UpdateLogRecord>();
            break;
        case LogRecordType::CHECKPOINT:
            record = std::make_unique<CheckpointLogRecord>(std::vector<TransactionID>());
            break;
        default:
            return nullptr;
    }
    
    record->Deserialize(data.data());
    return record;
}

LSN WALManager::GetLastLSN(TransactionID txn_id) {
    std::lock_guard<std::mutex> lock(txn_latch_);
    auto it = txn_last_lsn_.find(txn_id);
    return it != txn_last_lsn_.end() ? it->second : INVALID_LSN;
}

void WALManager::SetLastLSN(TransactionID txn_id, LSN lsn) {
    std::lock_guard<std::mutex> lock(txn_latch_);
    txn_last_lsn_[txn_id] = lsn;
}

}  // namespace minidb
