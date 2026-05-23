#pragma once

#include <string>
#include <cstdint>

namespace minidb {

/**
 * @brief Database configuration settings
 * 
 * Central configuration for all database subsystems.
 * Can be loaded from file or set programmatically.
 */
struct Config {
    // ========================================================================
    // Storage Configuration
    // ========================================================================
    
    // Base directory for all database files
    std::string data_directory = "./data";
    
    // Directory for table heap files
    std::string tables_directory = "./data/tables";
    
    // Directory for index files
    std::string indexes_directory = "./data/indexes";
    
    // Directory for WAL logs
    std::string logs_directory = "./data/logs";

    // Size of WAL buffer
    size_t log_buffer_size = 4096;
    
    // ========================================================================
    // Buffer Pool Configuration
    // ========================================================================
    
    // Number of pages in buffer pool
    size_t buffer_pool_size = 1024;
    
    // Enable direct I/O (bypass OS cache)
    bool enable_direct_io = false;
    
    // ========================================================================
    // Cost Model Configuration
    // ========================================================================
    
    // Cost weight for sequential disk I/O (reading one page)
    double io_cost_per_page = 1.0;
    
    // Cost weight for random disk I/O (index lookup)
    double random_io_cost_per_page = 4.0;
    
    // Cost weight for CPU operations (per tuple)
    double cpu_cost_per_tuple = 0.01;
    
    // Selectivity threshold below which index scan is preferred
    double index_selectivity_threshold = 0.15;
    
    // ========================================================================
    // B+ Tree Configuration
    // ========================================================================
    
    // Order of B+ tree (max children per internal node)
    size_t bplus_tree_order = 128;
    
    // ========================================================================
    // Transaction Configuration
    // ========================================================================
    
    // Enable MVCC
    bool enable_mvcc = true;
    
    // Maximum concurrent transactions
    size_t max_concurrent_transactions = 100;
    
    // ========================================================================
    // Recovery Configuration
    // ========================================================================
    
    // Enable Write-Ahead Logging
    bool enable_wal = true;
    
    // Checkpoint interval (number of transactions)
    size_t checkpoint_interval = 100;
    
    // Force log flush on commit
    bool force_log_flush_on_commit = true;
    
    // ========================================================================
    // Debug Configuration
    // ========================================================================
    
    // Enable verbose logging
    bool verbose_logging = false;
    
    // Enable query plan explain
    bool enable_explain = true;
    
    // ========================================================================
    // Singleton Access
    // ========================================================================
    
    static Config& GetInstance() {
        static Config instance;
        return instance;
    }
    
private:
    Config() = default;
};

}  // namespace minidb
