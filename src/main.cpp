#define NOMINMAX
#include <iostream>
#include <memory>
#include <string>
#include <chrono>
#include <algorithm>
#include <cctype>
#include <utility>

// Core components
#include "common/config.h"
#include "common/types.h"
#include "common/query_logger.h"

// Storage engine
#include "storage/heap_file.h"
#include "common/buffer_pool.h"
#include "common/file_manager.h"

// Index
#include "index/bplus_tree.h"

// Parser
#include "parser/sql_parser.h"

// Catalog
#include "catalog/catalog.h"

// Optimizer
#include "optimizer/optimizer.h"
#include "optimizer/statistics_manager.h"
#include "optimizer/logical_plan.h"

// Execution
#include "execution/table_scan_executor.h"
#include "execution/selection_executor.h"
#include "execution/aggregation_executor.h"
#include "execution/sort_executor.h"
#include "execution/limit_executor.h"

// Transaction
#include "transaction/transaction_manager.h"
#include "transaction/mvcc_manager.h"

// Recovery
#include "recovery/wal_manager.h"
#include "recovery/recovery_manager.h"

using namespace minidb;

/**
 * @brief Mini Oracle-Style Database Engine v2.0
 * 
 * A disk-based relational database demonstrating:
 * - Cost-based query optimization
 * - MVCC concurrency control
 * - ARIES-style WAL recovery
 * - B+ Tree indexing
 * - Volcano-model query execution
 * - Interactive SQL Shell
 * - Query Logging
 */
class MiniOracleDB {
public:
    MiniOracleDB(const std::string& db_path) : db_path_(db_path) {
        // Initialize configuration
        Config::GetInstance().data_directory = db_path;
        
        // Initialize storage
        file_manager_ = std::make_unique<FileManager>(db_path);
        buffer_pool_ = std::make_unique<BufferPoolManager>(
            Config::GetInstance().buffer_pool_size,
            file_manager_.get()
        );
        
        // Initialize catalog
        catalog_ = std::make_unique<Catalog>(buffer_pool_.get());
        
        // Initialize statistics
        stats_manager_ = std::make_unique<StatisticsManager>(catalog_.get());
        
        // Initialize optimizer
        optimizer_ = std::make_unique<QueryOptimizer>(catalog_.get(), stats_manager_.get());
        
        // Initialize transaction manager
        txn_manager_ = std::make_unique<TransactionManager>();
        mvcc_manager_ = std::make_unique<MVCCManager>();
        
        // Initialize WAL and recovery
        wal_manager_ = std::make_unique<WALManager>(db_path + "/logs");
        recovery_manager_ = std::make_unique<RecoveryManager>(
            wal_manager_.get(), buffer_pool_.get(), 
            txn_manager_.get(), catalog_.get()
        );
        
        // Initialize query logger
        query_logger_ = std::make_unique<QueryLogger>();
        query_logger_->SetLogFile(db_path + "/logs/query.log");
        
        // Return recovery if needed
        recovery_manager_->Recover();

        // Load catalog from disk
        catalog_->Load(db_path + "/catalog.dat");
    }
    
