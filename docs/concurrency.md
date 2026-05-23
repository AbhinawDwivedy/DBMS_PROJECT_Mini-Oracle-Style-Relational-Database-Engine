# MVCC Concurrency Control

Multi-Version Concurrency Control (MVCC) provides snapshot isolation where readers never block writers and writers never block readers.

## Overview

```
┌─────────────────────────────────────────────────────────────┐
│                    Transaction Manager                      │
│     ┌─────────────────────────────────────────────────┐     │
│     │ Transaction Table                               │     │
│     │ TxnID=100: ACTIVE, snapshot=99                  │     │
│     │ TxnID=101: COMMITTED                            │     │
│     │ TxnID=102: ACTIVE, snapshot=100                 │     │
│     └─────────────────────────────────────────────────┘     │
└─────────────────────────────────────────────────────────────┘
                              │
┌─────────────────────────────▼───────────────────────────────┐
│                      MVCC Manager                           │
│                                                             │
│   Version Chains (per RID):                                 │
│                                                             │
│   RID(1,0) ──► [V3: txn=102] ──► [V2: txn=100] ──► [V1]    │
│   RID(1,1) ──► [V2: txn=101, del=102] ──► [V1: txn=99]     │
│   RID(1,2) ──► [V1: txn=98]                                 │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

## Version Visibility Rules

A version V is visible to transaction T with snapshot S if:

1. **Own writes**: `V.create_ts == T.id` (and not self-deleted)
2. **Committed before snapshot**: `V.create_ts < S` AND `V.delete_ts > S` (or not deleted)

```cpp
bool IsVisible(Version* V, TxnID T, TxnID S) {
    // Rule 1: Own transaction's writes
    if (V.create_ts == T) {
        return V.delete_ts != T;  // Not self-deleted
    }
    
    // Rule 2: Committed and not deleted in snapshot
    if (V.create_ts > S) return false;  // Created after snapshot
    if (V.delete_ts != INVALID && V.delete_ts <= S) return false;  // Deleted before snapshot
    
    return true;
}
```

## Transaction Lifecycle

```
BEGIN TRANSACTION
    │
    ├── Assign TxnID (monotonic)
    ├── Take snapshot (current global timestamp)
    │
    ▼
EXECUTING
    │
    ├── READ: Find visible version in chain
    ├── WRITE: Create new version, link to chain
    ├── DELETE: Set delete_ts on current version
    │
    ▼
COMMIT / ABORT
    │
    ├── COMMIT: Increment global timestamp
    ├── ABORT: Mark versions for garbage collection
    │
    ▼
END TRANSACTION
```

## Garbage Collection

Old versions can be collected when no active transaction can see them:

```cpp
void GarbageCollect(TxnID min_active) {
    for (each version chain) {
        // Keep versions that might be visible to active transactions
        // Remove versions where:
        //   delete_ts < min_active (no one can see it)
        //   AND there's a newer committed version
    }
}
```

## Oracle Comparison

| Aspect | Oracle | MiniOracleDB |
|--------|--------|--------------|
| Storage | UNDO tablespace | In-memory version chains |
| Retention | Automatic tuning | Manual GC |
| Read consistency | SCN-based | Snapshot timestamp |
| Rollback | UNDO records | Version chain traversal |
