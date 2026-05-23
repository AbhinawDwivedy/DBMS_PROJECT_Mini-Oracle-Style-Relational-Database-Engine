#include "catalog/catalog.h"
#include "common/config.h"

namespace minidb {

Catalog::Catalog(BufferPoolManager* bpm) 
    : bpm_(bpm), next_table_id_(0), next_index_id_(0) {}

TableMetadata* Catalog::CreateTable(const std::string& table_name, const Schema& schema) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (table_names_.find(table_name) != table_names_.end()) {
        return nullptr; // Table already exists
    }
    
    TableID table_id = next_table_id_++;
    
    // Create underlying heap file
    auto heap_file = std::make_unique<HeapFile>(bpm_, table_name + ".db", table_id, schema);
    
    auto metadata = std::make_unique<TableMetadata>(schema, table_name, table_id, std::move(heap_file));
    TableMetadata* result = metadata.get();
    
    tables_[table_id] = std::move(metadata);
    table_names_[table_name] = table_id;
    
    return result;
}

TableMetadata* Catalog::GetTable(const std::string& table_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = table_names_.find(table_name);
    if (it == table_names_.end()) {
        return nullptr;
    }
    
    return tables_[it->second].get();
}

TableMetadata* Catalog::GetTable(TableID table_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = tables_.find(table_id);
    if (it == tables_.end()) {
        return nullptr;
    }
    
    return it->second.get();
}

IndexMetadata* Catalog::CreateIndex(const std::string& index_name, const std::string& table_name,
                                    const Schema& key_schema, const std::vector<ColumnID>& key_attrs) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto table_it = table_names_.find(table_name);
    if (table_it == table_names_.end()) {
        return nullptr; // Table not found
    }
    
    if (index_names_[table_name].find(index_name) != index_names_[table_name].end()) {
        return nullptr; // Index already exists
    }
    
    IndexID index_id = next_index_id_++;
    
    // Create underlying B+ tree
    // Assuming key_schema has only 1 column for now or BPlusTree supports composite keys?
    // BPlusTree ctor takes DataType key_type.
    // If key_schema has 1 column, use its type.
    DataType key_type = DataType::INTEGER; // Default
    if (key_schema.GetColumnCount() > 0) {
        key_type = key_schema.GetColumn(0).type;
    }
    
    auto index = std::make_unique<BPlusTree>(bpm_, index_name + ".idx", key_type);
    
    auto metadata = std::make_unique<IndexMetadata>(index_name, table_name, &key_schema, 
                                                    key_attrs, std::move(index), index_id);
    IndexMetadata* result = metadata.get();
    
    indexes_[index_id] = std::move(metadata);
    index_names_[table_name][index_name] = index_id;
    
    return result;
}

IndexMetadata* Catalog::GetIndex(const std::string& index_name, const std::string& table_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto table_it = index_names_.find(table_name);
    if (table_it == index_names_.end()) {
        return nullptr;
    }
    
    auto index_it = table_it->second.find(index_name);
    if (index_it == table_it->second.end()) {
        return nullptr;
    }
    
    return indexes_[index_it->second].get();
}

std::vector<IndexMetadata*> Catalog::GetTableIndexes(const std::string& table_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<IndexMetadata*> result;
    
    auto table_it = index_names_.find(table_name);
    if (table_it == index_names_.end()) {
        return result;
    }
    
    for (const auto& pair : table_it->second) {
        result.push_back(indexes_[pair.second].get());
    }
    
    return result;
}

