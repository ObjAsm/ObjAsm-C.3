# Database Test Runner

Test runner for the ObjAsm Database cluster (DB_Table, DB_Field, DB_Record, DB_Index, DB_Memo,
DB_Query, DB_Routines), built like Projects\Experimental\ObjMemLibTestRunner.

## Build and run

1. Before the first build, add this line to the DB_Memo object in Code\Objects\Database.inc
   (next to `VirtualMethod Use, PSTRING`):

       VirtualMethod     Zap

   The fixed DB_Table.Zap calls DB_Memo.Zap, which exists in Closed Source\DB_Memo.inc but is not
   declared in Database.inc. Without the line neither Database.lib nor this runner assembles.
2. Run `Make.cmd` in this folder (or F5 in ADE with DatabaseTestRunner.adesln).
3. Start DatabaseTestRunner.exe. Results go to the DebugCenter window; the main window title shows
   "Passed: n   Failed: m" when the run is done.

`DB_FROM_SOURCE equ TRUE` in DatabaseTestRunner.asm compiles the Database cluster from the current
sources (Code\Objects\Database.inc + Closed Source\DB_*.inc), so the fixes are tested without
rebuilding Database.lib. Set it to FALSE to test the prebuilt library instead.

## Reading the output

* Every test prints `<name>: Pass` or `<name>: FAIL`. Search for FAIL.
* Negative tests provoke errors on purpose, so the library prints its own error lines
  (Object ID, Error Code, ...). Those are expected.
* AppendRecord leaves indexing new records to the caller (as DB_RecordEditorDlg does with
  DB_Index.InsertRecord). The index tests do the same through the AppendIndexed helper, so an
  "Assertion failed ... SeekKeyRecNo" line now points to a real index problem.

## Files

All test files are created in %TEMP%\OA_DB.Test\ and overwritten on each run. Sample.dbf is never
used.

## Coverage

| Group | What is checked |
|---|---|
| DB_Routines | JDN date conversion, TimeToMS, TimestampToStr, StrToNum, StrToDate, DateToStr, StrToReal8, logical conversions, GetStdFieldInfo |
| Register preservation | CheckProc around the main DB_Table methods |
| Table basics | New, AppendField, AppendRecord, Close, Use, header layout, year stored as year-1900, file size |
| Header validation | Use rejects bad signature, short header, field overflow, truncated file and leaves the table closed |
| Field types | C, W, N, D, L, I, F, O, T, +, @, 8: defaults, AutoInc, raw round trip, persistence, DataGetStr/DataPutStr |
| Record operations | Delete, Deleted?, range checks on Delete/Deleted?/DataGetFrom/DataPutAt |
| Record cache | AppendRecord and Get with a full cache (capacity forced to 3) |
| Pack | no deletions, cancel, 3 deletions, order, truncation, everything deleted |
| Zap | records and index emptied, append afterwards |
| Index ordering | C, C above 7Fh (unsigned), W, I (signed), D, timestamp (date before time), O, N with positive and negative values; built by Reindex and by automatic updates |
| Index seek | empty index, SeekTop/SeekBottom, Skip, AtTop/AtBottom, Seek miss above/below/between, duplicates, SeekKeyRecNo, key change through DataPutAt |
| IndexedOn | reopen, key test mode, field link, automatic update after reopen, missing file, type mismatch |
| Pack with index | Pack + Reindex consistency |
| Index stress | 3000 signed keys, 800 random updates, backward walk, reopen; 1500 char keys inserted one by one plus 200 updates |
| DB_Memo | Put/GetFrom single block and chains, DeleteAt and reuse, block cycle and size corruption, Close/Use, Zap, non memo file |
| Table with memo | Use opens the .dbt (WIDE build, dot in folder name, file without extension) |
| DB_Query | Start with and without index, RecNoAt, ForEach, ForEachRev, FirstThat, LastThat, InsertAt, Insert growth, DeleteAt, DeleteAll |

## Notes

N (numeric) keys are compared by value since the KTM_NUM key test mode was added (review item M2).
N indexes created before that change were built with a text compare and must be rebuilt with Reindex.

When IndexedOn fails, the runner prints the error code and the size of the index file on the debug
output (-1 means the file can not be opened, for example because it is still open).
