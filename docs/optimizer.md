# Cost-Based Query Optimizer

The optimizer is the **most critical subsystem** of the database engine. It transforms logical query plans into efficient physical execution plans.

## Overview

```
SQL Query
    │
    ▼
┌─────────────────┐
│   SQL Parser    │
│    (AST)        │
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Logical Plan    │    σ (Selection)
│ (Relational     │    π (Projection)
│  Algebra)       │    ⋈ (Join)
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Plan Enumerator │ ──► Generate: TableScan, IndexScan, etc.
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│   Cost Model    │ ──► Cost = IO_Cost + CPU_Cost
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│  Plan Selector  │ ──► Choose minimum cost plan
└────────┬────────┘
         │
         ▼
Physical Execution Plan
```

## Cost Model

### Formula

```
Total_Cost = IO_Cost + CPU_Cost

IO_Cost = (Sequential_Pages × SEQ_IO_COST) + (Random_Pages × RANDOM_IO_COST)
CPU_Cost = Rows_Processed × CPU_COST_PER_TUPLE
```

### Default Constants

| Constant | Value | Rationale |
|----------|-------|-----------|
| SEQ_IO_COST | 1.0 | Baseline for sequential disk read |
| RANDOM_IO_COST | 4.0 | Random I/O is ~4x slower |
| CPU_COST_PER_TUPLE | 0.01 | CPU is cheap vs disk |
| PREDICATE_COST | 0.005 | Evaluating a condition |

## Plan Enumeration

For each query, the optimizer generates multiple candidate plans:

### Single Table Query
| Plan | When Preferred |
|------|----------------|
| TableScan | High selectivity (>30%), small tables |
| IndexScan (Point) | Equality predicate, low selectivity |
| IndexScan (Range) | Range predicate, low selectivity |

### Multi-Table Query
- Different join orders (n! permutations)
- Different join algorithms (NestedLoop, HashJoin, SortMerge)

## Index Scan vs Table Scan Decision

### The Critical Threshold

```
When to use Index Scan:
  selectivity < (table_pages × SEQ_IO) / (index_height × RANDOM_IO + table_pages × RANDOM_IO)

Simplified:
  selectivity < ~25-30%
```

### Example Analysis

**Query**: `SELECT * FROM employees WHERE dept_id = 10`

**Statistics**:
- Table: 10,000 rows, 1,000 pages
- Index: height=3, 100 leaf pages
- Selectivity: 1% (100 rows match)

**Table Scan Cost**:
```
IO: 1000 pages × 1.0 = 1000
CPU: 10000 rows × 0.01 = 100
Total: 1100
```

**Index Scan Cost**:
```
IO: 3 (index) + 100 (data pages, random) × 4 = 403
CPU: 100 rows × 0.01 = 1
Total: 404
```

**Result**: Index Scan wins (404 < 1100)

### When Table Scan Wins

If selectivity = 50% (5000 rows match):

**Index Scan Cost**:
```
IO: 3 + 5000 × 4 = 20003  (assuming worst case)
```

**Table Scan Cost**: 1100 (unchanged)

**Result**: Table Scan wins (sequential I/O advantage)

## Statistics Manager

The optimizer relies on accurate statistics:

### Table Statistics
- `row_count`: Total number of rows
- `page_count`: Number of data pages

### Column Statistics
- `distinct_count`: Number of Distinct Values (NDV)
- `null_count`: Number of NULL values
- `min_value`, `max_value`: Range bounds
- `histogram`: Value distribution

### Selectivity Estimation

**Equality**: `selectivity = 1 / NDV`
**Range**: `selectivity = (high - low) / (max - min)`
**AND**: `sel(A AND B) = sel(A) × sel(B)` (assuming independence)
**OR**: `sel(A OR B) = sel(A) + sel(B) - sel(A) × sel(B)`

## EXPLAIN Output

Example:
```
╔══════════════════════════════════════════════════════════════════╗
║                      QUERY EXECUTION PLAN                        ║
╚══════════════════════════════════════════════════════════════════╝

CHOSEN PLAN:
  IndexScan(table=employees, index=idx_dept, type=RANGE, cost=404)

ESTIMATED COST: 404
ESTIMATED ROWS: 100

─────────────────────────────────────────────────────────────────
CONSIDERED ALTERNATIVES:

  Plan 1: TableScan(employees)
    Cost: 1100
    Reason rejected: cost 696 higher than chosen plan

─────────────────────────────────────────────────────────────────
OPTIMIZER NOTES:
  • Using index scan for efficient lookup
  • Low selectivity (1%) makes index beneficial
  • 2.7x faster than table scan
```

## Oracle Comparison

| Aspect | Oracle CBO | MiniOracleDB |
|--------|------------|--------------|
| Statistics | DBMS_STATS | StatisticsManager |
| Cost Model | Complex (1000s of factors) | Simplified (I/O + CPU) |
| Histograms | Multiple types | Equi-depth |
| Hints | Extensive | Not implemented |
| Cardinality | Sophisticated models | Basic selectivity |