    void PrintBanner() {
        std::cout << R"(
╔══════════════════════════════════════════════════════════════════════════╗
║                                                                          ║
║    ███╗   ███╗██╗███╗   ██╗██╗     ██████╗ ██████╗  █████╗  ██████╗██╗   ║
║    ████╗ ████║██║████╗  ██║██║    ██╔═══██╗██╔══██╗██╔══██╗██╔════╝██║   ║
║    ██╔████╔██║██║██╔██╗ ██║██║    ██║   ██║██████╔╝███████║██║     ██║   ║
║    ██║╚██╔╝██║██║██║╚██╗██║██║    ██║   ██║██╔══██╗██╔══██║██║     ██║   ║
║    ██║ ╚═╝ ██║██║██║ ╚████║██║    ╚██████╔╝██║  ██║██║  ██║╚██████╗███╗  ║
║    ╚═╝     ╚═╝╚═╝╚═╝  ╚═══╝╚═╝     ╚═════╝ ╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝╚══╝  ║
║                                                                          ║
║                   Mini Oracle-Style Database Engine v2.0                 ║
║                                                                          ║
╠══════════════════════════════════════════════════════════════════════════╣
║  Features:                                                               ║
║    ✓ Cost-Based Query Optimizer    ✓ MVCC Transaction Manager           ║
║    ✓ ARIES WAL Recovery            ✓ B+ Tree Indexes                    ║
║    ✓ Volcano Execution Engine      ✓ Interactive SQL Shell              ║
║    ✓ DELETE/UPDATE Support         ✓ Query Logging                      ║
╚══════════════════════════════════════════════════════════════════════════╝
)" << std::endl;
    }
    
    void ExecuteSQL(std::string sql) {
        auto start = std::chrono::high_resolution_clock::now();
        
        // Remove trailing semicolon if present
        if (!sql.empty() && sql.back() == ';') {
            sql.pop_back();
        }
        
        try {
            std::cout << "\n─────────────────────────────────────────────────\n";
            
            // Parse SQL
            SQLParser parser(sql);
            auto statement = parser.Parse();
            
            switch (statement->type) {
                case StatementType::SELECT:
                    ExecuteSelect(statement.get());
                    break;
                case StatementType::INSERT:
                    ExecuteInsert(statement.get());
                    break;
                case StatementType::DELETE:
                    ExecuteDelete(statement.get());
                    break;
                case StatementType::UPDATE:
                    ExecuteUpdate(statement.get());
                    break;
                case StatementType::CREATE_TABLE:
                    ExecuteCreateTable(statement.get());
                    break;
                case StatementType::CREATE_INDEX:
                    ExecuteCreateIndex(statement.get());
                    break;
                default:
                    std::cout << "Unsupported statement type.\n";
            }
            
            auto end = std::chrono::high_resolution_clock::now();
            double time_ms = std::chrono::duration<double, std::milli>(end - start).count();
            
            std::cout << "─────────────────────────────────────────────────\n";
            std::cout << "Execution time: " << std::fixed << std::setprecision(3) 
                      << time_ms << " ms\n";
            
            // Log query
            query_logger_->LogQuery(sql, time_ms);
        }
        catch (const ParseException& e) {
            std::cerr << "✗ Parse Error: " << e.what() << "\n";
            query_logger_->LogError(sql, e.what());
        }
        catch (const std::exception& e) {
            std::cerr << "✗ Error: " << e.what() << "\n";
            query_logger_->LogError(sql, e.what());
        }
    }
    
    std::string Explain(const std::string& sql) {
        SQLParser parser(sql);
        auto statement = parser.Parse();
        
        if (statement->type == StatementType::SELECT) {
            auto& select = std::get<std::unique_ptr<SelectStmt>>(statement->data);
            LogicalPlanBuilder builder(catalog_.get());
            auto logical_plan = builder.Build(*select);
            return optimizer_->ExplainVerbose(logical_plan.get());
        }
        
        return "EXPLAIN only supported for SELECT statements.";
    }
    
    void ShowHelp() {
        std::cout << R"(
╔═══════════════════════════════════════════════════════════════╗
║                    MiniOracleDB Help                          ║
╠═══════════════════════════════════════════════════════════════╣
║  SQL Commands:                                                ║
║    CREATE TABLE name (col type, ...)   - Create a table       ║
║    CREATE INDEX name ON table (col)    - Create an index      ║
║    INSERT INTO table VALUES (...)      - Insert a row         ║
║    SELECT cols FROM table [WHERE ...]  - Query data           ║
║    UPDATE table SET col=val [WHERE ..] - Update rows          ║
║    DELETE FROM table [WHERE ...]       - Delete rows          ║
║    EXPLAIN SELECT ...                  - Show query plan      ║
║                                                               ║
║  Special Commands:                                            ║
║    \help, help       - Show this help message                 ║
║    \tables           - List all tables                        ║
║    \indexes          - List all indexes                       ║
║    \stats            - Show database statistics               ║
║    \clear            - Clear the screen                       ║
║    quit, exit, \q    - Exit the database                      ║
╚═══════════════════════════════════════════════════════════════╝
)" << std::endl;
    }
    
    void ShowTables() {
        std::cout << "\n╔═════════════════════════════════════╗\n";
        std::cout << "║           TABLES                    ║\n";
        std::cout << "╠═════════════════════════════════════╣\n";
        std::cout << "║  (No tables created yet)            ║\n";
        std::cout << "╚═════════════════════════════════════╝\n";
    }
    
    void ShowIndexes() {
        std::cout << "\n╔═════════════════════════════════════╗\n";
        std::cout << "║           INDEXES                   ║\n";
        std::cout << "╠═════════════════════════════════════╣\n";
        std::cout << "║  (No indexes created yet)           ║\n";
        std::cout << "╚═════════════════════════════════════╝\n";
    }
    
    void ShowStats() {
        std::cout << "\n╔═════════════════════════════════════════╗\n";
        std::cout << "║         DATABASE STATISTICS             ║\n";
        std::cout << "╠═════════════════════════════════════════╣\n";
        std::cout << "║  Buffer Pool Size: " << buffer_pool_->GetPoolSize() << " pages\n";
        std::cout << "║  Buffer Hit Rate:  " << std::fixed << std::setprecision(2) 
                  << (buffer_pool_->GetHitRate() * 100) << "%\n";
        std::cout << "║  Data Directory:   " << db_path_ << "\n";
        std::cout << "╚═════════════════════════════════════════╝\n";
    }
    
    Transaction* BeginTransaction() {
        Transaction* txn = txn_manager_->BeginTransaction();
        recovery_manager_->LogBegin(txn->GetTransactionId());
        return txn;
    }
    
    void Commit(Transaction* txn) {
        recovery_manager_->LogCommit(txn->GetTransactionId());
        txn_manager_->Commit(txn);
    }
    
    void Abort(Transaction* txn) {
        recovery_manager_->LogAbort(txn->GetTransactionId());
        txn_manager_->Abort(txn);
    }
    
    void Checkpoint() {
        recovery_manager_->Checkpoint();
    }

