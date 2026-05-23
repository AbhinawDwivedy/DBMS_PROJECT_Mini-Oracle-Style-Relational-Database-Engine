#pragma once

#include "common/types.h"
#include "common/config.h"
#include "recovery/log_record.h"
#include <string>
#include <fstream>
#include <mutex>
#include <atomic>
#include <memory>
#include <vector>
#include <unordered_map>

namespace minidb {

/**
 * @brief Write-Ahead Log Manager
 * 
 * Manages the write-ahead log for crash recovery:
 * - Appends log records before modifications
 * - Assigns LSNs (Log Sequence Numbers)
 * - Forces log to disk on commit
 * 
 * Oracle Parallel: Similar to Oracle's REDO log
 */
class WALManager {
public:
    WALManager(const std::string& log_dir);
    ~WALManager();
    
    // ========================================================================
    // Log Writing
    // ========================================================================
    
    /**
     * Append a log record
     * @return Assigned LSN
     */
    LSN AppendLogRecord(LogRecord* record);
    
    /**
     * Force log to disk up to specified LSN
     */
    void FlushToLSN(LSN target_lsn);
    
    /**
     * Force all pending log records to disk
     */
    void Flush();
    
    // ========================================================================
    // Log Reading (for Recovery)
    // ========================================================================
    
    /**
     * Read log record at specified offset
     */
    std::unique_ptr<LogRecord> ReadLogRecord(size_t offset);
    
    /**
     * Get current LSN
     */
    LSN GetCurrentLSN() const { return current_lsn_.load(); }
    
    /**
     * Get flushed LSN
     */
    LSN GetFlushedLSN() const { return flushed_lsn_.load(); }
    
    // ========================================================================
    // Transaction Management
    // ========================================================================
    
    /**
     * Get last LSN for a transaction
     */
    LSN GetLastLSN(TransactionID txn_id);
    
    /**
     * Set last LSN for a transaction
     */
    void SetLastLSN(TransactionID txn_id, LSN lsn);
    
private:
    std::string log_path_;
    std::ofstream log_file_;
    std::mutex log_latch_;
    
    std::atomic<LSN> current_lsn_;
    std::atomic<LSN> flushed_lsn_;
    
    // Transaction -> Last LSN mapping
    std::unordered_map<TransactionID, LSN> txn_last_lsn_;
    std::mutex txn_latch_;
    
    // Log buffer
    std::vector<uint8_t> log_buffer_;
    size_t buffer_offset_ = 0;
    
    void WriteToBuffer(const std::vector<uint8_t>& data);
    void FlushBuffer();
};

}  // namespace minidb
