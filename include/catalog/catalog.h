#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <mutex>

#include "common/types.h"
#include "catalog/schema.h"
#include "storage/heap_file.h"
#include "index/bplus_tree.h"
#include "common/buffer_pool.h"

namespace minidb {

/**
 * @brief Metadata for a table
 */
struct TableMetadata {
    Schema schema;
    std::string name;
    TableID table_id;
    std::unique_ptr<HeapFile> table; // Manages the underlying file

    TableMetadata(Schema schema, std::string name, TableID table_id, std::unique_ptr<HeapFile> table)
        : schema(std::move(schema)), name(std::move(name)), table_id(table_id), table(std::move(table)) {}
};

/**
 * @brief Metadata for an index
 */
struct IndexMetadata {
    std::string name;
    std::string table_name;
    const Schema* key_schema; // Pointer to key schema
    std::unique_ptr<Schema> owned_key_schema; // Owner if needed (for persistence)
    std::vector<ColumnID> key_attrs;
    std::unique_ptr<BPlusTree> index;
    IndexID index_id;

    IndexMetadata(std::string name, std::string table_name, const Schema* key_schema_ptr, 
                  std::vector<ColumnID> key_attrs, std::unique_ptr<BPlusTree> index, IndexID index_id)
        : name(std::move(name)), table_name(std::move(table_name)), key_schema(key_schema_ptr),
          key_attrs(std::move(key_attrs)), index(std::move(index)), index_id(index_id) {}
          
    // Constructor for loading where we own the schema
    IndexMetadata(std::string name, std::string table_name, std::unique_ptr<Schema> owned_schema, 
                  std::vector<ColumnID> key_attrs, std::unique_ptr<BPlusTree> index, IndexID index_id)
        : name(std::move(name)), table_name(std::move(table_name)), key_schema(owned_schema.get()),
          owned_key_schema(std::move(owned_schema)),
          key_attrs(std::move(key_attrs)), index(std::move(index)), index_id(index_id) {}
};

/**
 * @brief Catalog manages table and index metadata
 */
class Catalog {
public:
    explicit Catalog(BufferPoolManager* bpm);
    
    // Create a new table
    TableMetadata* CreateTable(const std::string& table_name, const Schema& schema);
    
    // Get table by name
    TableMetadata* GetTable(const std::string& table_name);
    
    // Get table by ID
    TableMetadata* GetTable(TableID table_id);
    
    // Create a new index
    IndexMetadata* CreateIndex(const std::string& index_name, const std::string& table_name,
                               const Schema& key_schema, const std::vector<ColumnID>& key_attrs);
    
    // Get index by name
    IndexMetadata* GetIndex(const std::string& index_name, const std::string& table_name);

    // Get all indexes for a table
    std::vector<IndexMetadata*> GetTableIndexes(const std::string& table_name);

    // Persistence
    void Save(const std::string& catalog_path);
    void Load(const std::string& catalog_path);

private:
    BufferPoolManager* bpm_;
    
    std::unordered_map<TableID, std::unique_ptr<TableMetadata>> tables_;
    std::unordered_map<std::string, TableID> table_names_;
    TableID next_table_id_;
    
    std::unordered_map<IndexID, std::unique_ptr<IndexMetadata>> indexes_;
    std::unordered_map<std::string, std::unordered_map<std::string, IndexID>> index_names_; // table_name -> index_name -> index_id
    IndexID next_index_id_;
    
    std::mutex mutex_;
};

}  // namespace minidb
