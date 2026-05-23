#pragma once

#include <string>
#include <fstream>
#include <chrono>
#include <mutex>
#include <iomanip>
#include <sstream>

namespace minidb {

/**
 * @brief Log levels for query logging
 */
enum class LogLevel {
    DEBUG = 0,
    INFO = 1,
    WARN = 2,
    ERROR = 3
};

/**
 * @brief Query Logger for tracking all SQL operations
 * 
 * Logs queries with timestamps, execution times, and status.
 * Useful for debugging, auditing, and performance analysis.
 */
class QueryLogger {
public:
    QueryLogger() : log_level_(LogLevel::INFO), enabled_(true) {}
    
    ~QueryLogger() {
        if (log_file_.is_open()) {
            log_file_.close();
        }
    }
    
    /**
     * Set the log file path
     */
    void SetLogFile(const std::string& path) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (log_file_.is_open()) {
            log_file_.close();
        }
        log_file_.open(path, std::ios::app);
        if (log_file_.is_open()) {
            log_file_ << "\n=== MiniOracleDB Query Log Started ===\n";
            log_file_ << "Timestamp: " << GetTimestamp() << "\n";
            log_file_ << "========================================\n\n";
        }
    }
    
    /**
     * Set minimum log level
     */
    void SetLogLevel(LogLevel level) {
        log_level_ = level;
    }
    
    /**
     * Enable/disable logging
     */
    void SetEnabled(bool enabled) {
        enabled_ = enabled;
    }
    
    /**
     * Log a query execution
     */
    void LogQuery(const std::string& sql, double execution_time_ms, bool success = true) {
        if (!enabled_ || log_level_ > LogLevel::INFO) return;
        
        std::lock_guard<std::mutex> lock(mutex_);
        std::string entry = FormatLogEntry(
            success ? "INFO" : "ERROR",
            sql,
            execution_time_ms
        );
        
        WriteLog(entry);
    }
    
    /**
     * Log an error
     */
    void LogError(const std::string& sql, const std::string& error) {
        if (!enabled_) return;
        
        std::lock_guard<std::mutex> lock(mutex_);
        std::string entry = FormatErrorEntry(sql, error);
        WriteLog(entry);
    }
    
    /**
     * Log debug information
     */
    void LogDebug(const std::string& message) {
        if (!enabled_ || log_level_ > LogLevel::DEBUG) return;
        
        std::lock_guard<std::mutex> lock(mutex_);
        std::string entry = "[" + GetTimestamp() + "] DEBUG: " + message + "\n";
        WriteLog(entry);
    }
    
    /**
     * Log a warning
     */
    void LogWarn(const std::string& message) {
        if (!enabled_ || log_level_ > LogLevel::WARN) return;
        
        std::lock_guard<std::mutex> lock(mutex_);
        std::string entry = "[" + GetTimestamp() + "] WARN: " + message + "\n";
        WriteLog(entry);
    }

private:
    std::ofstream log_file_;
    std::mutex mutex_;
    LogLevel log_level_;
    bool enabled_;
    
    std::string GetTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        std::stringstream ss;
        ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        ss << "." << std::setfill('0') << std::setw(3) << ms.count();
        return ss.str();
    }
    
    std::string FormatLogEntry(const std::string& level, const std::string& sql, 
                               double execution_time_ms) {
        std::stringstream ss;
        ss << "[" << GetTimestamp() << "] " << level << "\n";
        ss << "  SQL: " << sql << "\n";
        ss << "  Time: " << std::fixed << std::setprecision(3) 
           << execution_time_ms << " ms\n\n";
        return ss.str();
    }
    
    std::string FormatErrorEntry(const std::string& sql, const std::string& error) {
        std::stringstream ss;
        ss << "[" << GetTimestamp() << "] ERROR\n";
        ss << "  SQL: " << sql << "\n";
        ss << "  Error: " << error << "\n\n";
        return ss.str();
    }
    
    void WriteLog(const std::string& entry) {
        // Write to file if open
        if (log_file_.is_open()) {
            log_file_ << entry;
            log_file_.flush();
        }
        // Also write errors to stderr
        // (queries logged at INFO level, not repeated to console)
    }
};

}  // namespace minidb
