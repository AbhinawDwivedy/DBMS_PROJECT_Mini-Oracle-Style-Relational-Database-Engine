# Write-Ahead Logging & Recovery

The recovery subsystem ensures database consistency after crashes using ARIES-style Write-Ahead Logging.

## WAL Protocol

**Rule**: Log the change BEFORE modifying the data page.

```
┌─────────────┐     ┌─────────────┐     ┌─────────────┐
│   Client    │────►│  Log Buffer │────►│   Log File  │
│  (INSERT)   │     │  (in RAM)   │     │  (on disk)  │
└─────────────┘     └─────────────┘     └─────────────┘
       │                   │                    │
       │                   │                    │
       │            ┌──────▼──────┐             │
       │            │   Flush     │             │
       │            │  (on COMMIT)│             │
       │            └─────────────┘             │
       │                                        │
       ▼                                        │
┌─────────────────┐                             │
│   Data Pages    │◄────────────────────────────┘
│  (Buffer Pool)  │     (Recovery restores consistency)
└─────────────────┘
```

## Log Record Format

```
┌────────────────────────────────────────────────────────────┐
│                     Log Record Header                      │
├──────────┬──────────┬──────────┬──────────┬───────────────┤
│   Size   │   LSN    │ Prev_LSN │  TxnID   │     Type      │
│ (4 bytes)│ (8 bytes)│ (8 bytes)│ (8 bytes)│   (1 byte)    │
└──────────┴──────────┴──────────┴──────────┴───────────────┘

Types:
  - BEGIN:      Transaction start
  - COMMIT:     Transaction commit
  - ABORT:      Transaction rollback
  - INSERT:     + TableID + RID + TupleData
  - DELETE:     + TableID + RID + TupleData (for undo)
  - UPDATE:     + TableID + RID + OldData + NewData
  - CHECKPOINT: + ActiveTxnList
```

## ARIES Recovery Algorithm

### Phase 1: Analysis

Scan log to determine:
- Active transactions at crash time
- Dirty pages in buffer pool

```
Analysis:
    active_txns = {}
    dirty_pages = {}
    
    for each log record:
        if BEGIN:
            active_txns[txn_id] = {last_lsn, uncommitted}
        if COMMIT or ABORT:
            active_txns[txn_id].committed = true
        if INSERT/DELETE/UPDATE:
            dirty_pages[page_id] = min(dirty_pages[page_id], lsn)
            active_txns[txn_id].last_lsn = lsn
```

### Phase 2: Redo

Replay all logged actions to restore database state:

```
Redo:
    for each log record (forward):
        if INSERT:
            re-insert tuple at RID
        if DELETE:
            re-delete tuple at RID
        if UPDATE:
            apply new_data at RID
```

### Phase 3: Undo

Rollback uncommitted transactions:

```
Undo:
    for each uncommitted transaction:
        lsn = txn.last_lsn
        while lsn != INVALID:
            record = read_log(lsn)
            if INSERT:
                delete tuple at RID  (undo insert)
            if DELETE:
                insert tuple at RID  (undo delete)
            if UPDATE:
                apply old_data at RID  (undo update)
            lsn = record.prev_lsn
```

## Checkpointing

Periodic checkpoints reduce recovery time:

```
Checkpoint:
    1. Start checkpoint
    2. Write CHECKPOINT record with active transaction list
    3. Flush all dirty pages
    4. End checkpoint
    
Recovery can start from last checkpoint instead of log beginning.
```

## Example Recovery Scenario

**Before Crash**:
```
LSN=1: BEGIN T1
LSN=2: INSERT T1, (1,0), <data1>
LSN=3: BEGIN T2
LSN=4: UPDATE T2, (1,0), <old>, <new>
LSN=5: COMMIT T2
LSN=6: INSERT T1, (1,1), <data2>
--- CRASH ---
```

**Recovery**:
1. **Analysis**: T1=uncommitted, T2=committed
2. **Redo**: Apply all changes (LSN 2,4,6)
3. **Undo**: Roll back T1's changes (undo 6, undo 2)

**Final State**: Only T2's update remains.