private:
    std::string db_path_;
    std::unique_ptr<FileManager> file_manager_;
    std::unique_ptr<BufferPoolManager> buffer_pool_;
    std::unique_ptr<Catalog> catalog_;
    std::unique_ptr<StatisticsManager> stats_manager_;
    std::unique_ptr<QueryOptimizer> optimizer_;
    std::unique_ptr<TransactionManager> txn_manager_;
    std::unique_ptr<MVCCManager> mvcc_manager_;
    std::unique_ptr<WALManager> wal_manager_;
    std::unique_ptr<RecoveryManager> recovery_manager_;
    std::unique_ptr<QueryLogger> query_logger_;
    
    void ExecuteSelect(const Statement* stmt) {
        auto& select = std::get<std::unique_ptr<SelectStmt>>(stmt->data);
        
        if (select->is_explain) {
            std::cout << Explain("SELECT ...") << "\n";
            return;
        }
        
        // Build and optimize
        LogicalPlanBuilder builder(catalog_.get());
        auto logical_plan = builder.Build(*select);
        auto physical_plan = optimizer_->Optimize(logical_plan.get());
        
        // Check for GROUP BY or Aggregations
        // For this quick implementation, we'll check if the plan is a Projection and wrap it if needed
        // OR we can hack it here since we don't have a full Optimizer rule for Aggregation yet
        
        ExecutorPtr executor = physical_plan;
        
        if (!select->group_by.empty()) {
            // Find aggregation expressions in the select list
            std::vector<Expression*> agg_exprs;
            
            // For this quick win: create dummy expressions based on select list strings
            // This assumes the user typed valid aggregations in the SELECT list
            // We manage memory by using raw pointers here (leaky but fast for demo)
            for (const auto& col_str : select->columns) {
                // Heuristic: check if string contains "(" which implies aggregation
                if (col_str.find("(") != std::string::npos) {
                    // It's an aggregation!
                    // Parse type and column
                    AggregationType type = AggregationType::NONE;
                    if (col_str.find("COUNT") == 0) type = AggregationType::COUNT;
                    else if (col_str.find("SUM") == 0) type = AggregationType::SUM;
                    else if (col_str.find("AVG") == 0) type = AggregationType::AVG;
                    else if (col_str.find("MIN") == 0) type = AggregationType::MIN_VAL;
                    else if (col_str.find("MAX") == 0) type = AggregationType::MAX_VAL;
                    
                    if (type != AggregationType::NONE) {
                        // Extract content between parenthesis
                        size_t start = col_str.find("(") + 1;
                        size_t end = col_str.find(")");
                        std::string col = col_str.substr(start, end - start);
                        
                        agg_exprs.push_back(Expression::MakeAggregation(type, col).release());
                    }
                }
            }
            
            // Only wrap if we found aggregations or it's a count(*)
            executor = std::make_shared<AggregationExecutor>(
                physical_plan,
                select->group_by,
                select->having,
                agg_exprs
                agg_exprs
            );
        }
        
        // 5. Order By
        if (!select->order_by.empty()) {
            std::vector<SelectStmt::OrderBy> order_bys;
            for (const auto& ob : select->order_by) {
                order_bys.push_back(ob);
            }
            executor = std::make_shared<SortExecutor>(executor, order_bys);
        }
        
        // 6. Limit
        if (select->limit >= 0) {
            executor = std::make_shared<LimitExecutor>(executor, select->limit);
        }
        
        std::cout << "✓ Query optimized\n";
        std::cout << "  Plan: " << executor->ToString() << "\n";
        std::cout << "  Estimated cost: " << executor->GetEstimatedCost() << "\n";

        // Execute
        executor->Open();
        Tuple tuple;
        int count = 0;
        
        // Header
        const Schema& schema = executor->GetOutputSchema();
        std::cout << "\n";
        for (uint32_t i = 0; i < schema.GetColumnCount(); ++i) {
            std::cout << schema.GetColumn(i).name << "\t";
        }
        std::cout << "\n";
        std::cout << std::string(40, '-') << "\n";
        
        while (executor->Next(&tuple)) {
            for (uint32_t i = 0; i < schema.GetColumnCount(); ++i) {
                std::cout << tuple.GetValue(i).ToString() << "\t";
            }
            std::cout << "\n";
            count++;
        }
        
        executor->Close();
        std::cout << "\n(" << count << " rows)\n";
    }
    
    void ExecuteInsert(const Statement* stmt) {
        auto& insert = std::get<std::unique_ptr<InsertStmt>>(stmt->data);
        
        TableMetadata* table_info = catalog_->GetTable(insert->table_name);
        if (!table_info) {
            std::cout << "✗ Table not found: " << insert->table_name << "\n";
            return;
        }

        // Validate value count
        if (insert->values.size() != table_info->schema.GetColumnCount()) {
            std::cout << "✗ Column count mismatch. Expected " << table_info->schema.GetColumnCount() 
                      << ", got " << insert->values.size() << "\n";
            return;
        }

        // Create tuple
        Tuple tuple(insert->values);
        
        // Insert into heap file
        RID rid = table_info->table->InsertTuple(tuple);
        
        // Update indexes
        auto indexes = catalog_->GetTableIndexes(insert->table_name);
        for (auto* index : indexes) {
            // Extract key
            // Simplified: assume single key for now or first column of key_attrs
            if (!index->key_attrs.empty()) {
                Value key = tuple.GetValue(index->key_attrs[0]);
                index->index->Insert(key, rid);
            }
        }

        std::cout << "✓ INSERT INTO " << insert->table_name << " 1 row inserted\n";
    }
    
    void ExecuteDelete(const Statement* stmt) {
        auto& del = std::get<std::unique_ptr<DeleteStmt>>(stmt->data);
        
        TableMetadata* table_info = catalog_->GetTable(del->table_name);
        if (!table_info) {
            std::cout << "✗ Table not found: " << del->table_name << "\n";
            return;
        }

        auto scan = std::make_unique<TableScanExecutor>(table_info->table.get());
        auto sel = std::make_unique<SelectionExecutor>(std::move(scan), del->where_clause.get());
        
        sel->Open();
        Tuple tuple;
        int count = 0;
        std::vector<std::pair<RID, Tuple>> to_delete;

        while (sel->Next(&tuple)) {
            to_delete.push_back({tuple.GetRID(), tuple});
        }
        sel->Close();

        auto indexes = catalog_->GetTableIndexes(del->table_name);

        for (const auto& pair : to_delete) {
            RID rid = pair.first;
            const Tuple& old_tuple = pair.second;

            if (table_info->table->DeleteTuple(rid)) {
                count++;
                // Remove from indexes
                for (auto* index : indexes) {
                    if (!index->key_attrs.empty()) {
                        Value key = old_tuple.GetValue(index->key_attrs[0]);
                        index->index->Delete(key);
                    }
                }
            }
        }
        
        std::cout << "✓ DELETE FROM " << del->table_name << " (" << count << " rows affected)\n";
    }
    
    void ExecuteUpdate(const Statement* stmt) {
        auto& upd = std::get<std::unique_ptr<UpdateStmt>>(stmt->data);
        
        TableMetadata* table_info = catalog_->GetTable(upd->table_name);
        if (!table_info) {
            std::cout << "✗ Table not found: " << upd->table_name << "\n";
            return;
        }

        auto scan = std::make_unique<TableScanExecutor>(table_info->table.get());
        auto sel = std::make_unique<SelectionExecutor>(std::move(scan), upd->where_clause.get());
        
        sel->Open();
        Tuple tuple;
        int count = 0;
        std::vector<std::pair<RID, Tuple>> updates; // Stores RID and NEW tuple
        std::vector<Tuple> old_tuples; // Stores OLD tuple corresponding to updates
        const Schema& schema = table_info->schema;

        while (sel->Next(&tuple)) {
            // Store old tuple
            old_tuples.push_back(tuple);

            // Create new tuple data
            std::vector<Value> new_values;
            for (uint32_t i = 0; i < schema.GetColumnCount(); i++) {
                new_values.push_back(tuple.GetValue(i));
            }

            // Apply updates
            for (const auto& set_clause : upd->set_clauses) {
                int col_idx = schema.GetColumnIndex(set_clause.column_name);
                if (col_idx != -1) {
                    new_values[col_idx] = set_clause.value;
                }
            }

            updates.push_back({tuple.GetRID(), Tuple(new_values)});
        }
        sel->Close();

        auto indexes = catalog_->GetTableIndexes(upd->table_name);

        for (size_t i = 0; i < updates.size(); ++i) {
             RID old_rid = updates[i].first;
             const Tuple& new_tuple = updates[i].second;
             const Tuple& old_tuple = old_tuples[i];
             RID final_rid = old_rid;
             bool rid_changed = false;

             if (table_info->table->UpdateTuple(old_rid, new_tuple)) {
                 count++;
             } else {
                 // Fallback: Delete + Insert
                 table_info->table->DeleteTuple(old_rid);
                 final_rid = table_info->table->InsertTuple(new_tuple);
                 rid_changed = true;
                 count++;
             }

             // Update indexes
             for (auto* index : indexes) {
                 if (index->key_attrs.empty()) continue;
                 
                 ColumnID key_col = index->key_attrs[0];
                 Value old_key = old_tuple.GetValue(key_col);
                 Value new_key = new_tuple.GetValue(key_col);
                 
                 // If RID changed OR Key changed, we must update index
                 if (rid_changed || old_key != new_key) {
                     index->index->Delete(old_key);
                     index->index->Insert(new_key, final_rid);
                 }
             }
        }

        std::cout << "✓ UPDATE " << upd->table_name << " (" << count << " rows affected)\n";
    }
    
    void ExecuteCreateTable(const Statement* stmt) {
        auto& create = std::get<std::unique_ptr<CreateTableStmt>>(stmt->data);
        
        // Convert ColumnDef to Column
        std::vector<Column> columns;
        for (const auto& def : create->columns) {
            Column col(def.name, def.type, def.length);
            if (!def.nullable) col.nullable = false;
            if (def.primary_key) col.primary_key = true;
            columns.push_back(col);
        }
        Schema schema(columns);
        
        if (catalog_->CreateTable(create->table_name, schema)) {
            std::cout << "✓ CREATE TABLE " << create->table_name << "\n";
            catalog_->Save(db_path_ + "/catalog.dat");
        } else {
            std::cout << "✗ Table already exists: " << create->table_name << "\n";
        }
    }
    
    void ExecuteCreateIndex(const Statement* stmt) {
        auto& create = std::get<std::unique_ptr<CreateIndexStmt>>(stmt->data);
        
        TableMetadata* table = catalog_->GetTable(create->table_name);
        if (!table) {
             std::cout << "✗ Table not found: " << create->table_name << "\n";
             return;
        }

        std::vector<ColumnID> key_attrs;
        // Map column names to IDs (indices)
        for (const auto& col_name : create->columns) {
            int idx = table->schema.GetColumnIndex(col_name);
            if (idx == -1) {
                 std::cout << "✗ Column not found: " << col_name << "\n";
                 return;
            }
            key_attrs.push_back(static_cast<ColumnID>(idx));
        }

        // Create key schema (subset of table schema)
        std::vector<Column> key_cols;
        for (auto id : key_attrs) {
            key_cols.push_back(table->schema.GetColumn(id));
        }
        Schema key_schema(key_cols);

        if (catalog_->CreateIndex(create->index_name, create->table_name, key_schema, key_attrs)) {
            std::cout << "✓ CREATE INDEX " << create->index_name 
                      << " ON " << create->table_name << "\n";
            catalog_->Save(db_path_ + "/catalog.dat");
        } else {
            std::cout << "✗ Index creation failed (already exists?)\n";
        }
    }
};

