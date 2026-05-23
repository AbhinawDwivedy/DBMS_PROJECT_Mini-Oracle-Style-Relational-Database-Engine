# Oracle Feature Comparison

This document maps MiniOracleDB features to their Oracle Database equivalents.

## Architecture Comparison

| Component | Oracle | MiniOracleDB |
|-----------|--------|--------------|
| **Parser** | SQL Parser Engine | `SQLParser`, `Tokenizer` |
| **Optimizer** | CBO (Cost-Based Optimizer) | `QueryOptimizer`, `CostModel` |
| **Execution** | Row Sources | Volcano Iterators |
| **Buffer Cache** | SGA Buffer Cache | `BufferPoolManager` |
| **Disk I/O** | Database Writer (DBWR) | `FileManager` |
| **Recovery** | LGWR + REDO Logs | `WALManager` |
| **MVCC** | UNDO Tablespace | `MVCCManager` |
| **Statistics** | DBMS_STATS | `StatisticsManager` |

## Storage Comparison

| Feature | Oracle | MiniOracleDB |
|---------|--------|--------------|
| **Page Size** | 8KB default | 4KB |
| **Tablespaces** | Multiple tablespaces | Single data directory |
| **Extent Mgmt** | Local/Dictionary | Simple file allocation |
| **Block Format** | Complex header + data | Slotted page |
| **Free Space** | Free lists + bitmap | Free slot tracking |

## Query Processing

### Plan Types
| Oracle | MiniOracleDB |
|--------|--------------|
| TABLE ACCESS FULL | TableScan |
| INDEX RANGE SCAN | IndexScan (RANGE) |
| INDEX UNIQUE SCAN | IndexScan (POINT) |
| NESTED LOOPS | NestedLoopJoin |
| HASH JOIN | Not implemented |
| SORT MERGE JOIN | Not implemented |

### Cost Model
| Oracle Factor | MiniOracleDB |
|---------------|--------------|
| Single block I/O cost | `random_io_cost = 4.0` |
| Multiblock I/O cost | `seq_io_cost = 1.0` |
| CPU cost per row | `cpu_cost_per_tuple = 0.01` |
| Optimizer mode | ALL_ROWS equivalent |

## Transaction Management

| Feature | Oracle | MiniOracleDB |
|---------|--------|--------------|
| **Isolation** | Read Committed (default) | Snapshot Isolation |
| **MVCC** | UNDO segments | Version chains |
| **SCN** | System Change Number | Transaction ID |
| **Read Consistency** | Statement-level | Transaction-level |
| **Rollback** | UNDO tablespace | Version chain |

## Recovery

| Feature | Oracle | MiniOracleDB |
|---------|--------|--------------|
| **Log Type** | REDO logs (circular) | Single WAL file |
| **Algorithm** | ARIES-based | ARIES |
| **Checkpoint** | Incremental | Full |
| **Archiving** | Optional | Not implemented |

## Index Types

| Oracle | MiniOracleDB |
|--------|--------------|
| B-Tree | B+ Tree |
| Bitmap | Not implemented |
| IOT | Not implemented |
| Reverse Key | Not implemented |
| Partitioned | Not implemented |

## SQL Support

| Feature | Oracle | MiniOracleDB |
|---------|--------|--------------|
| DDL | Full | CREATE TABLE, INDEX |
| DML | Full | SELECT, INSERT |
| Subqueries | Yes | No |
| Joins | All types | Single-table, INNER |
| Aggregates | Yes | No |
| Window Functions | Yes | No |

## What's NOT Implemented

Features intentionally omitted for simplicity:

1. **Distributed Transactions** - Single node only
2. **Partitioning** - No horizontal partitioning
3. **Parallelism** - Single-threaded execution
4. **Materialized Views** - No query result caching
5. **PL/SQL** - No stored procedures
6. **Triggers** - No event-driven logic
7. **Sequences** - No auto-increment
8. **Constraints** - No FK/CHECK enforcement

## Key Insights

### Why This Architecture Matters

1. **Cost-Based Optimization**: The optimizer demonstrates the fundamental trade-off between index scan (random I/O) and table scan (sequential I/O).

2. **MVCC**: Shows how modern databases achieve high concurrency without reader/writer locks.

3. **WAL**: Demonstrates the steal/no-force strategy that enables high performance with crash safety.

4. **Separation of Concerns**: Clean layering (parser → optimizer → executor → storage) mirrors production databases.

### Interview Talking Points

- Explain why table scan can outperform index scan
- Describe ARIES recovery phases
- Compare snapshot isolation to 2PL
- Discuss buffer pool eviction strategies