void Catalog::Save(const std::string& catalog_path) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream out(catalog_path);
    if (!out.is_open()) {
        return; // or throw exception
    }
    
    // Save next IDs
    out << next_table_id_ << " " << next_index_id_ << "\n";
    
    // Save Tables
    out << tables_.size() << "\n";
    for (const auto& pair : tables_) {
        const auto& table = pair.second;
        out << table->table_id << " " << table->name << "\n";
        
        // Save Schema
        const Schema& schema = table->schema;
        out << schema.GetColumnCount() << "\n";
        for (const auto& col : schema.GetColumns()) {
            out << col.name << " " 
                << static_cast<int>(col.type) << " "
                << col.length << " "
                << (col.nullable ? 1 : 0) << " "
                << (col.primary_key ? 1 : 0) << "\n";
        }
    }
    
    // Save Indexes
    out << indexes_.size() << "\n";
    for (const auto& pair : indexes_) {
        const auto& index = pair.second;
        out << index->index_id << " " << index->name << " " << index->table_name << "\n";
        
        // Save Key Attrs
        out << index->key_attrs.size() << "\n";
        for (const auto& col_id : index->key_attrs) {
            out << col_id << " ";
        }
        out << "\n";
    }
}

void Catalog::Load(const std::string& catalog_path) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ifstream in(catalog_path);
    if (!in.is_open()) {
        return; // File might not exist on first run
    }
    
    in >> next_table_id_ >> next_index_id_;
    
    size_t table_count;
    in >> table_count;
    
    for (size_t i = 0; i < table_count; ++i) {
        TableID table_id;
        std::string table_name;
        in >> table_id >> table_name;
        
        size_t col_count;
        in >> col_count;
        std::vector<Column> columns;
        for (size_t j = 0; j < col_count; ++j) {
            std::string name;
            int type_int;
            uint32_t length;
            int nullable_int, pk_int;
            
            in >> name >> type_int >> length >> nullable_int >> pk_int;
            
            Column col(name, static_cast<DataType>(type_int), length);
            if (!nullable_int) col.nullable = false;
            if (pk_int) col.primary_key = true;
            
            columns.push_back(col);
        }
        
        Schema schema(columns);
        auto heap_file = std::make_unique<HeapFile>(bpm_, table_name + ".db", table_id, schema);
        auto metadata = std::make_unique<TableMetadata>(schema, table_name, table_id, std::move(heap_file));
        
        tables_[table_id] = std::move(metadata);
        table_names_[table_name] = table_id;
    }
    
    size_t index_count;
    in >> index_count;
    
    for (size_t i = 0; i < index_count; ++i) {
        IndexID index_id;
        std::string index_name, table_name;
        in >> index_id >> index_name >> table_name;
        
        size_t key_count;
        in >> key_count;
        std::vector<ColumnID> key_attrs;
        for (size_t j = 0; j < key_count; ++j) {
            ColumnID col_id;
            in >> col_id;
            key_attrs.push_back(col_id);
        }
        
        if (table_names_.find(table_name) != table_names_.end()) {
            TableID tid = table_names_[table_name];
            TableMetadata* table = tables_[tid].get();
            
            // Reconstruct key schema
            std::vector<Column> key_cols;
            for (auto cid : key_attrs) {
                // Find column with matching ID in table schema
                // Schema stores columns in a vector but doesn't map ID to index directly 
                // unless we assume ColumnID is index.
                // In minidb, ColumnID is likely the index in the schema vector.
                if (cid < table->schema.GetColumnCount()) {
                    key_cols.push_back(table->schema.GetColumn(cid));
                }
            }
            
            auto key_schema = std::make_unique<Schema>(key_cols);
            
            // Determine key type for B+ Tree
            DataType key_type = DataType::INTEGER;
            if (key_schema->GetColumnCount() > 0) {
                key_type = key_schema->GetColumn(0).type;
            }
            
            auto index = std::make_unique<BPlusTree>(bpm_, index_name + ".idx", key_type);
            
            // Use the constructor that takes ownership of key_schema
            auto metadata = std::make_unique<IndexMetadata>(
                index_name, table_name, std::move(key_schema),
                key_attrs, std::move(index), index_id
            );
            
            IndexMetadata* result = metadata.get();
            indexes_[index_id] = std::move(metadata);
            index_names_[table_name][index_name] = index_id;
        }
    }
}

}  // namespace minidb
