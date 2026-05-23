# Architecture Overview

## System Design

The Mini Oracle-Style Database Engine follows a layered architecture similar to production databases:

```
┌─────────────────────────────────────────────────────────────┐
│                     Client Interface                        │
│                   (SQL Parser Layer)                        │
└─────────────────────────────────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────┐
│                   Query Processing                          │
│  ┌─────────────────┐  ┌─────────────────────────────────┐   │
│  │  SQL Parser     │  │   Cost-Based Optimizer ⭐        │   │
│  │  - Tokenizer    │  │   - Plan Enumeration            │   │
│  │  - AST Builder  │  │   - Cost Estimation             │   │
│  │  - Validator    │  │   - Plan Selection              │   │
│  └─────────────────┘  └─────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────┐
│                   Execution Engine                          │
│    (Volcano Iterator Model: open() → next() → close())     │
│  ┌──────────┐ ┌────────────┐ ┌────────┐ ┌───────────────┐  │
│  │TableScan │ │ IndexScan  │ │ Filter │ │NestedLoopJoin │  │
│  └──────────┘ └────────────┘ └────────┘ └───────────────┘  │
└─────────────────────────────────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────┐
│              Access Methods & Concurrency                   │
│  ┌───────────────┐  ┌─────────────┐  ┌─────────────────┐   │
│  │   B+ Tree     │  │   MVCC      │  │   Lock Table    │   │
│  │   Index       │  │   Manager   │  │   (2PL)         │   │
│  └───────────────┘  └─────────────┘  └─────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────┐
│                   Storage Engine                            │
│  ┌───────────────┐  ┌─────────────┐  ┌─────────────────┐   │
│  │  Heap File    │  │ Buffer Pool │  │  File Manager   │   │
│  │(Slotted Pages)│  │   (LRU)     │  │    (Disk I/O)   │   │
│  └───────────────┘  └─────────────┘  └─────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────┐
│                   Recovery Subsystem                        │
│  ┌───────────────┐  ┌─────────────────┐  ┌──────────────┐  │
│  │  WAL Manager  │  │ Checkpoint Mgr  │  │Recovery Mgr  │  │
│  │  (Log Buffer) │  │  (Fuzzy Ckpt)   │  │(ARIES Algo)  │  │
│  └───────────────┘  └─────────────────┘  └──────────────┘  │
└─────────────────────────────────────────────────────────────┘
```

## Component Responsibilities

### Storage Engine
- **Page Management**: 4KB fixed-size pages for all disk I/O
- **Slotted Pages**: Variable-length records with slot directory
- **Buffer Pool**: In-memory page cache with LRU eviction
- **Heap Files**: Unsorted collection of records

### Index Layer
- **B+ Tree**: Ordered index for efficient lookups and range scans
- **Internal Nodes**: Keys + child pointers (no data)
- **Leaf Nodes**: Keys + RIDs, linked for range scans

### Query Processing
- **Parser**: SQL text → AST → Logical Plan
- **Optimizer**: Logical Plan → Physical Plan (cost-based selection)
- **Executor**: Physical Plan → Tuple iterator

### Transaction Management
- **MVCC**: Multi-version concurrency for snapshot isolation
- **Version Chains**: Each tuple can have multiple versions
- **Garbage Collection**: Reclaim old versions

### Recovery
- **WAL**: Log all changes before modifying data pages
- **ARIES**: Analysis → Redo → Undo recovery procedure
- **Checkpoints**: Reduce recovery time
