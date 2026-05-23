#pragma once

#include "common/types.h"
#include <string>
#include <fstream>
#include <unordered_map>
#include <mutex>
#include <memory>

namespace minidb {

/**
 * @brief File Manager for disk I/O operations
 * 
 * Manages all disk I/O at page granularity.
 * Provides methods to read/write pages to/from disk files.
 * 
 * Oracle Parallel: Similar to Oracle's data file I/O layer
 */
class FileManager {
public:
    explicit FileManager(const std::string& base_directory);
    ~FileManager();
    
    // Disable copy
    FileManager(const FileManager&) = delete;
    FileManager& operator=(const FileManager&) = delete;
    
    // ========================================================================
    // File Operations
    // ========================================================================
    
    /**
     * Create a new file and return its identifier
     * @param filename Name of the file (relative to base directory)
     * @return true if created successfully
     */
    bool CreateFile(const std::string& filename);
    
    /**
     * Open an existing file
     * @param filename Name of the file
     * @return true if opened successfully
     */
    bool OpenFile(const std::string& filename);
    
    /**
     * Close a file
     * @param filename Name of the file
     */
    void CloseFile(const std::string& filename);
    
    /**
     * Check if file exists
     */
    bool FileExists(const std::string& filename) const;
    
    /**
     * Delete a file
     */
    bool DeleteFile(const std::string& filename);
    
    // ========================================================================
    // Page I/O Operations
    // ========================================================================
    
    /**
     * Read a page from disk
     * @param filename File to read from
     * @param page_id Page number to read
     * @param data Buffer to read into (must be PAGE_SIZE bytes)
     * @return true if read successfully
     */
    bool ReadPage(const std::string& filename, PageID page_id, char* data);
    
    /**
     * Write a page to disk
     * @param filename File to write to
     * @param page_id Page number to write
     * @param data Buffer to write from (must be PAGE_SIZE bytes)
     * @return true if written successfully
     */
    bool WritePage(const std::string& filename, PageID page_id, const char* data);
    
    /**
     * Allocate a new page in a file
     * @param filename File to allocate in
     * @return Page ID of the new page
     */
    PageID AllocatePage(const std::string& filename);
    
    /**
     * Get the number of pages in a file
     */
    PageID GetNumPages(const std::string& filename);
    
    // ========================================================================
    // Flush
    // ========================================================================
    
    /**
     * Flush all pending writes for a file
     */
    void FlushFile(const std::string& filename);
    
    /**
     * Flush all open files
     */
    void FlushAll();
    
    // ========================================================================
    // Statistics
    // ========================================================================
    
    uint64_t GetReadCount() const { return read_count_; }
    uint64_t GetWriteCount() const { return write_count_; }
    void ResetStats() { read_count_ = 0; write_count_ = 0; }

private:
    std::string base_directory_;
    
    // File handles map
    struct FileHandle {
        std::fstream stream;
        PageID num_pages;
        std::mutex mutex;
    };
    
    std::unordered_map<std::string, std::unique_ptr<FileHandle>> files_;
    std::mutex files_mutex_;
    
    // I/O statistics
    uint64_t read_count_ = 0;
    uint64_t write_count_ = 0;
    
    // Helper to get full path
    std::string GetFullPath(const std::string& filename) const;
    
    // Helper to get or open file handle
    FileHandle* GetFileHandle(const std::string& filename);
};

}  // namespace minidb
