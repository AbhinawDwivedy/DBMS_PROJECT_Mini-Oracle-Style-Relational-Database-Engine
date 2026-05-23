# Mini Oracle-Style Relational Database Engine

A disk-based relational database engine inspired by Oracle Database architecture, featuring a cost-based query optimizer, MVCC concurrency control, and crash recovery via Write-Ahead Logging.

```
              ┌─────────────────────────────────────┐
              │           SQL Interface             │
              └─────────────────────────────────────┘
                              │
              ┌───────────────▼───────────────────┐
              │            SQL Parser             │
              │   (Tokenizer → AST → LogicalPlan) │
              └───────────────────────────────────┘
                              │
              ┌───────────────▼───────────────────┐
              │    Cost-Based Query Optimizer ⭐   │
              │   (Plan Enumeration + Cost Model) │
              └───────────────────────────────────┘
                              │
              ┌───────────────▼───────────────────┐
              │       Execution Engine            │
              │    (Volcano Iterator Model)       │
              └───────────────────────────────────┘
                              │
              ┌───────────────▼───────────────────┐
              │         Storage Engine            │
              │   (Buffer Pool + Heap Files)      │
              └────────────────┬──────────────────┘
                               │
    ┌──────────────────────────┼──────────────────────────┐
    │                          │                          │
┌───▼────┐              ┌──────▼──────┐            ┌──────▼──────┐
│B+ Tree │              │   MVCC      │            │    WAL      │
│ Index  │              │Transaction  │            │  Recovery   │
└────────┘              └─────────────┘            └─────────────┘
```

## 🏗️ Project Structure

```
mini-oracle-db/
├── CMakeLists.txt          # Build configuration
├── README.md               # This file
├── docs/                   # Design documentation
├── include/                # Header files
│   ├── common/             # Core utilities (types, config, RID, page)
│   ├── parser/             # SQL parser & AST
│   ├── optimizer/          # Cost-based optimizer ⭐
│   ├── execution/          # Volcano executors
│   ├── storage/            # Heap files, slotted pages
│   ├── index/              # B+ Tree index
│   ├── transaction/        # MVCC manager
│   ├── recovery/           # WAL & crash recovery
│   └── catalog/            # Schema & metadata
├── src/                    # Implementation files
├── tests/                  # Unit tests
└── data/                   # Database files
```

## 🔧 Building

### Prerequisites
- C++17 compiler (MSVC, GCC, Clang)
- CMake 3.16+

### Build Steps
```powershell
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

## 🚀 Key Features

### 1. Cost-Based Query Optimizer ⭐

The optimizer selects the best execution plan based on cost estimation:

```
Total_Cost = IO_Cost + CPU_Cost

IO_Cost = Sequential_Pages × 1.0 + Random_Pages × 4.0
CPU_Cost = Rows_Processed × 0.01
```

**Plan Selection Logic:**
- **Table Scan** preferred when selectivity > 30% (sequential I/O wins)
- **Index Scan** preferred when selectivity < 10% (avoids reading most pages)

Example EXPLAIN output:
```
╔══════════════════════════════════════════════════════════════════╗
║                      QUERY EXECUTION PLAN                        ║
╚══════════════════════════════════════════════════════════════════╝

CHOSEN PLAN:
  IndexScan(table=employees, index=idx_dept, type=RANGE, cost=12.5)

ESTIMATED COST: 12.5
ESTIMATED ROWS: 100

OPTIMIZER NOTES:
  • Using index scan for efficient lookup
  • Low selectivity (1%) makes index beneficial
  • Table scan would cost 1000.0 (80x more expensive)
```

### 2. Storage Engine

- **Slotted Pages**: Variable-length records with slot directory
- **Buffer Pool**: LRU replacement with pin counting
- **Heap Files**: Unordered record storage with free space tracking

### 3. B+ Tree Index

- Disk-based with internal/leaf node separation
- Linked leaf nodes for efficient range scans
- Point lookup and range query support

### 4. MVCC Transaction Manager

- Snapshot isolation (readers never block writers)
- Version chains for multi-version records
- Garbage collection of old versions

### 5. WAL & Crash Recovery

- Write-Ahead Logging (all changes logged before disk writes)
- ARIES-style recovery: Analysis → Redo → Undo
- Checkpointing for faster recovery

### 6. Volcano Execution Engine

Iterator-based pipelined execution:
```cpp
class Executor {
    void Open();           // Initialize
    bool Next(Tuple*);     // Get next tuple
    void Close();          // Cleanup
};
```

Operators: TableScan, IndexScan, Filter, Projection, NestedLoopJoin

## 📊 Oracle Feature Comparison

| Feature | Oracle | MiniOracleDB |
|---------|--------|--------------|
| Storage | ASM / Tablespaces | Heap Files |
| Index | B+ Tree, Bitmap, etc. | B+ Tree |
| Optimizer | CBO with hints | Cost-based |
| MVCC | UNDO tablespace | Version chains |
| Recovery | REDO logs | WAL (ARIES) |
| Execution | Row source | Volcano iterator |
| Concurrency | Multi-version | Snapshot isolation |

## 🎓 Design Decisions

### Why Table Scan Can Beat Index Scan

When a query matches many rows (high selectivity):
- Index scan: Read index pages + fetch each row (random I/O)
- Table scan: Sequential read of all pages

Random I/O is ~4x slower than sequential, so when selectivity exceeds ~25-30%, table scan wins.

### Why MVCC Over Locking

- **No read locks**: Readers see consistent snapshots
- **High concurrency**: Writers don't block readers
- **Consistent reads**: Each transaction sees point-in-time data

### Why ARIES Recovery

- **Steal/No-Force**: Better performance (dirty pages can be written anytime)
- **Fine-grained redo**: Page-level recovery is efficient
- **Proven correctness**: Well-understood algorithm

## 📝 License

Educational use only.