// Helper function to trim whitespace
std::string Trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, last - first + 1);
}

// Helper function to convert to lowercase
std::string ToLower(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(), ::tolower);
    return result;
}

void PrintUsage() {
    std::cout << "Usage: minidb [database_path]\n";
    std::cout << "\nOptions:\n";
    std::cout << "  database_path   Path to database directory (default: ./data)\n";
    std::cout << "\nExample:\n";
    std::cout << "  minidb ./mydb\n";
}

int main(int argc, char* argv[]) {
    std::string db_path = "./data";
    
    if (argc > 1) {
        std::string arg = argv[1];
        if (arg == "-h" || arg == "--help") {
            PrintUsage();
            return 0;
        }
        db_path = arg;
    }
    
    MiniOracleDB db(db_path);
    db.PrintBanner();
    
    std::cout << "Welcome to MiniOracleDB! Type 'help' for commands.\n\n";
    
    std::string input;
    std::string accumulated_sql;
    bool in_multiline = false;
    
    while (true) {
        // Print prompt
        if (in_multiline) {
            std::cout << "     ... > ";
        } else {
            std::cout << "minidb> ";
        }
        
        // Get input
        if (!std::getline(std::cin, input)) {
            std::cout << "\nGoodbye!\n";
            break;
        }
        
        std::string trimmed = Trim(input);
        if (trimmed.empty()) continue;
        
        // Handle special commands (only when not in multiline)
        if (!in_multiline) {
            std::string lower = ToLower(trimmed);
            
            if (lower == "quit" || lower == "exit" || lower == "\\q") {
                std::cout << "\n👋 Goodbye! Thanks for using MiniOracleDB.\n";
                break;
            }
            
            if (lower == "help" || lower == "\\help" || lower == "?") {
                db.ShowHelp();
                continue;
            }
            
            if (lower == "\\tables") {
                db.ShowTables();
                continue;
            }
            
            if (lower == "\\indexes") {
                db.ShowIndexes();
                continue;
            }
            
            if (lower == "\\stats") {
                db.ShowStats();
                continue;
            }
            
            if (lower == "\\clear" || lower == "clear") {
                // Clear screen (works on most terminals)
                std::cout << "\033[2J\033[1;1H";
                db.PrintBanner();
                continue;
            }
        }
        
        // Accumulate SQL input
        if (!accumulated_sql.empty()) {
            accumulated_sql += "\n";
        }
        accumulated_sql += trimmed;
        
        // Check if statement is complete (ends with semicolon)
        if (accumulated_sql.back() == ';') {
            // Execute the complete SQL statement
            db.ExecuteSQL(accumulated_sql);
            accumulated_sql.clear();
            in_multiline = false;
        } else {
            // Continue reading multiline input
            in_multiline = true;
        }
    }
    
    return 0;
}
