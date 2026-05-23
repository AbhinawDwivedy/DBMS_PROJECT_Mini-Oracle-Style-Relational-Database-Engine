#include "common/file_manager.h"
#include <filesystem>
#include <iostream>

namespace minidb {

namespace fs = std::filesystem;

FileManager::FileManager(const std::string& base_directory)
    : base_directory_(base_directory) {
    // Create base directory if it doesn't exist
    if (!fs::exists(base_directory_)) {
        fs::create_directories(base_directory_);
    }
}

FileManager::~FileManager() {
    FlushAll();
    std::lock_guard<std::mutex> lock(files_mutex_);
    files_.clear();  // Close all files
}

std::string FileManager::GetFullPath(const std::string& filename) const {
    return base_directory_ + "/" + filename;
}

FileManager::FileHandle* FileManager::GetFileHandle(const std::string& filename) {
    std::lock_guard<std::mutex> lock(files_mutex_);
    
    auto it = files_.find(filename);
    if (it != files_.end()) {
        return it->second.get();
    }
    
    return nullptr;
}

bool FileManager::CreateFile(const std::string& filename) {
    std::lock_guard<std::mutex> lock(files_mutex_);
    
    std::string full_path = GetFullPath(filename);
    
    // Create parent directories if needed
    fs::path path(full_path);
    if (path.has_parent_path() && !fs::exists(path.parent_path())) {
        fs::create_directories(path.parent_path());
    }
    
    // Create new file
    auto handle = std::make_unique<FileHandle>();
    handle->stream.open(full_path, 
        std::ios::in | std::ios::out | std::ios::binary | std::ios::trunc);
    
    if (!handle->stream.is_open()) {
        return false;
    }
    
    handle->num_pages = 0;
    files_[filename] = std::move(handle);
    return true;
}

bool FileManager::OpenFile(const std::string& filename) {
    std::lock_guard<std::mutex> lock(files_mutex_);
    
    // Check if already open
    if (files_.find(filename) != files_.end()) {
        return true;
    }
    
    std::string full_path = GetFullPath(filename);
    
    if (!fs::exists(full_path)) {
        return false;
    }
    
    auto handle = std::make_unique<FileHandle>();
    handle->stream.open(full_path, 
        std::ios::in | std::ios::out | std::ios::binary);
    
    if (!handle->stream.is_open()) {
        return false;
    }
    
    // Get file size to determine number of pages
    handle->stream.seekg(0, std::ios::end);
    auto file_size = handle->stream.tellg();
    handle->num_pages = static_cast<PageID>(file_size / PAGE_SIZE);
    
    files_[filename] = std::move(handle);
    return true;
}

void FileManager::CloseFile(const std::string& filename) {
    std::lock_guard<std::mutex> lock(files_mutex_);
    
    auto it = files_.find(filename);
    if (it != files_.end()) {
        it->second->stream.close();
        files_.erase(it);
    }
}

bool FileManager::FileExists(const std::string& filename) const {
    return fs::exists(GetFullPath(filename));
}

bool FileManager::DeleteFile(const std::string& filename) {
    // Close file first if open
    CloseFile(filename);
    
    std::string full_path = GetFullPath(filename);
    if (fs::exists(full_path)) {
        return fs::remove(full_path);
    }
    return false;
}

bool FileManager::ReadPage(const std::string& filename, PageID page_id, char* data) {
    FileHandle* handle = GetFileHandle(filename);
    if (!handle) {
        // Try to open the file
        if (!OpenFile(filename)) {
            return false;
        }
        handle = GetFileHandle(filename);
    }
    
    if (!handle || page_id >= handle->num_pages) {
        return false;
    }
    
    std::lock_guard<std::mutex> lock(handle->mutex);
    
    size_t offset = static_cast<size_t>(page_id) * PAGE_SIZE;
    handle->stream.seekg(offset);
    handle->stream.read(data, PAGE_SIZE);
    
    ++read_count_;
    
    return handle->stream.good();
}

bool FileManager::WritePage(const std::string& filename, PageID page_id, const char* data) {
    FileHandle* handle = GetFileHandle(filename);
    if (!handle) {
        return false;
    }
    
    std::lock_guard<std::mutex> lock(handle->mutex);
    
    // Extend file if necessary
    while (page_id >= handle->num_pages) {
        char zeros[PAGE_SIZE] = {0};
        size_t offset = static_cast<size_t>(handle->num_pages) * PAGE_SIZE;
        handle->stream.seekp(offset);
        handle->stream.write(zeros, PAGE_SIZE);
        handle->num_pages++;
    }
    
    size_t offset = static_cast<size_t>(page_id) * PAGE_SIZE;
    handle->stream.seekp(offset);
    handle->stream.write(data, PAGE_SIZE);
    
    ++write_count_;
    
    return handle->stream.good();
}

PageID FileManager::AllocatePage(const std::string& filename) {
    FileHandle* handle = GetFileHandle(filename);
    if (!handle) {
        return INVALID_PAGE_ID;
    }
    
    std::lock_guard<std::mutex> lock(handle->mutex);
    
    PageID new_page_id = handle->num_pages;
    
    // Write an empty page to extend the file
    char zeros[PAGE_SIZE] = {0};
    size_t offset = static_cast<size_t>(new_page_id) * PAGE_SIZE;
    handle->stream.seekp(offset);
    handle->stream.write(zeros, PAGE_SIZE);
    
    if (handle->stream.good()) {
        handle->num_pages++;
        return new_page_id;
    }
    
    return INVALID_PAGE_ID;
}

PageID FileManager::GetNumPages(const std::string& filename) {
    FileHandle* handle = GetFileHandle(filename);
    if (!handle) {
        if (!OpenFile(filename)) {
            return 0;
        }
        handle = GetFileHandle(filename);
    }
    
    if (!handle) return 0;
    
    std::lock_guard<std::mutex> lock(handle->mutex);
    return handle->num_pages;
}

void FileManager::FlushFile(const std::string& filename) {
    FileHandle* handle = GetFileHandle(filename);
    if (handle) {
        std::lock_guard<std::mutex> lock(handle->mutex);
        handle->stream.flush();
    }
}

void FileManager::FlushAll() {
    std::lock_guard<std::mutex> lock(files_mutex_);
    for (auto& [name, handle] : files_) {
        std::lock_guard<std::mutex> file_lock(handle->mutex);
        handle->stream.flush();
    }
}

}  // namespace minidb
