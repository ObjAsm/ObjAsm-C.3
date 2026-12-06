; ==================================================================================================
; Title:      TestFunctions.inc
; Author:     G. Friedrich
; Purpose:    Regression and functional test suite for the ObjAsm Database object cluster
;             (DB_Table, DB_Field, DB_Record, DB_Index, DB_Memo, DB_Query and DB_Routines).
; Version:    See DatabaseTestRunner.asm
; Notes:      - Every test writes its result to the debug window as "<name>: Pass" or
;               "<name>: FAIL" (DbgText / DbgWarning), like the ObjMemLibTestRunner.
;             - Pass/fail counters are kept in dTestsPassed / dTestsFailed and a summary is shown
;               at the end and in the main window title.
;             - All files are created in %TEMP%\OA_DB.Test\ (the dot in the folder name is on
;               purpose: it exercises the memo file name logic of DB_Table.Use). Sample.dbf is
;               never touched.
;             - Negative tests provoke library errors on purpose. The library then writes its own
;               error lines (Object ID, Error Code, ...) to the debug window. That is expected; only
;               the "FAIL" lines count.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Reporting macros
; --------------------------------------------------------------------------------------------------

; Macro:      TestResult
; Purpose:    Count and report the result of one test.
; Arguments:  Arg1: Condition, e.g. <eax == OBJ_OK>. TRUE means the test passed.
;             Arg2: Test name (plain text, no quotes, commas or exclamation marks).
; Note:       Inside the condition write != as !!= and <, > as !<, !> (MASM literal escapes).

TestResult macro Condition:req, TestName:req
  .if Condition
    inc dTestsPassed
    DbgText "&TestName&: Pass"
    invoke LogLine, $OfsCStrA("&TestName&: Pass")
  .else
    inc dTestsFailed
    DbgWarning "&TestName&: FAIL"
    invoke LogLine, $OfsCStrA("&TestName&: FAIL")
  .endif
endm

LogLine proto :POINTER

; Macro:      TestSection
; Purpose:    Print a section header in the debug window.

TestSection macro SectionName:req
  DbgLine
  DbgText "=== &SectionName& ==="
  invoke LogLine, $OfsCStrA("=== &SectionName& ===")
endm

; Macro:      CheckProc (same as in ObjMemLibTestRunner)
; Purpose:    Call a procedure and verify that it preserves the non volatile registers.
; Note:       Destroys xbx, xdi, xsi and r12..r15. The calling procedure must save them.

CheckProc macro Procedure:req, Message:req
  mov xsi, -1
  mov xdi, -1
  mov xbx, -1
  mov xSafeRSP, xsp
  mov xSafeRBP, xbp
  mov xSafeRSI, xsi
  mov xSafeRDI, xdi
  mov xSafeRBX, xbx
  if TARGET_BITNESS eq 64
  mov r12, -1
  mov r13, -1
  mov r14, -1
  mov r15, -1
  mov xSafeR12, r12
  mov xSafeR13, r13
  mov xSafeR14, r14
  mov xSafeR15, r15
  endif
  Procedure
  .if xbx != xSafeRBX
    inc dTestsFailed
    DbgWarning "&Message& failed preserving xbx"
  .endif
  .if xdi != xSafeRDI
    inc dTestsFailed
    DbgWarning "&Message& failed preserving xdi"
  .endif
  .if xsi != xSafeRSI
    inc dTestsFailed
    DbgWarning "&Message& failed preserving xsi"
  .endif
  .if xsp != xSafeRSP
    inc dTestsFailed
    DbgWarning "&Message& failed preserving xsp"
  .endif
  .if xbp != xSafeRBP
    inc dTestsFailed
    DbgWarning "&Message& failed preserving xbp"
  .endif
  if TARGET_BITNESS eq 64
  .if r12 != xSafeR12
    inc dTestsFailed
    DbgWarning "&Message& failed preserving r12"
  .endif
  .if r13 != xSafeR13
    inc dTestsFailed
    DbgWarning "&Message& failed preserving r13"
  .endif
  .if r14 != xSafeR14
    inc dTestsFailed
    DbgWarning "&Message& failed preserving r14"
  .endif
  .if r15 != xSafeR15
    inc dTestsFailed
    DbgWarning "&Message& failed preserving r15"
  .endif
  endif
endm


; --------------------------------------------------------------------------------------------------
; Test data
; --------------------------------------------------------------------------------------------------

MAX_ORDER   equ   64                                    ;Max records collected by CollectOrder

.data
dTestsPassed    DWORD   0
dTestsFailed    DWORD   0
dRandSeed       DWORD   1234567h
dCollectCount   DWORD   0
dCollected      DWORD   MAX_ORDER dup (0)
cTmpDir         CHR     MAX_PATH dup (0)
cResultFile     CHR     MAX_PATH dup (0)

;Date format DD.MM.YYYY, used by DB_Field.DataPutStr / DataGetStr for D fields
AppSetup        APP_SETUP {0, FDF_DD?MM?YYYY, ".", ":", "."}

.const
;Key ordering data. Each table holds the raw field values followed by the expected RecNo order.

;C (ANSI char), length 10
CharVals    BYTE  "delta     ", "alpha     ", "charlie   ", "bravo     ", "echo      "
CharExp     DWORD 2, 4, 3, 1, 5

;C with characters >= 80h. Unsigned compare puts 0C4h after "Z".
HiAnsiVals  BYTE  "Zulu      ", 0C4h, "pfel     ", "Alpha     "
HiAnsiExp   DWORD 3, 1, 2

;W (WIDE char), length 10 bytes = 5 WIDE chars
WideVals    WORD  "d", "o", "g", " ", " "
            WORD  "c", "a", "t", " ", " "
            WORD  "e", "m", "u", " ", " "
WideExp     DWORD 2, 1, 3

;I (signed 32 bit). Signed compare must put negatives first.
IntVals     SDWORD 5, -3, 100, 0, -200, 7
IntExp      DWORD  5, 2, 4, 1, 6, 3

;D (date YYYYMMDD)
DateVals    BYTE  "20240115", "19991231", "20240101", "20000229"
DateExp     DWORD 2, 4, 3, 1

;@ (timestamp: Julian day number, milliseconds). The date must be compared before the time.
TsVals      DWORD 2460001, 1000
            DWORD 2460000, 50000000
            DWORD 2460000, 10
            DWORD 2459999, 86399999
TsExp       DWORD 4, 3, 2, 1

;O (REAL8)
Real8Vals   REAL8 2.25, -1.5, 0.0, 100.0, -0.25
Real8Exp    DWORD 2, 5, 3, 1, 4

;N (numeric) length 8, 2 decimals, positive values
NumVals     BYTE  "   12.50", "    3.00", "  100.25", "    0.75"
NumExp      DWORD 4, 2, 1, 3
;N (numeric) length 8, 2 decimals, mixed signs (review item M2)
NumNegVals  BYTE  "   -3.50", "    2.00", "   -1.00", "    0.00", "  -10.25"
NumNegExp   DWORD 5, 1, 3, 4, 2

;Field type test values
FtName      BYTE  "Hello     "
FtWName     WORD  "W", "i", "d", "e", " "
FtAmount    BYTE  "   12.50"
FtDate      BYTE  "20240315"
FtBool      BYTE  "T"
FtInt       SDWORD -12345
FtReal4     REAL4 1.5
FtReal8     REAL8 -2.75
FtReal10    REAL10 3.5
FtStamp     DWORD 2451545, 3723004                      ;2000/01/01 01:02:03.004
FtUtf8      BYTE  "utf8      "
FtBlanks    BYTE  "          "
FtWBlanks   WORD  " ", " ", " ", " ", " "

Real8_3_25  REAL8 3.25

.code

; --------------------------------------------------------------------------------------------------
; Helper procedures
; --------------------------------------------------------------------------------------------------

; Procedure:  TestRand
; Purpose:    Simple deterministic pseudo random number generator (LCG).
; Return:     eax = Random number in [0..00FFFFFFh].

TestRand proc
  mov eax, dRandSeed
  imul eax, eax, 1103515245
  add eax, 12345
  mov dRandSeed, eax
  shr eax, 8
  ret
TestRand endp

; Procedure:  InitTestEnv
; Purpose:    Create the temp folder used by all tests.

InitTestEnv proc
  invoke GetTempPathW, MAX_PATH, offset cTmpDir
  invoke StrCatW, offset cTmpDir, $OfsCStrW("OA_DB.Test\")
  invoke CreateDirectoryW, offset cTmpDir, NULL         ;Ignore ERROR_ALREADY_EXISTS
  invoke StrCopyW, offset cResultFile, offset cTmpDir
  invoke StrCatW, offset cResultFile, $OfsCStrW("results.txt")
  invoke DeleteFileW, offset cResultFile
  m2z dTestsPassed
  m2z dTestsFailed
  ret
InitTestEnv endp

; Procedure:  MakeTmpName
; Purpose:    Build a full path in the temp folder and delete any file left from a previous run.
; Arguments:  Arg1: -> Destination buffer (MAX_PATH CHRs).
;             Arg2: -> File name (WIDE).

MakeTmpName proc pDst:POINTER, pName:POINTER
  invoke StrCopyW, pDst, offset cTmpDir
  invoke StrCatW, pDst, pName
  invoke DeleteFileW, pDst
  ret
MakeTmpName endp

; Procedure:  GetFileSize64
; Purpose:    Return the size of a file.
; Arguments:  Arg1: -> File name.
; Return:     eax = File size or -1 if the file can not be opened.

GetFileSize64 proc pName:POINTER
  local hFile:HANDLE, qSize:QWORD

  invoke CreateFileW, pName, GENERIC_READ, FILE_SHARE_READ or FILE_SHARE_WRITE, NULL, \
                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL
  .if xax == INVALID_HANDLE_VALUE
    mov eax, -1
  .else
    mov hFile, xax
    invoke GetFileSizeEx, hFile, addr qSize
    invoke CloseHandle, hFile
    mov eax, DWORD ptr qSize
  .endif
  ret
GetFileSize64 endp

; Procedure:  ReadFileBytes
; Purpose:    Read bytes from the beginning of a file.
; Arguments:  Arg1: -> File name.
;             Arg2: -> Buffer.
;             Arg3: Number of bytes.
; Return:     eax = Number of bytes read.

ReadFileBytes proc pName:POINTER, pBuffer:POINTER, dCount:DWORD
  local hFile:HANDLE, dRead:DWORD

  mov dRead, 0
  invoke CreateFileW, pName, GENERIC_READ, FILE_SHARE_READ or FILE_SHARE_WRITE, NULL, \
                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL
  .if xax != INVALID_HANDLE_VALUE
    mov hFile, xax
    invoke ReadFile, hFile, pBuffer, dCount, addr dRead, NULL
    invoke CloseHandle, hFile
  .endif
  mov eax, dRead
  ret
ReadFileBytes endp

; Procedure:  WriteFileBytes
; Purpose:    Create a file with the given content (used to craft corrupt files).
; Arguments:  Arg1: -> File name.
;             Arg2: -> Data.
;             Arg3: Number of bytes.

WriteFileBytes proc pName:POINTER, pData:POINTER, dCount:DWORD
  local hFile:HANDLE, dWritten:DWORD

  invoke CreateFileW, pName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL
  .if xax != INVALID_HANDLE_VALUE
    mov hFile, xax
    invoke WriteFile, hFile, pData, dCount, addr dWritten, NULL
    invoke CloseHandle, hFile
  .endif
  ret
WriteFileBytes endp

; Procedure:  NewTableObj
; Purpose:    Allocate and initialize a DB_Table object.
; Return:     xax -> DB_Table or NULL.

NewTableObj proc uses xbx
  New DB_Table
  .if xax != NULL
    mov xbx, xax
    OCall xbx::DB_Table.Init, NULL, offset AppSetup
    mov xax, xbx
  .endif
  ret
NewTableObj endp

; Procedure:  CreateKeyTable
; Purpose:    Create a new table with a single field named "KEY".
; Arguments:  Arg1: -> File name.
;             Arg2: Field type.
;             Arg3: Field length.
;             Arg4: Decimals.
; Return:     xax -> DB_Table or NULL.

CreateKeyTable proc uses xbx pName:POINTER, dType:DWORD, dLength:DWORD, dDecimals:DWORD
  invoke NewTableObj
  .if xax != NULL
    mov xbx, xax
    OCall xbx::DB_Table.New, pName, TRUE
    .if eax == OBJ_OK
      OCall xbx::DB_Table.AppendField, $OfsCStrA("KEY"), dType, dLength, dDecimals
    .endif
    .if eax != OBJ_OK
      DbgHex eax, "CreateKeyTable failed (New or AppendField), error code"
      DbgStr pName
      Destroy xbx
      xor ebx, ebx
    .endif
    mov xax, xbx
  .endif
  ret
CreateKeyTable endp

; Procedure:  GetField
; Purpose:    Return the DB_Field at a position.
; Return:     xax -> DB_Field or NULL.

GetField proc uses xbx pTable:POINTER, dFieldNo:DWORD
  mov xbx, pTable
  OCall [xbx].$Obj(DB_Table).Fields::Collection.ItemAt, dFieldNo
  ret
GetField endp

; Procedure:  GetRecord
; Purpose:    Load a record into the cache and return it.
; Return:     xax -> DB_Record or NULL.

GetRecord proc uses xbx pTable:POINTER, dRecNo:DWORD
  mov xbx, pTable
  OCall [xbx].$Obj(DB_Table).Records::DB_RecordCache.Get, dRecNo
  .if eax == OBJ_OK
    mov xax, xcx
  .else
    xor eax, eax
  .endif
  ret
GetRecord endp

; Procedure:  NumRecs
; Return:     eax = Number of records of the table.

NumRecs proc pTable:POINTER
  mov xcx, pTable
  mov eax, [xcx].$Obj(DB_Table).Descriptor.dNumRecs
  ret
NumRecs endp

; Procedure:  PutDW
; Purpose:    Write a DWORD into a 4 byte field.
; Return:     eax = Error code.

PutDW proc pTable:POINTER, dRecNo:DWORD, dFieldNo:DWORD, dValue:DWORD
  local dTmp:DWORD

  m2m dTmp, dValue, eax
  OCall pTable::DB_Table.DataPutAt, dRecNo, dFieldNo, addr dTmp
  ret
PutDW endp

; Procedure:  GetDW
; Purpose:    Read a DWORD from a 4 byte field.
; Return:     eax = Value or 0DEADBEEFh on error.

GetDW proc pTable:POINTER, dRecNo:DWORD, dFieldNo:DWORD
  OCall pTable::DB_Table.DataGetFrom, dRecNo, dFieldNo
  .if eax == OBJ_OK && xcx != NULL
    mov eax, [xcx]
  .else
    mov eax, 0DEADBEEFh
  .endif
  ret
GetDW endp

; Procedure:  PadA
; Purpose:    Copy an ANSI string into a buffer and fill the rest with blanks (no ZTC).
; Arguments:  Arg1: -> Destination.
;             Arg2: -> Source ANSI string.
;             Arg3: Total length.

PadA proc uses xdi pDst:POINTER, pSrcA:POINTER, dLength:DWORD
  mov xdi, pDst
  mov ecx, dLength
  mov al, " "
  rep stosb
  invoke StrLengthA, pSrcA
  .if eax > dLength
    mov eax, dLength
  .endif
  invoke MemClone, pDst, pSrcA, eax
  ret
PadA endp

; Procedure:  PutStrA
; Purpose:    Write a blank padded ANSI string into a field.
; Return:     eax = Error code.

PutStrA proc pTable:POINTER, dRecNo:DWORD, dFieldNo:DWORD, pSrcA:POINTER, dLength:DWORD
  local bBuffer[256]:BYTE

  invoke PadA, addr bBuffer, pSrcA, dLength
  OCall pTable::DB_Table.DataPutAt, dRecNo, dFieldNo, addr bBuffer
  ret
PutStrA endp

; Procedure:  FieldEquals
; Purpose:    Compare a field content with reference data.
; Return:     eax = TRUE if the field has the expected size and content.

FieldEquals proc uses xbx pTable:POINTER, dRecNo:DWORD, dFieldNo:DWORD, pExpected:POINTER, \
                 dLength:DWORD
  OCall pTable::DB_Table.DataGetFrom, dRecNo, dFieldNo
  xor ebx, ebx
  .if eax == OBJ_OK && xcx != NULL && edx == dLength
    invoke MemComp, xcx, pExpected, dLength
    .if eax == 0
      mov ebx, TRUE
    .endif
  .endif
  mov eax, ebx
  ret
FieldEquals endp

; Procedure:  FieldGetStr
; Purpose:    DB_Field.DataGetStr for a record number. Writes an empty string if the record can't
;             be loaded, so a library failure shows up as FAIL instead of a crash.
; Return:     eax = Error code.

FieldGetStr proc uses xbx pTable:POINTER, dRecNo:DWORD, dFieldNo:DWORD, pBuffer:POINTER
  mov xax, pBuffer
  mov CHR ptr [xax], 0
  invoke GetRecord, pTable, dRecNo
  .if xax == NULL
    DbgWarning "FieldGetStr: record could not be loaded"
    mov eax, -1
    ret
  .endif
  mov xbx, xax
  invoke GetField, pTable, dFieldNo
  OCall xax::DB_Field.DataGetStr, xbx, pBuffer
  ret
FieldGetStr endp

; Procedure:  FieldPutStr
; Purpose:    DB_Field.DataPutStr for a record number. Skips the call if the record can't be
;             loaded.
; Return:     eax = Error code.

FieldPutStr proc uses xbx pTable:POINTER, dRecNo:DWORD, dFieldNo:DWORD, pString:POINTER
  invoke GetRecord, pTable, dRecNo
  .if xax == NULL
    DbgWarning "FieldPutStr: record could not be loaded"
    mov eax, -1
    ret
  .endif
  mov xbx, xax
  invoke GetField, pTable, dFieldNo
  OCall xax::DB_Field.DataPutStr, xbx, pString
  ret
FieldPutStr endp

; Procedure:  AppendIndexed
; Purpose:    DB_Table.AppendRecord plus inserting the new record into every attached index.
;             AppendRecord leaves indexing to the caller (DB_RecordEditorDlg does the same with
;             DB_Index.InsertRecord), so DataPutAt can later find and replace the default key.
; Return:     eax = Error code.
;             ecx = Record number.

AppendIndexed proc uses xbx xsi pTable:POINTER
  local dNewRecNo:DWORD, pRecord:POINTER

  OCall pTable::DB_Table.AppendRecord
  .if eax != OBJ_OK
    ret
  .endif
  mov dNewRecNo, ecx
  invoke GetRecord, pTable, dNewRecNo
  .if xax != NULL
    mov pRecord, xax
    mov xsi, pTable
    xor ebx, ebx
    .while ebx < [xsi].$Obj(DB_Table).Fields.dCount
      OCall [xsi].$Obj(DB_Table).Fields::Collection.ItemAt, ebx
      mov xcx, [xax].$Obj(DB_Field).pIndex
      .if xcx != NULL
        OCall xcx::DB_Index.InsertRecord, pRecord
      .endif
      inc ebx
    .endw
  .endif
  xor eax, eax
  mov ecx, dNewRecNo
  ret
AppendIndexed endp

; Procedure:  CollectOrder
; Purpose:    Walk an index from top to bottom and store the record numbers.
; Arguments:  Arg1: -> DB_Index.
;             Arg2: -> DWORD array.
;             Arg3: Array capacity.
; Return:     eax = Number of record numbers stored.

CollectOrder proc uses xbx xdi pIndex:POINTER, pOut:POINTER, dMax:DWORD
  mov xdi, pOut
  xor ebx, ebx
  OCall pIndex::DB_Index.SeekTop
  .while eax != 0
    .break .if ebx >= dMax
    mov [xdi + sizeof(DWORD)*xbx], eax
    inc ebx
    OCall pIndex::DB_Index.Skip, 1
  .endw
  mov eax, ebx
  ret
CollectOrder endp

; Procedure:  VerifyIndex
; Purpose:    Walk an index from top to bottom checking that keys are in non decreasing order,
;             that every RecNo is valid and that each RecNo appears at most once.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: -> DB_Index.
;             Arg3: Field number of the key.
; Return:     eax = Number of entries visited.
;             ecx = Number of errors found.

VerifyIndex proc uses xbx xdi xsi r12 r13, pTable:POINTER, pIndex:POINTER, dFieldNo:DWORD
  local bPrevKey[DB_INDEX_KEY_SIZE_MAX]:BYTE, pSeen:POINTER, dKeyLen:DWORD, dSeenSize:DWORD

  xor r12d, r12d                                        ;r12d = entries
  xor r13d, r13d                                        ;r13d = errors
  mov xcx, pIndex
  mov xax, [xcx].$Obj(DB_Index).xKeySize
  mov dKeyLen, eax

  invoke NumRecs, pTable
  inc eax
  mov dSeenSize, eax
  MemAlloc eax                                          ;One flag byte per RecNo
  mov pSeen, xax
  .if xax == NULL
    mov ecx, 1
    xor eax, eax
    ret
  .endif
  invoke MemZero, pSeen, dSeenSize

  OCall pIndex::DB_Index.SeekTop
  .while eax != 0
    mov ebx, eax                                        ;ebx = RecNo
    invoke NumRecs, pTable
    .if ebx > eax
      inc r13d                                          ;RecNo out of range
      .break
    .endif
    mov xdx, pSeen
    .if BYTE ptr [xdx + xbx] != 0
      inc r13d                                          ;RecNo seen twice
      .break                                            ;Avoid endless loops
    .endif
    mov BYTE ptr [xdx + xbx], 1

    OCall pTable::DB_Table.DataGetFrom, ebx, dFieldNo
    .if eax != OBJ_OK
      inc r13d
      .break
    .endif
    mov xsi, xcx                                        ;xsi -> current key
    .if r12d != 0
      OCall pIndex::DB_Index.KeyTest, LE_TEST, addr bPrevKey, xsi
      .if eax == FALSE
        inc r13d                                        ;Previous key > current key
      .endif
    .endif
    invoke MemClone, addr bPrevKey, xsi, dKeyLen
    inc r12d
    OCall pIndex::DB_Index.Skip, 1
  .endw

  MemFree pSeen
  mov eax, r12d
  mov ecx, r13d
  ret
VerifyIndex endp

; Procedure:  CountBackward
; Purpose:    Count the index entries walking from the bottom to the top.
; Return:     eax = Number of entries.

CountBackward proc uses xbx pIndex:POINTER, dMax:DWORD
  xor ebx, ebx
  OCall pIndex::DB_Index.SeekBottom
  .while eax != 0
    inc ebx
    .break .if ebx > dMax                               ;Avoid endless loops
    OCall pIndex::DB_Index.Skip, -1
  .endw
  mov eax, ebx
  ret
CountBackward endp

; Procedure:  CreateIndex
; Purpose:    Create a new index on a field.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: Field number.
;             Arg3: -> Index file name.
;             Arg4: TRUE to rebuild the index from the table content.
; Return:     xax -> DB_Index or NULL. The index is owned by the field (destroyed with the table).

CreateIndex proc uses xbx xdi pTable:POINTER, dFieldNo:DWORD, pName:POINTER, dReindex:DWORD
  invoke GetField, pTable, dFieldNo
  .if xax == NULL
    ret
  .endif
  mov xdi, xax                                          ;xdi -> DB_Field
  New DB_Index
  .if xax == NULL
    ret
  .endif
  mov xbx, xax
  OCall xbx::DB_Index.New, xdi, pName                   ;Links the index to the field
  .if eax != OBJ_OK
    mov [xdi].$Obj(DB_Field).pIndex, NULL
    Destroy xbx
    xor eax, eax
    ret
  .endif
  .if dReindex != FALSE
    OCall xbx::DB_Index.Reindex, NULL
    .if eax != OBJ_OK
      xor eax, eax
      ret
    .endif
  .endif
  mov xax, xbx
  ret
CreateIndex endp

; Procedure:  RunOrderTest
; Purpose:    Create a one field table, fill it and check the index order.
; Arguments:  Arg1: Field type.
;             Arg2: Field length.
;             Arg3: Decimals.
;             Arg4: -> Raw field values (dCount * dLength bytes).
;             Arg5: Number of values.
;             Arg6: -> Expected RecNo order.
;             Arg7: FALSE = fill the table, then build the index with Reindex.
;                   TRUE  = create an empty index first and let DataPutAt update it.
; Return:     eax = TRUE if the index order matches the expected order.

RunOrderTest proc uses xbx xdi xsi r12, dType:DWORD, dLength:DWORD, dDecimals:DWORD, \
                  pValues:POINTER, dCount:DWORD, pExpected:POINTER, dAutoUpdate:DWORD
  local cDbf[MAX_PATH]:CHR, cNdx[MAX_PATH]:CHR, dOrder[MAX_ORDER]:DWORD, pTable:POINTER
  local pIndex:POINTER, dCmpSize:DWORD

  xor r12d, r12d                                        ;r12d = result
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Order.dbf")
  invoke MakeTmpName, addr cNdx, $OfsCStrW("T_Order.ndx")
  invoke CreateKeyTable, addr cDbf, dType, dLength, dDecimals
  .if xax == NULL
    DbgWarning "RunOrderTest: table creation failed"
    xor eax, eax
    ret
  .endif
  mov pTable, xax
  mov pIndex, NULL

  .if dAutoUpdate != FALSE
    invoke CreateIndex, pTable, 0, addr cNdx, FALSE
    mov pIndex, xax
  .endif

  mov xsi, pValues
  xor ebx, ebx
  .while ebx < dCount
    invoke AppendIndexed, pTable                 ;ecx = RecNo
    .break .if eax != OBJ_OK
    mov edi, ecx                                        ;ecx is used by OCall for pSelf
    OCall pTable::DB_Table.DataPutAt, edi, 0, xsi
    mov eax, dLength
    add xsi, xax
    inc ebx
  .endw

  .if dAutoUpdate == FALSE
    invoke CreateIndex, pTable, 0, addr cNdx, TRUE
    mov pIndex, xax
  .endif

  .if pIndex != NULL
    invoke CollectOrder, pIndex, addr dOrder, MAX_ORDER
    .if eax == dCount
      mov eax, dCount
      shl eax, 2
      mov dCmpSize, eax
      invoke MemComp, addr dOrder, pExpected, dCmpSize
      .if eax == 0
        ;The bottom must be the last expected RecNo
        OCall pIndex::DB_Index.SeekBottom
        mov ecx, dCount
        dec ecx
        mov xdx, pExpected
        .if eax == [xdx + sizeof(DWORD)*xcx]
          mov r12d, TRUE
        .endif
      .endif
    .endif
  .endif

  Destroy pTable                                        ;Also destroys the index
  mov eax, r12d
  ret
RunOrderTest endp

; Query callbacks -----------------------------------------------------------------------------------

QryFilterEven proc dRecNo:DB_DATA_LINK_TYPE, xData:XWORD
  mov xcx, xData                                        ;xcx -> field data (I field)
  mov eax, [xcx]
  and eax, 1
  xor eax, 1                                            ;TRUE if the value is even
  ret
QryFilterEven endp

QryCollect proc dRecNo:DB_DATA_LINK_TYPE, xParam:XWORD
  mov eax, dRecNo
  mov ecx, dCollectCount
  .if ecx < MAX_ORDER
    lea xdx, dCollected
    mov [xdx + sizeof(DWORD)*xcx], eax
    inc dCollectCount
  .endif
  ret
QryCollect endp

QryGreaterThan proc dRecNo:DB_DATA_LINK_TYPE, xParam:XWORD
  mov eax, dRecNo
  xor ecx, ecx
  .if xax > xParam
    inc ecx
  .endif
  mov eax, ecx
  ret
QryGreaterThan endp


; ==================================================================================================
; Test groups
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Procedure:  TestRoutines
; Purpose:    DB_Routines conversion helpers.

TestRoutines proc uses xbx xdi xsi
  local bNum[16]:BYTE, bDate[16]:BYTE, cStr[64]:CHR, r8Value:REAL8, bLogicVal[4]:BYTE

  TestSection <DB_Routines>

  invoke DB_DateToJDN, 2000, 1, 1
  TestResult <eax == 2451545>, <DB_DateToJDN 2000-01-01>

  invoke DB_JDNToDate, 2451545                          ;eax = Day, edx = Month, ecx = Year
  TestResult <eax == 1 && edx == 1 && ecx == 2000>, <DB_JDNToDate 2451545>

  invoke DB_DateToJDN, 2024, 2, 29
  invoke DB_JDNToDate, eax
  TestResult <eax == 29 && edx == 2 && ecx == 2024>, <DB_DateToJDN and DB_JDNToDate leap day>

  invoke DB_TimeToMS, 1, 2, 3, 4
  TestResult <eax == 3723004>, <DB_TimeToMS>

  invoke DB_TimestampToStr, addr cStr, offset FtStamp
  invoke StrCompW, addr cStr, $OfsCStrW("2000/01/01 01:02:03.004")
  TestResult <eax == 0>, <DB_TimestampToStr>

  invoke DB_StrToNum, addr bNum, $OfsCStr("12.5"), 8, 2
  mov ebx, eax
  invoke MemComp, addr bNum, $OfsCStrA("   12.50"), 8
  TestResult <ebx == 0 && eax == 0>, <DB_StrToNum 12.5 to N 8.2>

  invoke DB_StrToNum, addr bNum, $OfsCStr("-3"), 8, 2
  invoke MemComp, addr bNum, $OfsCStrA("   -3.00"), 8
  TestResult <eax == 0>, <DB_StrToNum -3 to N 8.2>

  invoke DB_StrToNum, addr bNum, $OfsCStr("12a"), 8, 2
  mov ebx, eax
  invoke MemComp, addr bNum, offset FtBlanks, 8
  TestResult <ebx !!= 0 && eax == 0>, <DB_StrToNum rejects 12a>

  invoke DB_StrToDate, addr bDate, $OfsCStr("15.03.2024"), FDF_DD?MM?YYYY
  invoke MemComp, addr bDate, $OfsCStrA("20240315"), 8
  TestResult <eax == 0>, <DB_StrToDate DD.MM.YYYY>

  invoke DB_StrToDate, addr bDate, $OfsCStr("2023-12-01"), FDF_YYYY?MM?DD
  invoke MemComp, addr bDate, $OfsCStrA("20231201"), 8
  TestResult <eax == 0>, <DB_StrToDate YYYY-MM-DD>

  invoke DB_DateToStr, addr cStr, offset FtDate, FDF_YYYY?MM?DD, "-"
  mov CHR ptr [cStr + 10*sizeof(CHR)], 0
  invoke StrCompW, addr cStr, $OfsCStrW("2024-03-15")
  TestResult <eax == 0>, <DB_DateToStr YYYY-MM-DD>

  invoke DB_StrToReal8, addr r8Value, $OfsCStr("3.25")
  ;Allow 2 ULP: StrToSt0 scales by 10^-n, which isn't exact when the FPU runs at 53 bit precision
  mov rax, QWORD ptr r8Value
  sub rax, QWORD ptr Real8_3_25
  mov rcx, rax
  neg rcx
  cmovns rax, rcx                                      ;rax = |difference in ULP|
  TestResult <rax !<= 2>, <DB_StrToReal8 3.25>
  .if rax != 0
    mov rcx, QWORD ptr r8Value
    DbgHex rcx, "DB_StrToReal8 3.25 raw result, exact is 400A000000000000h"
  .endif

  invoke DB_StrToLogical, addr bLogicVal, $OfsCStr("yes")
  TestResult <BYTE ptr bLogicVal == "T">, <DB_StrToLogical yes>
  invoke DB_StrToLogical, addr bLogicVal, $OfsCStr("N")
  TestResult <BYTE ptr bLogicVal == "F">, <DB_StrToLogical N>
  invoke DB_StrToLogical, addr bLogicVal, $OfsCStr("maybe")
  TestResult <BYTE ptr bLogicVal == " ">, <DB_StrToLogical invalid>
  mov bLogicVal, "t"
  invoke DB_LogicalToStr, addr cStr, addr bLogicVal
  invoke StrCompW, addr cStr, $OfsCStrW("TRUE")
  TestResult <eax == 0>, <DB_LogicalToStr>

  invoke DB_GetStdFieldInfo, FDT_SDWORD
  TestResult <[xax].STD_FIELD_INFO.bTestMode == KTM_BIN>, <DB_GetStdFieldInfo I uses KTM_BIN>
  invoke DB_GetStdFieldInfo, FDT_TIMESTAMP
  TestResult <[xax].STD_FIELD_INFO.bLength == 8>, <DB_GetStdFieldInfo timestamp length>
  ret
TestRoutines endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestRegisterPreservation
; Purpose:    Check that the main DB_Table methods preserve the non volatile registers.

TestRegisterPreservation proc uses xbx xdi xsi r12 r13 r14 r15
  local xSafeRSP:XWORD, xSafeRBP:XWORD, xSafeRSI:XWORD, xSafeRDI:XWORD, xSafeRBX:XWORD
  local xSafeR12:XWORD, xSafeR13:XWORD, xSafeR14:XWORD, xSafeR15:XWORD
  local cDbf[MAX_PATH]:CHR, pTable:POINTER, dValue:DWORD, dFailedBefore:DWORD

  TestSection <Register preservation>
  m2m dFailedBefore, dTestsFailed, eax
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Regs.dbf")
  invoke NewTableObj
  mov pTable, xax
  mov dValue, 1234

  CheckProc <OCall pTable::DB_Table.New, addr cDbf, TRUE>, <DB_Table.New>
  CheckProc <OCall pTable::DB_Table.AppendField, $OfsCStrA("NUM"), FDT_SDWORD, 4, 0>, <DB_Table.AppendField>
  CheckProc <OCall pTable::DB_Table.AppendRecord>, <DB_Table.AppendRecord>
  CheckProc <OCall pTable::DB_Table.DataPutAt, 1, 0, addr dValue>, <DB_Table.DataPutAt>
  CheckProc <OCall pTable::DB_Table.DataGetFrom, 1, 0>, <DB_Table.DataGetFrom>
  CheckProc <OCall pTable::DB_Table.Delete, 1, TRUE>, <DB_Table.Delete>
  CheckProc <OCall pTable::DB_Table.Deleted?, 1>, <DB_Table.Deleted?>
  CheckProc <OCall pTable::DB_Table.Flush>, <DB_Table.Flush>
  CheckProc <OCall pTable::DB_Table.Pack, NULL>, <DB_Table.Pack>
  CheckProc <OCall pTable::DB_Table.Close>, <DB_Table.Close>
  CheckProc <OCall pTable::DB_Table.Use, addr cDbf>, <DB_Table.Use>
  CheckProc <OCall pTable::DB_Table.Zap>, <DB_Table.Zap>
  Destroy pTable

  mov eax, dTestsFailed
  TestResult <eax == dFailedBefore>, <DB_Table methods preserve registers>
  ret
TestRegisterPreservation endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestTableBasics
; Purpose:    New, AppendField, AppendRecord, Close, Use and the file layout.

TestTableBasics proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, pTable:POINTER, bHeader[32]:BYTE, SysTime:SYSTEMTIME
  local dRecLen:DWORD, dHdrLen:DWORD

  TestSection <DB_Table basics>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Basic.dbf")
  invoke NewTableObj
  mov pTable, xax
  mov xbx, xax

  OCall pTable::DB_Table.AppendField, $OfsCStrA("NAME"), FDT_CHAR_ANSI, 10, 0
  TestResult <eax == DB_FILE_CLOSED>, <AppendField on a closed table fails>
  OCall pTable::DB_Table.AppendRecord
  TestResult <eax == DB_FILE_CLOSED && ecx == 0>, <AppendRecord on a closed table fails>

  OCall pTable::DB_Table.New, addr cDbf, TRUE
  TestResult <eax == OBJ_OK>, <DB_Table.New>
  TestResult <[xbx].$Obj(DB_Table).hFile !!= INVALID_HANDLE_VALUE>, <DB_Table.New opens the file>

  OCall pTable::DB_Table.New, addr cDbf, TRUE
  TestResult <eax == DB_FILE_ALREADY_OPEN>, <DB_Table.New on an open table fails>

  OCall pTable::DB_Table.AppendField, $OfsCStrA("NAME"), FDT_CHAR_ANSI, 10, 0
  TestResult <eax == OBJ_OK && xcx !!= NULL>, <AppendField C 10>
  OCall pTable::DB_Table.AppendField, $OfsCStrA("NUM"), FDT_SDWORD, 4, 0
  TestResult <eax == OBJ_OK>, <AppendField I 4>
  OCall pTable::DB_Table.AppendField, $OfsCStrA("BORN"), FDT_DATE, 8, 0
  TestResult <eax == OBJ_OK>, <AppendField D 8>

  movzx eax, [xbx].$Obj(DB_Table).Descriptor.wRecordLen
  TestResult <eax == 1 + 10 + 4 + 8>, <Record length includes the deletion mark>
  movzx eax, [xbx].$Obj(DB_Table).Descriptor.wHeaderLen
  TestResult <eax == 32 + 3*32 + 1>, <Header length after 3 fields>
  TestResult <[xbx].$Obj(DB_Table).Fields.dCount == 3>, <Field collection count>

  xor esi, esi
  xor edi, edi                                          ;edi = number of wrong RecNos
  .while esi < 5
    inc esi
    OCall pTable::DB_Table.AppendRecord
    .if eax != OBJ_OK || ecx != esi
      inc edi
    .endif
    invoke PutStrA, pTable, esi, 0, $OfsCStrA("name"), 10
    mov eax, esi
    imul eax, 100
    invoke PutDW, pTable, esi, 1, eax
    invoke PutStrA, pTable, esi, 2, $OfsCStrA("20240101"), 8
  .endw
  TestResult <edi == 0>, <AppendRecord returns consecutive RecNos>
  invoke NumRecs, pTable
  TestResult <eax == 5>, <dNumRecs after 5 appends>

  OCall pTable::DB_Table.AppendField, $OfsCStrA("LATE"), FDT_CHAR_ANSI, 5, 0
  TestResult <eax == DB_NOT_EMPTY>, <AppendField on a table with data fails>

  movzx eax, [xbx].$Obj(DB_Table).Descriptor.wRecordLen
  mov dRecLen, eax
  movzx eax, [xbx].$Obj(DB_Table).Descriptor.wHeaderLen
  mov dHdrLen, eax

  OCall pTable::DB_Table.Close
  TestResult <eax == OBJ_OK>, <DB_Table.Close>
  TestResult <[xbx].$Obj(DB_Table).hFile == INVALID_HANDLE_VALUE>, <DB_Table.Close releases the handle>
  OCall pTable::DB_Table.Close
  TestResult <eax == DB_FILE_CLOSED>, <Second Close reports DB_FILE_CLOSED>

  ;File layout: header + records + EOF marker
  invoke GetFileSize64, addr cDbf
  mov ecx, dRecLen
  imul ecx, 5
  add ecx, dHdrLen
  inc ecx
  TestResult <eax == ecx>, <File size = header + 5 records + EOF marker>

  invoke ReadFileBytes, addr cDbf, addr bHeader, 32
  TestResult <BYTE ptr bHeader == 03h>, <Header file ID 03h>
  ;Regression: the update year must be stored as year - 1900
  invoke GetLocalTime, addr SysTime
  movzx eax, SysTime.wYear
  sub eax, 1900
  movzx ecx, BYTE ptr [bHeader + 1]
  TestResult <eax == ecx>, <Header year stored as year - 1900>
  TestResult <DWORD ptr [bHeader + 4] == 5>, <Header record count on disk>

  ;Reopen
  OCall pTable::DB_Table.Use, addr cDbf
  TestResult <eax == OBJ_OK>, <DB_Table.Use>
  TestResult <[xbx].$Obj(DB_Table).Fields.dCount == 3>, <Use loads 3 fields>
  invoke NumRecs, pTable
  TestResult <eax == 5>, <Use loads the record count>
  invoke GetDW, pTable, 3, 1
  TestResult <eax == 300>, <Data persisted after Close and Use>
  invoke FieldEquals, pTable, 5, 0, $OfsCStrA("name      "), 10
  TestResult <eax !!= FALSE>, <C field persisted after Close and Use>

  OCall pTable::DB_Table.Use, addr cDbf
  TestResult <eax == DB_FILE_ALREADY_OPEN>, <Use on an open table fails>
  OCall pTable::DB_Table.Close

  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_DoesNotExist.dbf")
  OCall pTable::DB_Table.Use, addr cDbf
  TestResult <eax == DB_FILE_NOT_FOUND>, <Use of a missing file fails>
  TestResult <[xbx].$Obj(DB_Table).hFile == INVALID_HANDLE_VALUE>, <Failed Use leaves the table closed>

  Destroy pTable
  ret
TestTableBasics endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestHeaderValidation
; Purpose:    Regression: DB_Table.Use must reject corrupt headers and leave the table closed.

TestHeaderValidation proc uses xbx xdi xsi
  local cBad[MAX_PATH]:CHR, cGood[MAX_PATH]:CHR, pTable:POINTER
  local Header[32 + 32 + 1]:BYTE

  TestSection <DB_Table.Use header validation>
  invoke MakeTmpName, addr cBad, $OfsCStrW("T_Bad.dbf")
  invoke MakeTmpName, addr cGood, $OfsCStrW("T_Good.dbf")

  ;Create a valid table to check that the object recovers after a failed Use
  invoke CreateKeyTable, addr cGood, FDT_CHAR_ANSI, 10, 0
  .if xax != NULL
    mov xbx, xax
    OCall xbx::DB_Table.AppendRecord
    Destroy xbx
  .endif

  invoke NewTableObj
  mov pTable, xax
  mov xbx, xax

  ;1. Wrong signature
  invoke MemZero, addr Header, 32 + 32 + 1
  mov BYTE ptr [Header], 99h
  mov WORD ptr [Header + 8], 32 + 32 + 1                ;wHeaderLen
  mov WORD ptr [Header + 10], 11                        ;wRecordLen
  invoke WriteFileBytes, addr cBad, addr Header, 32 + 32 + 1
  OCall pTable::DB_Table.Use, addr cBad
  TestResult <eax !!= OBJ_OK>, <Use rejects a wrong signature>
  TestResult <[xbx].$Obj(DB_Table).hFile == INVALID_HANDLE_VALUE>, <Wrong signature leaves table closed>

  ;2. Header length too short (would loop through a huge field count)
  mov BYTE ptr [Header], 03h
  mov WORD ptr [Header + 8], 10
  invoke WriteFileBytes, addr cBad, addr Header, 32 + 32 + 1
  OCall pTable::DB_Table.Use, addr cBad
  TestResult <eax !!= OBJ_OK>, <Use rejects a header length below 33>
  TestResult <[xbx].$Obj(DB_Table).hFile == INVALID_HANDLE_VALUE>, <Short header leaves table closed>

  ;3. Field lengths larger than the record length (buffer overflow)
  mov WORD ptr [Header + 8], 32 + 32 + 1
  mov WORD ptr [Header + 10], 5                         ;wRecordLen too small
  mov DWORD ptr [Header + 32], "LIAF"                   ;Field name "FAIL"
  mov BYTE ptr [Header + 32 + 11], FDT_CHAR_ANSI        ;bType
  mov BYTE ptr [Header + 32 + 16], 50                   ;bLength
  mov BYTE ptr [Header + 64], DBT_EOH_MARKER
  invoke WriteFileBytes, addr cBad, addr Header, 32 + 32 + 1
  OCall pTable::DB_Table.Use, addr cBad
  TestResult <eax == DB_FIELD_ERROR>, <Use rejects fields longer than the record>
  TestResult <[xbx].$Obj(DB_Table).hFile == INVALID_HANDLE_VALUE>, <Field overflow leaves table closed>
  TestResult <[xbx].$Obj(DB_Table).Fields.dCount == 0>, <Field overflow leaves no fields behind>

  ;4. Truncated file
  invoke WriteFileBytes, addr cBad, addr Header, 10
  OCall pTable::DB_Table.Use, addr cBad
  TestResult <eax == DB_READ_ERROR>, <Use rejects a truncated header>

  ;5. The same object can open a valid table afterwards
  OCall pTable::DB_Table.Use, addr cGood
  TestResult <eax == OBJ_OK>, <Use of a valid table after failures>
  invoke NumRecs, pTable
  TestResult <eax == 1>, <Valid table record count after failures>

  Destroy pTable
  ret
TestHeaderValidation endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestFieldTypes
; Purpose:    Raw and string read/write for every supported field type, defaults and AutoInc.

FT_NAME   equ 0
FT_WNAME  equ 1
FT_AMOUNT equ 2
FT_DATE   equ 3
FT_BOOL   equ 4
FT_INT    equ 5
FT_REAL4  equ 6
FT_REAL8  equ 7
FT_REAL10 equ 8
FT_AUTO   equ 9
FT_STAMP  equ 10
FT_UTF8   equ 11

TestFieldTypes proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, pTable:POINTER, pField:POINTER
  local cStr[128]:CHR, dAuto1:DWORD, dPass:DWORD

  TestSection <DB_Field types>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Types.dbf")
  invoke NewTableObj
  mov pTable, xax
  mov xbx, xax
  OCall pTable::DB_Table.New, addr cDbf, TRUE
  OCall pTable::DB_Table.AppendField, $OfsCStrA("NAME"),   FDT_CHAR_ANSI, 10, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("WNAME"),  FDT_CHAR_WIDE, 10, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("AMOUNT"), FDT_NUMERIC,    8, 2
  OCall pTable::DB_Table.AppendField, $OfsCStrA("BDATE"),  FDT_DATE,       8, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("ACTIVE"), FDT_BOOL,       1, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("COUNT"),  FDT_SDWORD,     4, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("RATIO"),  FDT_REAL4,      4, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("VALUE"),  FDT_REAL8,      8, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("EXT"),    FDT_REAL10,    10, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("ID"),     FDT_AUTOINC,    4, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("STAMP"),  FDT_TIMESTAMP,  8, 0
  OCall pTable::DB_Table.AppendField, $OfsCStrA("UNAME"),  FDT_CHAR_UTF8, 10, 0
  TestResult <eax == OBJ_OK>, <AppendField for 12 field types>

  OCall pTable::DB_Table.AppendRecord
  OCall pTable::DB_Table.AppendRecord
  TestResult <eax == OBJ_OK && ecx == 2>, <Two records appended>

  ;Default values set by DB_Record.ReInit
  invoke FieldEquals, pTable, 1, FT_NAME, offset FtBlanks, 10
  TestResult <eax !!= FALSE>, <Default C is blank>
  invoke FieldEquals, pTable, 1, FT_WNAME, offset FtWBlanks, 10
  TestResult <eax !!= FALSE>, <Default W is WIDE blank>
  invoke FieldEquals, pTable, 1, FT_BOOL, $OfsCStrA("F"), 1
  TestResult <eax !!= FALSE>, <Default L is F>
  invoke GetDW, pTable, 1, FT_INT
  TestResult <eax == 0>, <Default I is 0>
  invoke GetDW, pTable, 1, FT_STAMP
  TestResult <eax !!= 0 && eax !!= 0DEADBEEFh>, <Default timestamp is now>
  invoke GetDW, pTable, 1, FT_AUTO
  mov dAuto1, eax
  invoke GetDW, pTable, 2, FT_AUTO
  mov ecx, dAuto1
  inc ecx
  TestResult <eax == ecx>, <AutoInc increments per appended record>

  ;Raw round trip
  OCall pTable::DB_Table.DataPutAt, 1, FT_NAME,   offset FtName
  OCall pTable::DB_Table.DataPutAt, 1, FT_WNAME,  offset FtWName
  OCall pTable::DB_Table.DataPutAt, 1, FT_AMOUNT, offset FtAmount
  OCall pTable::DB_Table.DataPutAt, 1, FT_DATE,   offset FtDate
  OCall pTable::DB_Table.DataPutAt, 1, FT_BOOL,   offset FtBool
  OCall pTable::DB_Table.DataPutAt, 1, FT_INT,    offset FtInt
  OCall pTable::DB_Table.DataPutAt, 1, FT_REAL4,  offset FtReal4
  OCall pTable::DB_Table.DataPutAt, 1, FT_REAL8,  offset FtReal8
  OCall pTable::DB_Table.DataPutAt, 1, FT_REAL10, offset FtReal10
  OCall pTable::DB_Table.DataPutAt, 1, FT_STAMP,  offset FtStamp
  OCall pTable::DB_Table.DataPutAt, 1, FT_UTF8,   offset FtUtf8
  TestResult <eax == OBJ_OK>, <DataPutAt for all types>

  mov edi, 2                                            ;Pass 1 = in cache, pass 2 = after reopen
  .while edi != 0
    invoke FieldEquals, pTable, 1, FT_NAME, offset FtName, 10
    TestResult <eax !!= FALSE>, <C raw round trip>
    invoke FieldEquals, pTable, 1, FT_WNAME, offset FtWName, 10
    TestResult <eax !!= FALSE>, <W raw round trip>
    invoke FieldEquals, pTable, 1, FT_AMOUNT, offset FtAmount, 8
    TestResult <eax !!= FALSE>, <N raw round trip>
    invoke FieldEquals, pTable, 1, FT_DATE, offset FtDate, 8
    TestResult <eax !!= FALSE>, <D raw round trip>
    invoke FieldEquals, pTable, 1, FT_BOOL, offset FtBool, 1
    TestResult <eax !!= FALSE>, <L raw round trip>
    invoke FieldEquals, pTable, 1, FT_INT, offset FtInt, 4
    TestResult <eax !!= FALSE>, <I raw round trip>
    invoke FieldEquals, pTable, 1, FT_REAL4, offset FtReal4, 4
    TestResult <eax !!= FALSE>, <F raw round trip>
    invoke FieldEquals, pTable, 1, FT_REAL8, offset FtReal8, 8
    TestResult <eax !!= FALSE>, <O raw round trip>
    invoke FieldEquals, pTable, 1, FT_REAL10, offset FtReal10, 10
    TestResult <eax !!= FALSE>, <T raw round trip>
    invoke FieldEquals, pTable, 1, FT_STAMP, offset FtStamp, 8
    TestResult <eax !!= FALSE>, <Timestamp raw round trip>
    invoke FieldEquals, pTable, 1, FT_UTF8, offset FtUtf8, 10
    TestResult <eax !!= FALSE>, <UTF8 raw round trip>
    invoke GetDW, pTable, 2, FT_AUTO
    mov ecx, dAuto1
    inc ecx
    TestResult <eax == ecx>, <AutoInc value persisted>

    dec edi
    .break .if ZERO?
    OCall pTable::DB_Table.Close
    TestResult <eax == OBJ_OK>, <Close table with all field types>
    OCall pTable::DB_Table.Use, addr cDbf
    TestResult <eax == OBJ_OK>, <Reopen table with all field types>
    TestResult <[xbx].$Obj(DB_Table).Fields.dCount == 12>, <All 12 fields reloaded>
    invoke GetField, pTable, FT_AUTO
    TestResult <[xax].$Obj(DB_Field).Descriptor.bType == FDT_AUTOINC>, <Field type persisted>
    DbgText "--- after reopen ---"
  .endw

  ;String conversions (DataGetStr / DataPutStr) on record 2
  invoke FieldGetStr, pTable, 1, FT_STAMP, addr cStr
  invoke StrCompW, addr cStr, $OfsCStrW("2000/01/01 01:02:03.004")
  TestResult <eax == 0>, <DataGetStr timestamp>

  invoke FieldGetStr, pTable, 1, FT_NAME, addr cStr
  invoke StrCompW, addr cStr, $OfsCStrW("Hello")
  TestResult <eax == 0>, <DataGetStr C trims blanks>

  invoke FieldGetStr, pTable, 1, FT_DATE, addr cStr
  invoke StrCompW, addr cStr, $OfsCStrW("15.03.2024")
  TestResult <eax == 0>, <DataGetStr D uses the APP_SETUP format>

  invoke FieldGetStr, pTable, 1, FT_INT, addr cStr
  invoke StrCompW, addr cStr, $OfsCStrW("-12345")
  TestResult <eax == 0>, <DataGetStr I negative>

  invoke FieldGetStr, pTable, 1, FT_BOOL, addr cStr
  invoke StrCompW, addr cStr, $OfsCStrW("TRUE")
  TestResult <eax == 0>, <DataGetStr L>

  invoke FieldPutStr, pTable, 2, FT_NAME, $OfsCStr("Hi")
  invoke FieldEquals, pTable, 2, FT_NAME, $OfsCStrA("Hi        "), 10
  TestResult <eax !!= FALSE>, <DataPutStr C pads with blanks>

  invoke FieldPutStr, pTable, 2, FT_WNAME, $OfsCStr("Ab")
  invoke FieldGetStr, pTable, 2, FT_WNAME, addr cStr
  invoke StrCompW, addr cStr, $OfsCStrW("Ab")
  TestResult <eax == 0>, <DataPutStr and DataGetStr W>

  invoke FieldPutStr, pTable, 2, FT_AMOUNT, $OfsCStr("7.5")
  invoke FieldEquals, pTable, 2, FT_AMOUNT, $OfsCStrA("    7.50"), 8
  TestResult <eax !!= FALSE>, <DataPutStr N right aligned>

  invoke FieldPutStr, pTable, 2, FT_DATE, $OfsCStr("01.02.2023")
  invoke FieldEquals, pTable, 2, FT_DATE, $OfsCStrA("20230201"), 8
  TestResult <eax !!= FALSE>, <DataPutStr D converts to YYYYMMDD>

  invoke FieldPutStr, pTable, 2, FT_BOOL, $OfsCStr("yes")
  invoke FieldEquals, pTable, 2, FT_BOOL, $OfsCStrA("T"), 1
  TestResult <eax !!= FALSE>, <DataPutStr L yes>

  invoke FieldPutStr, pTable, 2, FT_INT, $OfsCStr("-42")
  invoke GetDW, pTable, 2, FT_INT
  TestResult <eax == -42>, <DataPutStr I negative>

  invoke GetField, pTable, FT_NAME
  OCall xax::DB_Field.GetStrSize
  TestResult <eax == 11*sizeof(CHR)>, <GetStrSize C 10>

  ;DataPutStr must mark the record as changed, otherwise the value is lost when the record is
  ;dropped from the cache or the table is closed.
  OCall pTable::DB_Table.Flush                          ;Record 2 is clean now
  invoke FieldPutStr, pTable, 2, FT_NAME, $OfsCStr("Persist")
  OCall pTable::DB_Table.Close
  OCall pTable::DB_Table.Use, addr cDbf
  invoke FieldEquals, pTable, 2, FT_NAME, $OfsCStrA("Persist   "), 10
  TestResult <eax !!= FALSE>, <DataPutStr marks the record dirty>

  Destroy pTable
  ret
TestFieldTypes endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestRecordOps
; Purpose:    Delete, Deleted? and the range checks of the record access methods.

TestRecordOps proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, pTable:POINTER, dValue:DWORD

  TestSection <DB_Table record operations>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Records.dbf")
  invoke CreateKeyTable, addr cDbf, FDT_SDWORD, 4, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create record test table>
    ret
  .endif

  xor ebx, ebx
  .while ebx < 3
    OCall pTable::DB_Table.AppendRecord
    inc ebx
    mov eax, ebx
    imul eax, 10
    invoke PutDW, pTable, ebx, 0, eax
  .endw

  OCall pTable::DB_Table.Delete, 2, TRUE
  TestResult <eax == OBJ_OK>, <Delete sets the mark>
  OCall pTable::DB_Table.Deleted?, 2
  TestResult <eax == OBJ_OK && ecx == TRUE>, <Deleted? reports a deleted record>
  OCall pTable::DB_Table.Deleted?, 1
  TestResult <eax == OBJ_OK && ecx == FALSE>, <Deleted? reports a live record>
  OCall pTable::DB_Table.Delete, 2, FALSE
  OCall pTable::DB_Table.Deleted?, 2
  TestResult <eax == OBJ_OK && ecx == FALSE>, <Delete FALSE removes the mark>

  ;Regression: range checks
  OCall pTable::DB_Table.Delete, 0, TRUE
  TestResult <eax !!= OBJ_OK>, <Delete RecNo 0 fails>
  OCall pTable::DB_Table.Delete, 4, TRUE
  TestResult <eax !!= OBJ_OK>, <Delete beyond the end fails>
  OCall pTable::DB_Table.Deleted?, 0
  TestResult <eax !!= OBJ_OK && ecx == FALSE>, <Deleted? RecNo 0 fails>
  OCall pTable::DB_Table.Deleted?, 4
  TestResult <eax !!= OBJ_OK && ecx == FALSE>, <Deleted? beyond the end fails>
  OCall pTable::DB_Table.DataGetFrom, 4, 0
  TestResult <eax !!= OBJ_OK && xcx == NULL>, <DataGetFrom beyond the end fails>
  OCall pTable::DB_Table.DataGetFrom, 0, 0
  TestResult <eax !!= OBJ_OK && xcx == NULL>, <DataGetFrom RecNo 0 fails>
  OCall pTable::DB_Table.DataGetFrom, 1, 1
  TestResult <eax == DB_FIELD_INDEX_ERROR && xcx == NULL>, <DataGetFrom wrong field fails>
  OCall pTable::DB_Table.DataPutAt, 1, 0, NULL
  TestResult <eax == DB_INVALID_POINTER>, <DataPutAt NULL data fails>
  mov dValue, 77
  OCall pTable::DB_Table.DataPutAt, 4, 0, addr dValue
  TestResult <eax !!= OBJ_OK>, <DataPutAt beyond the end fails>
  invoke GetDW, pTable, 3, 0
  TestResult <eax == 30>, <Data intact after failed calls>

  ;Deletion mark persists
  OCall pTable::DB_Table.Delete, 3, TRUE
  OCall pTable::DB_Table.Close
  OCall pTable::DB_Table.Use, addr cDbf
  OCall pTable::DB_Table.Deleted?, 3
  TestResult <eax == OBJ_OK && ecx == TRUE>, <Deletion mark persisted>
  OCall pTable::DB_Table.Close

  ;Closed table
  OCall pTable::DB_Table.Delete, 1, TRUE
  TestResult <eax == DB_FILE_CLOSED>, <Delete on a closed table fails>
  OCall pTable::DB_Table.DataGetFrom, 1, 0
  TestResult <eax == DB_FILE_CLOSED && xcx == NULL>, <DataGetFrom on a closed table fails>

  Destroy pTable
  ret
TestRecordOps endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestRecordCache
; Purpose:    Regression: AppendRecord and Get when the record cache is full and records must be
;             recycled. The cache capacity is reduced to 3 to force the recycling path.

TestRecordCache proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, pTable:POINTER

  TestSection <DB_RecordCache recycling>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Cache.dbf")
  invoke CreateKeyTable, addr cDbf, FDT_SDWORD, 4, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create cache test table>
    ret
  .endif
  mov xbx, xax
  mov [xbx].$Obj(DB_Table).Records.dMaxCapacity, 3

  xor esi, esi
  xor edi, edi                                          ;edi = errors
  .while esi < 20
    inc esi
    OCall pTable::DB_Table.AppendRecord
    .if eax != OBJ_OK || ecx != esi
      inc edi
    .endif
    mov eax, esi
    imul eax, 11
    invoke PutDW, pTable, esi, 0, eax
  .endw
  TestResult <edi == 0>, <AppendRecord RecNos with a full cache>
  TestResult <[xbx].$Obj(DB_Table).Records.dCount !<= 3>, <Cache does not grow beyond capacity>
  invoke NumRecs, pTable
  TestResult <eax == 20>, <Record count with a full cache>

  ;Random access through the recycling Get path
  xor edi, edi
  mov esi, 20
  .while esi != 0
    invoke GetDW, pTable, esi, 0
    mov ecx, esi
    imul ecx, 11
    .if eax != ecx
      inc edi
    .endif
    dec esi
  .endw
  TestResult <edi == 0>, <Values read back through cache recycling>

  OCall pTable::DB_Table.Close
  TestResult <eax == OBJ_OK>, <Close after cache recycling>
  OCall pTable::DB_Table.Use, addr cDbf
  xor edi, edi
  xor esi, esi
  .while esi < 20
    inc esi
    invoke GetDW, pTable, esi, 0
    mov ecx, esi
    imul ecx, 11
    .if eax != ecx
      inc edi
    .endif
  .endw
  TestResult <edi == 0>, <Values persisted after cache recycling>

  Destroy pTable
  ret
TestRecordCache endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestPack
; Purpose:    DB_Table.Pack with and without deleted records, cancel and file truncation.

TestPack proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, pTable:POINTER, Status:TaskStatus, dRecLen:DWORD, dHdrLen:DWORD

  TestSection <DB_Table.Pack>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Pack.dbf")
  invoke CreateKeyTable, addr cDbf, FDT_SDWORD, 4, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create pack test table>
    ret
  .endif
  mov xbx, xax

  xor esi, esi
  .while esi < 10
    inc esi
    OCall pTable::DB_Table.AppendRecord
    invoke PutDW, pTable, esi, 0, esi
  .endw

  ;Pack without deleted records
  OCall pTable::DB_Table.Pack, NULL
  TestResult <eax == OBJ_OK>, <Pack without deleted records>
  invoke NumRecs, pTable
  TestResult <eax == 10>, <Pack without deletions keeps all records>

  ;Cancel must leave the table untouched
  OCall pTable::DB_Table.Delete, 2, TRUE
  mov Status.dCurPrgCnt, 0
  mov Status.dFlags, TSF_THREAD_CANCEL
  OCall pTable::DB_Table.Pack, addr Status
  TestResult <eax == DB_CANCELED>, <Pack honours the cancel flag>
  invoke NumRecs, pTable
  TestResult <eax == 10>, <Canceled Pack keeps all records>

  ;Pack deleted records 2, 5 and 9
  OCall pTable::DB_Table.Delete, 5, TRUE
  OCall pTable::DB_Table.Delete, 9, TRUE
  mov Status.dCurPrgCnt, 0
  mov Status.dFlags, 0
  OCall pTable::DB_Table.Pack, addr Status
  TestResult <eax == OBJ_OK>, <Pack with 3 deleted records>
  TestResult <Status.dCurPrgCnt !!= 0>, <Pack reports progress>
  invoke NumRecs, pTable
  TestResult <eax == 7>, <Pack removes the deleted records>

  ;Expected values 1, 3, 4, 6, 7, 8, 10
  xor edi, edi
  invoke GetDW, pTable, 1, 0
  .if eax != 1
    inc edi
  .endif
  invoke GetDW, pTable, 2, 0
  .if eax != 3
    inc edi
  .endif
  invoke GetDW, pTable, 4, 0
  .if eax != 6
    inc edi
  .endif
  invoke GetDW, pTable, 6, 0
  .if eax != 8
    inc edi
  .endif
  invoke GetDW, pTable, 7, 0
  .if eax != 10
    inc edi
  .endif
  TestResult <edi == 0>, <Pack keeps the remaining records in order>
  xor edi, edi
  xor esi, esi
  .while esi < 7
    inc esi
    OCall pTable::DB_Table.Deleted?, esi
    .if ecx != FALSE
      inc edi
    .endif
  .endw
  TestResult <edi == 0>, <No deleted records left after Pack>

  movzx eax, [xbx].$Obj(DB_Table).Descriptor.wRecordLen
  mov dRecLen, eax
  movzx eax, [xbx].$Obj(DB_Table).Descriptor.wHeaderLen
  mov dHdrLen, eax
  OCall pTable::DB_Table.Close
  TestResult <eax == OBJ_OK>, <Close after Pack>
  invoke GetFileSize64, addr cDbf
  mov ecx, dRecLen
  imul ecx, 7
  add ecx, dHdrLen
  inc ecx
  TestResult <eax == ecx>, <File truncated after Pack>

  ;Pack all records
  OCall pTable::DB_Table.Use, addr cDbf
  xor esi, esi
  .while esi < 7
    inc esi
    OCall pTable::DB_Table.Delete, esi, TRUE
  .endw
  OCall pTable::DB_Table.Pack, NULL
  TestResult <eax == OBJ_OK>, <Pack with all records deleted>
  invoke NumRecs, pTable
  TestResult <eax == 0>, <Pack with all records deleted leaves 0 records>
  OCall pTable::DB_Table.AppendRecord
  TestResult <eax == OBJ_OK && ecx == 1>, <Append after packing everything>
  OCall pTable::DB_Table.Close

  OCall pTable::DB_Table.Pack, NULL
  TestResult <eax == DB_FILE_CLOSED>, <Pack on a closed table fails>

  Destroy pTable
  ret
TestPack endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestZap
; Purpose:    DB_Table.Zap empties the table and its indexes.

TestZap proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, cNdx[MAX_PATH]:CHR, pTable:POINTER, pIndex:POINTER

  TestSection <DB_Table.Zap>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Zap.dbf")
  invoke MakeTmpName, addr cNdx, $OfsCStrW("T_Zap.ndx")
  invoke CreateKeyTable, addr cDbf, FDT_SDWORD, 4, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create zap test table>
    ret
  .endif
  xor esi, esi
  .while esi < 10
    inc esi
    invoke AppendIndexed, pTable
    invoke PutDW, pTable, esi, 0, esi
  .endw
  invoke CreateIndex, pTable, 0, addr cNdx, TRUE
  mov pIndex, xax
  TestResult <xax !!= NULL>, <Index for Zap test>

  OCall pTable::DB_Table.Zap
  TestResult <eax == OBJ_OK>, <DB_Table.Zap>
  invoke NumRecs, pTable
  TestResult <eax == 0>, <Zap removes all records>
  .if pIndex != NULL
    OCall pIndex::DB_Index.SeekTop
    TestResult <eax == 0>, <Zap empties the index>
  .endif

  invoke AppendIndexed, pTable
  TestResult <eax == OBJ_OK && ecx == 1>, <Append after Zap starts at RecNo 1>
  invoke PutDW, pTable, 1, 0, 42
  .if pIndex != NULL
    OCall pIndex::DB_Index.SeekTop
    TestResult <eax == 1>, <Index works after Zap>
  .endif

  Destroy pTable
  ret
TestZap endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestIndexOrder
; Purpose:    Key ordering for each indexable type, built with Reindex and by automatic updates.

TestIndexOrder proc
  TestSection <DB_Index key ordering>

  invoke RunOrderTest, FDT_CHAR_ANSI, 10, 0, offset CharVals, 5, offset CharExp, FALSE
  TestResult <eax !!= FALSE>, <Order C via Reindex>
  invoke RunOrderTest, FDT_CHAR_ANSI, 10, 0, offset CharVals, 5, offset CharExp, TRUE
  TestResult <eax !!= FALSE>, <Order C via automatic updates>

  invoke RunOrderTest, FDT_CHAR_ANSI, 10, 0, offset HiAnsiVals, 3, offset HiAnsiExp, FALSE
  TestResult <eax !!= FALSE>, <Order C unsigned chars above 7Fh via Reindex>
  invoke RunOrderTest, FDT_CHAR_ANSI, 10, 0, offset HiAnsiVals, 3, offset HiAnsiExp, TRUE
  TestResult <eax !!= FALSE>, <Order C unsigned chars above 7Fh via automatic updates>

  invoke RunOrderTest, FDT_CHAR_WIDE, 10, 0, offset WideVals, 3, offset WideExp, FALSE
  TestResult <eax !!= FALSE>, <Order W via Reindex>
  invoke RunOrderTest, FDT_CHAR_WIDE, 10, 0, offset WideVals, 3, offset WideExp, TRUE
  TestResult <eax !!= FALSE>, <Order W via automatic updates>

  invoke RunOrderTest, FDT_SDWORD, 4, 0, offset IntVals, 6, offset IntExp, FALSE
  TestResult <eax !!= FALSE>, <Order I signed via Reindex>
  invoke RunOrderTest, FDT_SDWORD, 4, 0, offset IntVals, 6, offset IntExp, TRUE
  TestResult <eax !!= FALSE>, <Order I signed via automatic updates>

  invoke RunOrderTest, FDT_DATE, 8, 0, offset DateVals, 4, offset DateExp, FALSE
  TestResult <eax !!= FALSE>, <Order D via Reindex>
  invoke RunOrderTest, FDT_DATE, 8, 0, offset DateVals, 4, offset DateExp, TRUE
  TestResult <eax !!= FALSE>, <Order D via automatic updates>

  invoke RunOrderTest, FDT_TIMESTAMP, 8, 0, offset TsVals, 4, offset TsExp, FALSE
  TestResult <eax !!= FALSE>, <Order timestamp date before time via Reindex>
  invoke RunOrderTest, FDT_TIMESTAMP, 8, 0, offset TsVals, 4, offset TsExp, TRUE
  TestResult <eax !!= FALSE>, <Order timestamp date before time via automatic updates>

  invoke RunOrderTest, FDT_REAL8, 8, 0, offset Real8Vals, 5, offset Real8Exp, FALSE
  TestResult <eax !!= FALSE>, <Order O REAL8 via Reindex>
  invoke RunOrderTest, FDT_REAL8, 8, 0, offset Real8Vals, 5, offset Real8Exp, TRUE
  TestResult <eax !!= FALSE>, <Order O REAL8 via automatic updates>

  invoke RunOrderTest, FDT_NUMERIC, 8, 2, offset NumVals, 4, offset NumExp, FALSE
  TestResult <eax !!= FALSE>, <Order N positive via Reindex>
  invoke RunOrderTest, FDT_NUMERIC, 8, 2, offset NumVals, 4, offset NumExp, TRUE
  TestResult <eax !!= FALSE>, <Order N positive via automatic updates>
  invoke RunOrderTest, FDT_NUMERIC, 8, 2, offset NumNegVals, 5, offset NumNegExp, FALSE
  TestResult <eax !!= FALSE>, <Order N negative via Reindex>
  invoke RunOrderTest, FDT_NUMERIC, 8, 2, offset NumNegVals, 5, offset NumNegExp, TRUE
  TestResult <eax !!= FALSE>, <Order N negative via automatic updates>
  ret
TestIndexOrder endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestIndexSeek
; Purpose:    Seek, SeekTop, SeekBottom, Skip, duplicates and the empty index.

TestIndexSeek proc uses xbx xdi xsi r12
  local cDbf[MAX_PATH]:CHR, cNdx[MAX_PATH]:CHR, pTable:POINTER, pIndex:POINTER
  local bKey[16]:BYTE, dSum:DWORD

  TestSection <DB_Index seek and skip>

  ;Empty index (regression: SeekTop/SeekBottom read the header as a node)
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Seek.dbf")
  invoke MakeTmpName, addr cNdx, $OfsCStrW("T_Seek.ndx")
  invoke CreateKeyTable, addr cDbf, FDT_CHAR_ANSI, 10, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create seek test table>
    ret
  .endif
  invoke CreateIndex, pTable, 0, addr cNdx, FALSE
  mov pIndex, xax
  .if xax == NULL
    TestResult <FALSE>, <Create seek test index>
    Destroy pTable
    ret
  .endif
  OCall pIndex::DB_Index.SeekTop
  TestResult <eax == 0>, <SeekTop on an empty index returns 0>
  OCall pIndex::DB_Index.SeekBottom
  TestResult <eax == 0>, <SeekBottom on an empty index returns 0>
  invoke PadA, addr bKey, $OfsCStrA("alpha"), 10
  OCall pIndex::DB_Index.Seek, addr bKey
  TestResult <eax == 0>, <Seek on an empty index returns 0>

  ;Fill: delta alpha charlie bravo echo dup dup dup (automatic index updates)
  invoke AppendIndexed, pTable
  invoke PutStrA, pTable, 1, 0, $OfsCStrA("delta"), 10
  invoke AppendIndexed, pTable
  invoke PutStrA, pTable, 2, 0, $OfsCStrA("alpha"), 10
  invoke AppendIndexed, pTable
  invoke PutStrA, pTable, 3, 0, $OfsCStrA("charlie"), 10
  invoke AppendIndexed, pTable
  invoke PutStrA, pTable, 4, 0, $OfsCStrA("bravo"), 10
  invoke AppendIndexed, pTable
  invoke PutStrA, pTable, 5, 0, $OfsCStrA("echo"), 10
  invoke AppendIndexed, pTable
  invoke PutStrA, pTable, 6, 0, $OfsCStrA("dup"), 10
  invoke AppendIndexed, pTable
  invoke PutStrA, pTable, 7, 0, $OfsCStrA("dup"), 10
  invoke AppendIndexed, pTable
  invoke PutStrA, pTable, 8, 0, $OfsCStrA("dup"), 10

  OCall pIndex::DB_Index.SeekTop
  TestResult <eax == 2>, <SeekTop returns the smallest key>
  OCall pIndex::DB_Index.AtTop?
  TestResult <eax == OBJ_OK && ecx !!= FALSE>, <AtTop after SeekTop>
  OCall pIndex::DB_Index.Skip, -1
  TestResult <eax == 0>, <Skip -1 at the top returns 0>

  OCall pIndex::DB_Index.SeekBottom
  TestResult <eax == 5>, <SeekBottom returns the largest key>
  OCall pIndex::DB_Index.AtBottom?
  TestResult <eax == OBJ_OK && ecx !!= FALSE>, <AtBottom after SeekBottom>
  OCall pIndex::DB_Index.Skip, 1
  TestResult <eax == 0>, <Skip +1 at the bottom returns 0>

  invoke PadA, addr bKey, $OfsCStrA("charlie"), 10
  OCall pIndex::DB_Index.Seek, addr bKey
  TestResult <eax == 3>, <Seek existing key>
  OCall pIndex::DB_Index.Skip, 1
  TestResult <eax == 1>, <Skip +1 after Seek>
  OCall pIndex::DB_Index.Skip, -2
  TestResult <eax == 4>, <Skip -2 after Seek>

  invoke PadA, addr bKey, $OfsCStrA("carrot"), 10
  OCall pIndex::DB_Index.Seek, addr bKey
  TestResult <eax == 0>, <Seek missing key between keys returns 0>
  invoke PadA, addr bKey, $OfsCStrA("aaa"), 10
  OCall pIndex::DB_Index.Seek, addr bKey
  TestResult <eax == 0>, <Seek key below all keys returns 0>
  invoke PadA, addr bKey, $OfsCStrA("zzz"), 10
  OCall pIndex::DB_Index.Seek, addr bKey
  TestResult <eax == 0>, <Seek key above all keys returns 0>

  ;Duplicates
  invoke PadA, addr bKey, $OfsCStrA("dup"), 10
  OCall pIndex::DB_Index.Seek, addr bKey
  mov dSum, eax
  mov ebx, eax
  OCall pIndex::DB_Index.Skip, 1
  add dSum, eax
  mov edi, eax
  OCall pIndex::DB_Index.Skip, 1
  add dSum, eax
  mov esi, eax
  xor r12d, r12d                                        ;r12d = errors
  .if ebx < 6 || ebx > 8 || edi < 6 || edi > 8 || esi < 6 || esi > 8
    inc r12d
  .endif
  .if ebx == edi || ebx == esi || edi == esi
    inc r12d
  .endif
  TestResult <r12d == 0 && dSum == 6 + 7 + 8>, <Seek and Skip visit all duplicates>
  OCall pIndex::DB_Index.Skip, 1
  TestResult <eax == 5>, <Skip after the duplicates>

  invoke PadA, addr bKey, $OfsCStrA("dup"), 10
  OCall pIndex::DB_Index.SeekKeyRecNo, addr bKey, 7
  TestResult <eax == 7>, <SeekKeyRecNo finds a specific duplicate>
  OCall pIndex::DB_Index.SeekRecNo, 3
  TestResult <eax == 3>, <SeekRecNo>

  ;Key change through DataPutAt (regression: index update corrupted the heap)
  invoke PutStrA, pTable, 3, 0, $OfsCStrA("zulu"), 10
  invoke PadA, addr bKey, $OfsCStrA("charlie"), 10
  OCall pIndex::DB_Index.Seek, addr bKey
  TestResult <eax == 0>, <Old key removed after DataPutAt>
  invoke PadA, addr bKey, $OfsCStrA("zulu"), 10
  OCall pIndex::DB_Index.Seek, addr bKey
  TestResult <eax == 3>, <New key inserted after DataPutAt>
  OCall pIndex::DB_Index.SeekBottom
  TestResult <eax == 3>, <SeekBottom follows the changed key>
  invoke VerifyIndex, pTable, pIndex, 0
  TestResult <eax == 8 && ecx == 0>, <Index consistent after key change>

  Destroy pTable
  ret
TestIndexSeek endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestIndexStress
; Purpose:    Larger data sets to force block splits and merges.

TestIndexStress proc uses xbx xdi xsi r12
  local cDbf[MAX_PATH]:CHR, cNdx[MAX_PATH]:CHR, pTable:POINTER, pIndex:POINTER
  local bKey[32]:BYTE, dValue:DWORD, pField:POINTER

STRESS_RECS   equ 3000
STRESS_UPD    equ 800
STRESS_CHARS  equ 1500

  TestSection <DB_Index stress>
  mov dRandSeed, 1234567h

  ;1. Signed integers, bulk built
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Stress.dbf")
  invoke MakeTmpName, addr cNdx, $OfsCStrW("T_Stress.ndx")
  invoke CreateKeyTable, addr cDbf, FDT_SDWORD, 4, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create stress table>
    ret
  .endif
  xor esi, esi
  .while esi < STRESS_RECS
    inc esi
    OCall pTable::DB_Table.AppendRecord
    invoke TestRand
    xor edx, edx
    mov ecx, 200000
    div ecx
    sub edx, 100000                                     ;Value in [-100000..99999]
    mov dValue, edx
    invoke PutDW, pTable, esi, 0, dValue
  .endw
  invoke CreateIndex, pTable, 0, addr cNdx, TRUE
  mov pIndex, xax
  .if xax == NULL
    TestResult <FALSE>, <Reindex stress table>
    Destroy pTable
    ret
  .endif
  invoke VerifyIndex, pTable, pIndex, 0
  TestResult <eax == STRESS_RECS && ecx == 0>, <Reindex of 3000 signed keys is ordered and complete>
  invoke CountBackward, pIndex, STRESS_RECS + 10
  TestResult <eax == STRESS_RECS>, <Backward walk visits 3000 keys>

  ;2. Random updates (DeleteKey + InsertKey through DataPutAt)
  xor edi, edi
  .while edi < STRESS_UPD
    invoke TestRand
    xor edx, edx
    mov ecx, STRESS_RECS
    div ecx
    lea ebx, [edx + 1]                                  ;ebx = RecNo
    invoke TestRand
    xor edx, edx
    mov ecx, 200000
    div ecx
    sub edx, 100000
    mov dValue, edx
    OCall pTable::DB_Table.DataPutAt, ebx, 0, addr dValue
    inc edi
  .endw
  invoke VerifyIndex, pTable, pIndex, 0
  TestResult <eax == STRESS_RECS && ecx == 0>, <Index consistent after 800 updates>
  invoke CountBackward, pIndex, STRESS_RECS + 10
  TestResult <eax == STRESS_RECS>, <Backward walk after 800 updates>

  ;The last updated record can be found with its new key
  OCall pIndex::DB_Index.SeekKeyRecNo, addr dValue, ebx
  TestResult <eax == ebx>, <SeekKeyRecNo finds the last updated record>

  ;3. Persist and reopen with IndexedOn
  Destroy pTable
  invoke NewTableObj
  mov pTable, xax
  OCall pTable::DB_Table.Use, addr cDbf
  OCall pTable::DB_Table.IndexedOn, addr cNdx
  mov pIndex, xcx
  mov ebx, eax                                          ;Keep the error code for the diagnostic
  TestResult <eax == OBJ_OK && xcx !!= NULL>, <IndexedOn reopens the stress index>
  .if pIndex == NULL
    DbgHex ebx, "IndexedOn error code"
    invoke GetFileSize64, addr cNdx
    DbgDec eax, "Index file size (-1 = can not be opened)"
  .endif
  .if pIndex != NULL
    invoke VerifyIndex, pTable, pIndex, 0
    TestResult <eax == STRESS_RECS && ecx == 0>, <Reopened stress index is consistent>
  .endif
  Destroy pTable

  ;4. Character keys inserted one by one (automatic updates, many splits)
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_StressC.dbf")
  invoke MakeTmpName, addr cNdx, $OfsCStrW("T_StressC.ndx")
  invoke CreateKeyTable, addr cDbf, FDT_CHAR_ANSI, 20, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create char stress table>
    ret
  .endif
  invoke CreateIndex, pTable, 0, addr cNdx, FALSE
  mov pIndex, xax
  .if xax == NULL
    TestResult <FALSE>, <Create char stress index>
    Destroy pTable
    ret
  .endif
  invoke GetField, pTable, 0
  mov pField, xax
  xor esi, esi
  .while esi < STRESS_CHARS
    inc esi
    OCall pTable::DB_Table.AppendRecord
    ;Random 8 letter word, blank padded to 20
    lea xdi, bKey
    mov ecx, 20
    mov al, " "
    rep stosb
    xor r12d, r12d
    .while r12d < 8
      invoke TestRand
      xor edx, edx
      mov ecx, 26
      div ecx
      add dl, "a"
      mov [bKey + r12], dl
      inc r12d
    .endw
    ;Write the key with the index detached, then insert it explicitly. A new record was never
    ;added to the index, so DataPutAt would search for its blank key first (assertion noise).
    mov xcx, pField
    mov [xcx].$Obj(DB_Field).pIndex, NULL
    OCall pTable::DB_Table.DataPutAt, esi, 0, addr bKey
    mov xcx, pField
    m2m [xcx].$Obj(DB_Field).pIndex, pIndex, xax
    OCall pIndex::DB_Index.InsertKey, addr bKey, esi
  .endw
  ;Some updates through DataPutAt (DeleteKey + InsertKey)
  xor esi, esi
  .while esi < 200
    inc esi
    mov ebx, esi
    imul ebx, 7                                         ;RecNos 7, 14, ..., 1400
    invoke PutStrA, pTable, ebx, 0, $OfsCStrA("mmmmupdate"), 20
  .endw
  .if pIndex != NULL
    invoke VerifyIndex, pTable, pIndex, 0
    TestResult <eax == STRESS_CHARS && ecx == 0>, <1500 char keys inserted one by one are ordered>
    invoke CountBackward, pIndex, STRESS_CHARS + 10
    TestResult <eax == STRESS_CHARS>, <Backward walk over 1500 char keys>
  .endif
  Destroy pTable
  ret
TestIndexStress endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestIndexReopen
; Purpose:    DB_Table.IndexedOn: reopen, key test mode and mismatch checks.

TestIndexReopen proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, cNdx[MAX_PATH]:CHR, cDbf2[MAX_PATH]:CHR, cMissing[MAX_PATH]:CHR
  local pTable:POINTER, pIndex:POINTER, dOrder[MAX_ORDER]:DWORD

  TestSection <DB_Table.IndexedOn>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Reopen.dbf")
  invoke MakeTmpName, addr cNdx, $OfsCStrW("T_Reopen.ndx")
  invoke MakeTmpName, addr cDbf2, $OfsCStrW("T_Mismatch.dbf")
  invoke MakeTmpName, addr cMissing, $OfsCStrW("T_Missing.ndx")

  invoke CreateKeyTable, addr cDbf, FDT_SDWORD, 4, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create reopen test table>
    ret
  .endif
  xor esi, esi
  lea xdi, IntVals
  .while esi < 6
    inc esi
    OCall pTable::DB_Table.AppendRecord
    invoke PutDW, pTable, esi, 0, DWORD ptr [xdi]
    add xdi, sizeof(DWORD)
  .endw
  invoke CreateIndex, pTable, 0, addr cNdx, TRUE
  TestResult <xax !!= NULL>, <Create index for reopen>
  Destroy pTable                                        ;Closes table and index

  invoke NewTableObj
  mov pTable, xax
  OCall pTable::DB_Table.Use, addr cDbf
  OCall pTable::DB_Table.IndexedOn, addr cNdx
  mov pIndex, xcx
  mov ebx, eax                                          ;Keep the error code for the diagnostic
  TestResult <eax == OBJ_OK && xcx !!= NULL>, <IndexedOn existing index>
  .if pIndex == NULL
    DbgHex ebx, "IndexedOn error code"
    invoke GetFileSize64, addr cNdx
    DbgDec eax, "Index file size (-1 = can not be opened)"
  .endif
  .if pIndex != NULL
    mov xcx, pIndex
    TestResult <[xcx].$Obj(DB_Index).dKeyTestMode == KTM_BIN>, <IndexedOn sets the key test mode of the field>
    invoke GetField, pTable, 0
    mov xcx, pIndex
    TestResult <[xax].$Obj(DB_Field).pIndex == xcx>, <IndexedOn links the index to the field>
    invoke CollectOrder, pIndex, addr dOrder, MAX_ORDER
    mov ebx, eax
    invoke MemComp, addr dOrder, offset IntExp, 6*sizeof(DWORD)
    TestResult <ebx == 6 && eax == 0>, <Reopened signed index keeps the order>

    ;Automatic update after reopen
    invoke PutDW, pTable, 3, 0, -1000                   ;Record 3 becomes the smallest key
    OCall pIndex::DB_Index.SeekTop
    TestResult <eax == 3>, <Automatic update after IndexedOn>
  .endif

  OCall pTable::DB_Table.IndexedOn, addr cMissing
  TestResult <eax !!= OBJ_OK && xcx == NULL>, <IndexedOn missing file fails>
  Destroy pTable

  ;Index built for an I field opened on a C field with the same name
  invoke CreateKeyTable, addr cDbf2, FDT_CHAR_ANSI, 10, 0
  mov pTable, xax
  .if xax != NULL
    OCall pTable::DB_Table.IndexedOn, addr cNdx
    TestResult <eax == DB_FIELD_ERROR && xcx == NULL>, <IndexedOn rejects a field type mismatch>
    Destroy pTable
  .endif
  ret
TestIndexReopen endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestPackWithIndex
; Purpose:    Pack followed by Reindex keeps the index consistent.
; Note:       Pack only rebuilds indexes itself when bNdxOnDemand != FALSE (see the review notes).
;             With automatic updates the caller has to reindex, like the example application does.

TestPackWithIndex proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, cNdx[MAX_PATH]:CHR, pTable:POINTER, pIndex:POINTER

  TestSection <Pack with index>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_PackNdx.dbf")
  invoke MakeTmpName, addr cNdx, $OfsCStrW("T_PackNdx.ndx")
  invoke CreateKeyTable, addr cDbf, FDT_SDWORD, 4, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create pack index table>
    ret
  .endif
  xor esi, esi
  .while esi < 50
    inc esi
    OCall pTable::DB_Table.AppendRecord
    mov eax, 100
    sub eax, esi
    invoke PutDW, pTable, esi, 0, eax
  .endw
  invoke CreateIndex, pTable, 0, addr cNdx, TRUE
  mov pIndex, xax
  .if xax == NULL
    TestResult <FALSE>, <Create pack index>
    Destroy pTable
    ret
  .endif
  xor esi, esi
  .while esi < 48
    add esi, 3                                          ;Delete 3, 6, ..., 48
    OCall pTable::DB_Table.Delete, esi, TRUE
  .endw
  OCall pTable::DB_Table.Pack, NULL
  TestResult <eax == OBJ_OK>, <Pack table with index>
  OCall pIndex::DB_Index.Reindex, NULL
  TestResult <eax == OBJ_OK>, <Reindex after Pack>
  invoke NumRecs, pTable
  mov ebx, eax
  invoke VerifyIndex, pTable, pIndex, 0
  TestResult <eax == ebx && ecx == 0>, <Index consistent after Pack and Reindex>
  OCall pIndex::DB_Index.SeekTop
  mov ecx, ebx
  TestResult <eax == ecx>, <Smallest key is the last record after Pack>
  Destroy pTable
  ret
TestPackWithIndex endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestMemo
; Purpose:    DB_Memo: Put, GetFrom, DeleteAt, block reuse, corruption checks, Zap and reopen.

TestMemo proc uses xbx xdi xsi
  local cMemo[MAX_PATH]:CHR, cOther[MAX_PATH]:CHR, pMemo:POINTER, pBuffer:POINTER
  local dSize:DWORD, dBlock1:DWORD, dBlock2:DWORD, dSaved:DWORD, bData[600]:BYTE
  local pData100:POINTER

  TestSection <DB_Memo>
  invoke MakeTmpName, addr cMemo, $OfsCStrW("T_Memo.dbt")
  invoke MakeTmpName, addr cOther, $OfsCStrW("T_NotAMemo.dbt")

  ;Test pattern
  xor ecx, ecx
  .while ecx < 600
    lea eax, [ecx*8 + ecx]
    add eax, 3
    mov [bData + xcx], al
    inc ecx
  .endw

  lea xax, bData
  add xax, 100
  mov pData100, xax                                     ;-> second test pattern

  New DB_Memo
  mov pMemo, xax
  mov xbx, xax
  OCall pMemo::DB_Memo.Init, NULL
  OCall pMemo::DB_Memo.New, addr cMemo, 64, TRUE        ;56 payload bytes per block
  TestResult <eax == OBJ_OK>, <DB_Memo.New>

  OCall pMemo::DB_Memo.Put, addr bData, 0
  TestResult <eax !!= OBJ_OK && ecx == 0>, <Put with size 0 fails>
  OCall pMemo::DB_Memo.Put, NULL, 10
  TestResult <eax !!= OBJ_OK && ecx == 0>, <Put with NULL data fails>
  OCall pMemo::DB_Memo.GetFrom, 0
  TestResult <eax !!= OBJ_OK && xcx == NULL>, <GetFrom block 0 fails>

  ;Single block
  OCall pMemo::DB_Memo.Put, addr bData, 10
  mov dBlock1, ecx
  TestResult <eax == OBJ_OK && ecx == 1>, <Put 10 bytes into block 1>
  OCall pMemo::DB_Memo.GetFrom, dBlock1
  mov pBuffer, xcx
  mov dSize, edx
  .if eax == OBJ_OK && xcx != NULL
    invoke MemComp, pBuffer, addr bData, 10
    mov edi, eax
    MemFree pBuffer
    TestResult <edi == 0 && dSize == 10>, <GetFrom single block>
  .else
    TestResult <FALSE>, <GetFrom single block>
  .endif

  ;Chain of 6 blocks (regression: block linking)
  OCall pMemo::DB_Memo.Put, addr bData, 300
  mov dBlock2, ecx
  TestResult <eax == OBJ_OK && ecx == 2>, <Put 300 bytes starts at block 2>
  TestResult <[xbx].$Obj(DB_Memo).Descriptor.dLastBlockNo == 7>, <300 bytes use 6 blocks>
  OCall pMemo::DB_Memo.GetFrom, dBlock2
  mov pBuffer, xcx
  mov dSize, edx
  .if eax == OBJ_OK && xcx != NULL
    invoke MemComp, pBuffer, addr bData, 300
    mov edi, eax
    MemFree pBuffer
    TestResult <edi == 0 && dSize == 300>, <GetFrom block chain>
  .else
    TestResult <FALSE>, <GetFrom block chain>
  .endif

  ;Free and reuse
  OCall pMemo::DB_Memo.DeleteAt, dBlock2
  TestResult <eax == OBJ_OK>, <DeleteAt block chain>
  mov eax, dBlock2
  TestResult <[xbx].$Obj(DB_Memo).Descriptor.dNextAvailBlockNo == eax>, <Deleted chain goes to the free list>
  OCall pMemo::DB_Memo.Put, pData100, 300
  mov dBlock2, ecx
  TestResult <eax == OBJ_OK && ecx == 2>, <Put reuses freed blocks>
  TestResult <[xbx].$Obj(DB_Memo).Descriptor.dLastBlockNo == 7>, <Reuse does not grow the file>
  OCall pMemo::DB_Memo.GetFrom, dBlock2
  mov pBuffer, xcx
  mov dSize, edx
  .if eax == OBJ_OK && xcx != NULL
    invoke MemComp, pBuffer, pData100, 300
    mov edi, eax
    MemFree pBuffer
    TestResult <edi == 0 && dSize == 300>, <GetFrom reused blocks>
  .else
    TestResult <FALSE>, <GetFrom reused blocks>
  .endif

  ;Regression: corrupt chains must not hang or over-read
  OCall [xbx].$Obj(DB_Memo).Blocks::DB_MemoBlockCache.Get, dBlock2
  .if eax == OBJ_OK
    mov eax, [xcx].$Obj(DB_MemoBlock).Buffer.dNextBlockNo
    mov dSaved, eax
    m2m [xcx].$Obj(DB_MemoBlock).Buffer.dNextBlockNo, dBlock2, eax   ;Cycle
    OCall pMemo::DB_Memo.GetFrom, dBlock2
    TestResult <eax !!= OBJ_OK && xcx == NULL>, <GetFrom detects a block cycle>
    OCall [xbx].$Obj(DB_Memo).Blocks::DB_MemoBlockCache.Get, dBlock2
    m2m [xcx].$Obj(DB_MemoBlock).Buffer.dNextBlockNo, dSaved, eax    ;Repair

    OCall [xbx].$Obj(DB_Memo).Blocks::DB_MemoBlockCache.Get, dBlock2
    mov eax, [xcx].$Obj(DB_MemoBlock).Buffer.dUsed
    mov dSaved, eax
    mov [xcx].$Obj(DB_MemoBlock).Buffer.dUsed, 10000
    OCall pMemo::DB_Memo.GetFrom, dBlock2
    TestResult <eax !!= OBJ_OK && xcx == NULL>, <GetFrom detects an invalid block size>
    OCall [xbx].$Obj(DB_Memo).Blocks::DB_MemoBlockCache.Get, dBlock2
    m2m [xcx].$Obj(DB_MemoBlock).Buffer.dUsed, dSaved, eax           ;Repair
  .else
    TestResult <FALSE>, <Access memo block cache>
  .endif

  ;Close and reopen
  OCall pMemo::DB_Memo.Close
  TestResult <eax == OBJ_OK>, <DB_Memo.Close>
  OCall pMemo::DB_Memo.Use, addr cMemo
  TestResult <eax == OBJ_OK>, <DB_Memo.Use returns OBJ_OK>
  TestResult <[xbx].$Obj(DB_Memo).Descriptor.dLastBlockNo == 7>, <Memo header persisted>
  OCall pMemo::DB_Memo.GetFrom, dBlock1
  mov pBuffer, xcx
  mov dSize, edx
  .if eax == OBJ_OK && xcx != NULL
    invoke MemComp, pBuffer, addr bData, 10
    mov edi, eax
    MemFree pBuffer
    TestResult <edi == 0 && dSize == 10>, <Memo data persisted>
  .else
    TestResult <FALSE>, <Memo data persisted>
  .endif
  OCall pMemo::DB_Memo.GetFrom, dBlock2
  mov pBuffer, xcx
  mov dSize, edx
  .if eax == OBJ_OK && xcx != NULL
    invoke MemComp, pBuffer, pData100, 300
    mov edi, eax
    MemFree pBuffer
    TestResult <edi == 0 && dSize == 300>, <Memo chain persisted>
  .else
    TestResult <FALSE>, <Memo chain persisted>
  .endif

  ;Zap (regression: Zap left dLastBlockNo and used block 1 as free)
  OCall pMemo::DB_Memo.Zap
  TestResult <eax == OBJ_OK>, <DB_Memo.Zap>
  TestResult <[xbx].$Obj(DB_Memo).Descriptor.dLastBlockNo == 0>, <Zap resets dLastBlockNo>
  TestResult <[xbx].$Obj(DB_Memo).Descriptor.dNextAvailBlockNo == 0>, <Zap clears the free list>
  OCall pMemo::DB_Memo.Put, addr bData, 20
  TestResult <eax == OBJ_OK && ecx == 1>, <Put after Zap starts at block 1>
  OCall pMemo::DB_Memo.Close

  ;A file that is not a memo file
  invoke WriteFileBytes, addr cOther, addr bData, 64
  OCall pMemo::DB_Memo.Use, addr cOther
  TestResult <eax == DB_FILE_ERROR>, <Use rejects a file without OMEM signature>
  TestResult <[xbx].$Obj(DB_Memo).hFile == INVALID_HANDLE_VALUE>, <Rejected memo file is closed>

  Destroy pMemo
  ret
TestMemo endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestMemoTable
; Purpose:    Regression: DB_Table.Use opens the memo file of a table (bFileID bit 7) and builds
;             the memo file name correctly in WIDE builds and with dots in the path.

TestMemoTableFile proc uses xbx xdi xsi pDbf:POINTER, pDbt:POINTER
  local pTable:POINTER, dBlock:DWORD, pBuffer:POINTER, dSize:DWORD, dResult:DWORD

  mov dResult, FALSE
  invoke NewTableObj
  mov pTable, xax
  mov xbx, xax
  OCall pTable::DB_Table.New, pDbf, TRUE
  OCall pTable::DB_Table.AppendField, $OfsCStrA("NAME"), FDT_CHAR_ANSI, 10, 0
  or [xbx].$Obj(DB_Table).Descriptor.bFileID, 80h       ;Table has a memo file
  OCall [xbx].$Obj(DB_Table).Memo::DB_Memo.New, pDbt, 128, TRUE
  .if eax == OBJ_OK
    OCall [xbx].$Obj(DB_Table).Memo::DB_Memo.Put, $OfsCStrA("Memo text"), 9
    mov dBlock, ecx
    OCall pTable::DB_Table.AppendRecord
    invoke PutStrA, pTable, 1, 0, $OfsCStrA("rec1"), 10
    OCall pTable::DB_Table.Close                        ;Closes the memo file too
    .if eax == OBJ_OK && [xbx].$Obj(DB_Table).Memo.hFile == INVALID_HANDLE_VALUE
      OCall pTable::DB_Table.Use, pDbf
      .if eax == OBJ_OK && [xbx].$Obj(DB_Table).Memo.hFile != INVALID_HANDLE_VALUE
        OCall [xbx].$Obj(DB_Table).Memo::DB_Memo.GetFrom, dBlock
        .if eax == OBJ_OK && xcx != NULL
          mov pBuffer, xcx
          mov dSize, edx
          invoke MemComp, pBuffer, $OfsCStrA("Memo text"), 9
          .if eax == 0 && dSize == 9
            mov dResult, TRUE
          .endif
          MemFree pBuffer
        .endif
      .endif
    .endif
  .endif
  Destroy pTable
  mov eax, dResult
  ret
TestMemoTableFile endp

TestMemoTable proc
  local cDbf[MAX_PATH]:CHR, cDbt[MAX_PATH]:CHR

  TestSection <DB_Table with memo file>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_MemoTbl.dbf")
  invoke MakeTmpName, addr cDbt, $OfsCStrW("T_MemoTbl.dbt")
  invoke TestMemoTableFile, addr cDbf, addr cDbt
  TestResult <eax !!= FALSE>, <Use opens the memo file of T_MemoTbl.dbf>

  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_MemoNoExt")
  invoke MakeTmpName, addr cDbt, $OfsCStrW("T_MemoNoExt.dbt")
  invoke TestMemoTableFile, addr cDbf, addr cDbt
  TestResult <eax !!= FALSE>, <Use opens the memo file of a table without extension>
  ret
TestMemoTable endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TestQuery
; Purpose:    DB_Query: Start with and without index, InsertAt, DeleteAt, iteration methods.

TestQuery proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, cNdx[MAX_PATH]:CHR, pTable:POINTER, pQuery:POINTER

  TestSection <DB_Query>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Query.dbf")
  invoke MakeTmpName, addr cNdx, $OfsCStrW("T_Query.ndx")
  invoke CreateKeyTable, addr cDbf, FDT_SDWORD, 4, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create query table>
    ret
  .endif
  ;Values 20, 19, ..., 1 so that the index order is the reverse of the RecNo order
  xor esi, esi
  .while esi < 20
    inc esi
    OCall pTable::DB_Table.AppendRecord
    mov eax, 21
    sub eax, esi
    invoke PutDW, pTable, esi, 0, eax
  .endw

  New DB_Query
  mov pQuery, xax
  OCall pQuery::DB_Query.Init, NULL, pTable

  ;Without index: RecNo order
  OCall pQuery::DB_Query.Start, 0, offset QryFilterEven
  TestResult <eax == 10>, <Query without index finds 10 even values>
  OCall pQuery::DB_Query.RecNoAt, 0
  TestResult <eax == 1>, <First match in RecNo order>
  OCall pQuery::DB_Query.RecNoAt, 9
  TestResult <eax == 19>, <Last match in RecNo order>
  OCall pQuery::DB_Query.RecNoAt, 10
  TestResult <eax == 0>, <RecNoAt out of range returns 0>

  mov dCollectCount, 0
  OCall pQuery::DB_Query.ForEach, offset QryCollect, 0
  TestResult <dCollectCount == 10 && dCollected == 1>, <ForEach visits all results>
  mov dCollectCount, 0
  OCall pQuery::DB_Query.ForEachRev, offset QryCollect, 0
  TestResult <dCollectCount == 10 && dCollected == 19 && dCollected[9*4] == 1>, <ForEachRev visits in reverse order>

  OCall pQuery::DB_Query.FirstThat, offset QryGreaterThan, 6
  TestResult <eax == 7>, <FirstThat>
  OCall pQuery::DB_Query.LastThat, offset QryGreaterThan, 6
  TestResult <eax == 19>, <LastThat>

  ;Regression: InsertAt wrote to a wild address
  OCall pQuery::DB_Query.InsertAt, 0, 99
  TestResult <eax == TRUE>, <InsertAt index 0>
  OCall pQuery::DB_Query.GetCount
  TestResult <eax == 11>, <Count after InsertAt>
  OCall pQuery::DB_Query.RecNoAt, 0
  mov ebx, eax
  OCall pQuery::DB_Query.RecNoAt, 1
  TestResult <ebx == 99 && eax == 1>, <InsertAt shifts the following entries>
  OCall pQuery::DB_Query.InsertAt, 5, 55
  OCall pQuery::DB_Query.RecNoAt, 5
  mov ebx, eax
  OCall pQuery::DB_Query.RecNoAt, 6
  TestResult <ebx == 55 && eax == 9>, <InsertAt in the middle>
  OCall pQuery::DB_Query.RecNoAt, 11
  TestResult <eax == 19>, <Last entry intact after InsertAt>
  OCall pQuery::DB_Query.InsertAt, 50, 1
  TestResult <eax == FALSE>, <InsertAt beyond count fails>

  ;Growth beyond the initial limit
  xor esi, esi
  .while esi < 40
    inc esi
    OCall pQuery::DB_Query.Insert, esi
  .endw
  OCall pQuery::DB_Query.GetCount
  TestResult <eax == 52>, <Insert grows the result table>
  OCall pQuery::DB_Query.RecNoAt, 51
  TestResult <eax == 40>, <Last inserted entry>

  OCall pQuery::DB_Query.DeleteAt, 51
  TestResult <eax == 40>, <DeleteAt last entry returns its RecNo>
  OCall pQuery::DB_Query.DeleteAt, 0
  TestResult <eax == 99>, <DeleteAt first entry returns its RecNo>
  OCall pQuery::DB_Query.RecNoAt, 0
  TestResult <eax == 1>, <DeleteAt shifts the following entries>
  OCall pQuery::DB_Query.DeleteAt, 1000
  TestResult <eax == 0>, <DeleteAt out of range returns 0>

  OCall pQuery::DB_Query.DeleteAll
  OCall pQuery::DB_Query.GetCount
  TestResult <eax == 0>, <DeleteAll>
  mov dCollectCount, 0
  OCall pQuery::DB_Query.ForEachRev, offset QryCollect, 0
  TestResult <dCollectCount == 0>, <ForEachRev on an empty query>

  ;With index: index order (values ascending = RecNo descending)
  invoke CreateIndex, pTable, 0, addr cNdx, TRUE
  TestResult <xax !!= NULL>, <Index for query>
  OCall pQuery::DB_Query.Start, 0, offset QryFilterEven
  TestResult <eax == 10>, <Query with index finds 10 even values>
  OCall pQuery::DB_Query.RecNoAt, 0
  TestResult <eax == 19>, <First match in index order>
  OCall pQuery::DB_Query.RecNoAt, 9
  TestResult <eax == 1>, <Last match in index order>

  Destroy pQuery
  Destroy pTable
  ret
TestQuery endp

; --------------------------------------------------------------------------------------------------
; Relational layer tests (unique indexes, range queries, DB_Database, DB_Join, DB_Journal)
; --------------------------------------------------------------------------------------------------

.const
bCrLf       BYTE  13, 10

.code

; Procedure:  LogLine
; Purpose:    Append an ANSI line to %TEMP%\OA_DB.Test\results.txt, so the results can be read
;             without the DebugCenter window. Preserves all registers it uses.
; Arguments:  Arg1: -> ANSI text.

LogLine proc uses xax xcx xdx r8 r9 r10 r11 pTextA:POINTER
  local hFile:HANDLE, dWritten:DWORD, dLength:DWORD, cPath[MAX_PATH]:CHR

  invoke StrCopyW, addr cPath, offset cTmpDir
  invoke StrCatW, addr cPath, $OfsCStrW("results.txt")
  invoke CreateFileW, addr cPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, \
                      FILE_ATTRIBUTE_NORMAL, NULL
  .if xax != INVALID_HANDLE_VALUE
    mov hFile, xax
    invoke SetFilePointer, hFile, 0, NULL, FILE_END
    invoke StrLengthA, pTextA
    mov dLength, eax
    invoke WriteFile, hFile, pTextA, dLength, addr dWritten, NULL
    invoke WriteFile, hFile, offset bCrLf, 2, addr dWritten, NULL
    invoke CloseHandle, hFile
  .endif
  ret
LogLine endp

; Procedure:  CleanDir
; Purpose:    Delete all files of a folder (not recursive).
; Arguments:  Arg1: -> Folder name with a trailing backslash.

CleanDir proc pDir:POINTER
  local Fd:WIN32_FIND_DATAW, cMask[MAX_PATH]:CHR, cFile[MAX_PATH]:CHR, hFind:HANDLE

  invoke StrCopyW, addr cMask, pDir
  invoke StrCatW, addr cMask, $OfsCStrW("*.*")
  invoke FindFirstFileW, addr cMask, addr Fd
  .if xax != INVALID_HANDLE_VALUE
    mov hFind, xax
    .repeat
      .ifBitClr Fd.dwFileAttributes, FILE_ATTRIBUTE_DIRECTORY
        invoke StrCopyW, addr cFile, pDir
        invoke StrCatW, addr cFile, addr Fd.cFileName
        invoke DeleteFileW, addr cFile
      .endif
      invoke FindNextFileW, hFind, addr Fd
    .until eax == FALSE
    invoke FindClose, hFind
  .endif
  ret
CleanDir endp

; Procedure:  MakeRelDir
; Purpose:    Create an empty database folder in the temp folder.
; Arguments:  Arg1: -> Destination buffer (MAX_PATH CHRs), receives the folder with a backslash.
;             Arg2: -> Folder name.

MakeRelDir proc pDst:POINTER, pName:POINTER
  invoke StrCopyW, pDst, offset cTmpDir
  invoke StrCatW, pDst, pName
  invoke CreateDirectoryW, pDst, NULL
  invoke StrCatW, pDst, $OfsCStrW("\")
  invoke CleanDir, pDst
  ret
MakeRelDir endp

; Procedure:  NewDbTable
; Purpose:    Create a new table file in the database folder (not yet added to the database).
; Return:     xax -> DB_Table or NULL.

NewDbTable proc uses xbx pDb:POINTER, pFile:POINTER
  local cPath[MAX_PATH]:CHR

  invoke NewTableObj
  .if xax != NULL
    mov xbx, xax
    OCall pDb::DB_Database.MakePath, addr cPath, pFile
    OCall xbx::DB_Table.New, addr cPath, TRUE
    .if eax != OBJ_OK
      Destroy xbx
      xor ebx, ebx
    .endif
    mov xax, xbx
  .endif
  ret
NewDbTable endp

; Procedure:  MakeIdTable
; Purpose:    Create a table with an AutoInc primary key "ID" and an optional I field.
; Arguments:  Arg1: -> DB_Database.
;             Arg2: -> Table name.
;             Arg3: -> File name.
;             Arg4: -> ANSI name of a second (I) field or NULL.
; Return:     xax -> DB_Table or NULL.

MakeIdTable proc uses xbx pDb:POINTER, pName:POINTER, pFile:POINTER, pFieldA:POINTER
  invoke NewDbTable, pDb, pFile
  .if xax == NULL
    ret
  .endif
  mov xbx, xax
  OCall xbx::DB_Table.AppendField, $OfsCStrA("ID"), FDT_AUTOINC, 4, 0
  .if pFieldA != NULL
    OCall xbx::DB_Table.AppendField, pFieldA, FDT_SDWORD, 4, 0
  .endif
  OCall pDb::DB_Database.TableAdd, pName, pFile, xbx
  .if eax != OBJ_OK
    DbgHex eax, "MakeIdTable: TableAdd failed"
    Destroy xbx
    xor eax, eax
    ret
  .endif
  OCall pDb::DB_Database.KeyDeclare, xbx, $OfsCStrA("ID"), DBKEY_PRIMARY
  .if eax != OBJ_OK
    DbgHex eax, "MakeIdTable: KeyDeclare failed"
    xor eax, eax
    ret
  .endif
  mov xax, xbx
  ret
MakeIdTable endp

; Procedure:  ImgPutDW / ImgPutStrA
; Purpose:    Write a value into a field of a record image.

ImgPutDW proc pTable:POINTER, pImg:POINTER, dFieldNo:DWORD, dValue:DWORD
  invoke DbRecField, pTable, pImg, dFieldNo
  mov ecx, dValue
  mov [xax], ecx
  ret
ImgPutDW endp

ImgPutStrA proc pTable:POINTER, pImg:POINTER, dFieldNo:DWORD, pStrA:POINTER
  local dLength:DWORD, pDst:POINTER

  invoke GetField, pTable, dFieldNo
  movzx ecx, [xax].$Obj(DB_Field).Descriptor.bLength
  mov dLength, ecx
  invoke DbRecField, pTable, pImg, dFieldNo
  mov pDst, xax
  invoke PadA, pDst, pStrA, dLength
  ret
ImgPutStrA endp

; Procedure:  InsCust
; Purpose:    Insert a customer (ID auto, NAME) through the front door.
; Return:     eax = Error code, ecx = RecNo.

InsCust proc pDb:POINTER, pTable:POINTER, pNameA:POINTER
  local bImg[256]:BYTE

  OCall pDb::DB_Database.ImageInit, pTable, addr bImg
  invoke ImgPutStrA, pTable, addr bImg, 1, pNameA
  OCall pDb::DB_Database.RecordInsert, pTable, addr bImg
  ret
InsCust endp

; Procedure:  InsOrder
; Purpose:    Insert an order (ID auto, CUSTID, AMOUNT) through the front door.
; Return:     eax = Error code, ecx = RecNo.

InsOrder proc pDb:POINTER, pTable:POINTER, dCustId:DWORD, dAmount:DWORD
  local bImg[256]:BYTE

  OCall pDb::DB_Database.ImageInit, pTable, addr bImg
  invoke ImgPutDW, pTable, addr bImg, 1, dCustId
  invoke ImgPutDW, pTable, addr bImg, 2, dAmount
  OCall pDb::DB_Database.RecordInsert, pTable, addr bImg
  ret
InsOrder endp

; Procedure:  InsDW
; Purpose:    Insert a record with one DWORD field set (dFieldNo = -1: defaults only).
; Return:     eax = Error code, ecx = RecNo.

InsDW proc pDb:POINTER, pTable:POINTER, dFieldNo:DWORD, dValue:DWORD
  local bImg[256]:BYTE

  OCall pDb::DB_Database.ImageInit, pTable, addr bImg
  .if dFieldNo != -1
    invoke ImgPutDW, pTable, addr bImg, dFieldNo, dValue
  .endif
  OCall pDb::DB_Database.RecordInsert, pTable, addr bImg
  ret
InsDW endp

; Procedure:  UpdDW
; Purpose:    Change one DWORD field of a record through DB_Database.RecordUpdate.
; Return:     eax = Error code.

UpdDW proc pDb:POINTER, pTable:POINTER, dRecNo:DWORD, dFieldNo:DWORD, dValue:DWORD
  local bImg[256]:BYTE, pSrc:POINTER, dLength:DWORD

  invoke GetRecord, pTable, dRecNo
  .if xax == NULL
    mov eax, -1
    ret
  .endif
  lea xax, [xax].$Obj(DB_Record).Buffer
  mov pSrc, xax
  mov xcx, pTable
  movzx eax, [xcx].$Obj(DB_Table).Descriptor.wRecordLen
  mov dLength, eax
  invoke MemClone, addr bImg, pSrc, dLength
  invoke ImgPutDW, pTable, addr bImg, dFieldNo, dValue
  OCall pDb::DB_Database.RecordUpdate, pTable, dRecNo, addr bImg
  ret
UpdDW endp

; Procedure:  SeekDW
; Purpose:    Seek a DWORD key in the index of a field.
; Return:     eax = RecNo, 0 if not found, -1 if the field has no index.

SeekDW proc pTable:POINTER, dFieldNo:DWORD, dValue:DWORD
  local dKey:DWORD, pIndex:POINTER

  m2m dKey, dValue, eax
  invoke GetField, pTable, dFieldNo
  mov xcx, [xax].$Obj(DB_Field).pIndex
  .if xcx == NULL
    mov eax, -1
    ret
  .endif
  mov pIndex, xcx
  OCall pIndex::DB_Index.Seek, addr dKey
  ret
SeekDW endp

; Procedure:  IsDeleted
; Return:     eax = TRUE if the record is marked as deleted.

IsDeleted proc pTable:POINTER, dRecNo:DWORD
  OCall pTable::DB_Table.Deleted?, dRecNo
  mov eax, ecx
  ret
IsDeleted endp

; Procedure:  BuildShopDb
; Purpose:    Create a database with Customer(ID+, NAME) and Orders(ID+, CUSTID, AMOUNT) and the
;             relation CustOrders (delete restrict, update cascade, parent required).
; Return:     eax = Error code.

BuildShopDb proc uses xbx xdi pDb:POINTER, pDir:POINTER
  OCall pDb::DB_Database.Create, pDir
  .if eax != OBJ_OK
    DbgHex eax, "BuildShopDb: Create failed"
    ret
  .endif
  invoke NewDbTable, pDb, $OfsCStrW("Customer.dbf")
  .if xax == NULL
    mov eax, -1
    ret
  .endif
  mov xbx, xax
  OCall xbx::DB_Table.AppendField, $OfsCStrA("ID"), FDT_AUTOINC, 4, 0
  OCall xbx::DB_Table.AppendField, $OfsCStrA("NAME"), FDT_CHAR_ANSI, 20, 0
  OCall pDb::DB_Database.TableAdd, $OfsCStrW("Customer"), $OfsCStrW("Customer.dbf"), xbx
  .if eax != OBJ_OK
    DbgHex eax, "BuildShopDb: TableAdd Customer failed"
    Destroy xbx
    ret
  .endif
  OCall pDb::DB_Database.KeyDeclare, xbx, $OfsCStrA("ID"), DBKEY_PRIMARY
  .if eax != OBJ_OK
    DbgHex eax, "BuildShopDb: KeyDeclare Customer failed"
    ret
  .endif

  invoke NewDbTable, pDb, $OfsCStrW("Orders.dbf")
  .if xax == NULL
    mov eax, -1
    ret
  .endif
  mov xdi, xax
  OCall xdi::DB_Table.AppendField, $OfsCStrA("ID"), FDT_AUTOINC, 4, 0
  OCall xdi::DB_Table.AppendField, $OfsCStrA("CUSTID"), FDT_SDWORD, 4, 0
  OCall xdi::DB_Table.AppendField, $OfsCStrA("AMOUNT"), FDT_SDWORD, 4, 0
  OCall pDb::DB_Database.TableAdd, $OfsCStrW("Orders"), $OfsCStrW("Orders.dbf"), xdi
  .if eax != OBJ_OK
    DbgHex eax, "BuildShopDb: TableAdd Orders failed"
    Destroy xdi
    ret
  .endif
  OCall pDb::DB_Database.KeyDeclare, xdi, $OfsCStrA("ID"), DBKEY_PRIMARY
  .if eax != OBJ_OK
    DbgHex eax, "BuildShopDb: KeyDeclare Orders failed"
    ret
  .endif
  OCall pDb::DB_Database.RelationAdd, $OfsCStrW("CustOrders"), $OfsCStrW("Customer"), \
                                      $OfsCStrA("ID"), $OfsCStrW("Orders"), $OfsCStrA("CUSTID"), \
                                      DB_RULE_RESTRICT, DB_RULE_CASCADE, DBREL_REQUIRED
  .if eax != OBJ_OK
    DbgHex eax, "BuildShopDb: RelationAdd failed"
  .endif
  ret
BuildShopDb endp

; Procedure:  JoinFilterAmount
; Purpose:    DB_Join.Filter callback: keep rows whose column 0 AMOUNT (field 2) >= xParam.

JoinFilterAmount proc pJoin:POINTER, dRow:DWORD, xParam:XWORD
  OCall pJoin::DB_Join.DataGetFrom, dRow, 0, 2
  .if eax == OBJ_OK
    mov eax, [xcx]
    .if eax >= DWORD ptr xParam
      mov eax, TRUE
      ret
    .endif
  .endif
  xor eax, eax
  ret
JoinFilterAmount endp


; --------------------------------------------------------------------------------------------------
; Test:       TestRelIndex
; Purpose:    Unique indexes, SeekGE and DB_Query.StartRange (stand alone table).

TestRelIndex proc uses xbx xdi xsi
  local cDbf[MAX_PATH]:CHR, cNdx[MAX_PATH]:CHR, pTable:POINTER, pIndex:POINTER, pQuery:POINTER
  local dLow:DWORD, dHigh:DWORD, dKey:DWORD

  TestSection <Unique index and range query>
  invoke MakeTmpName, addr cDbf, $OfsCStrW("T_Uniq.dbf")
  invoke MakeTmpName, addr cNdx, $OfsCStrW("T_Uniq.ndx")
  invoke CreateKeyTable, addr cDbf, FDT_SDWORD, 4, 0
  mov pTable, xax
  .if xax == NULL
    TestResult <FALSE>, <Create unique test table>
    ret
  .endif
  invoke CreateIndex, pTable, 0, addr cNdx, FALSE
  mov pIndex, xax
  .if xax == NULL
    TestResult <FALSE>, <Create unique test index>
    Destroy pTable
    ret
  .endif
  OCall pIndex::DB_Index.SetUnique, TRUE

  ;Keys 10, 20, 30, 40, 50
  xor esi, esi
  .while esi < 5
    inc esi
    invoke AppendIndexed, pTable
    mov eax, esi
    imul eax, 10
    invoke PutDW, pTable, esi, 0, eax
  .endw
  OCall pIndex::DB_Index.CheckUnique
  TestResult <eax == OBJ_OK>, <CheckUnique on distinct keys>
  invoke PutDW, pTable, 2, 0, 10
  TestResult <eax == DB_DUPLICATE_KEY>, <Unique index refuses a duplicate in DataPut>
  invoke GetDW, pTable, 2, 0
  TestResult <eax == 20>, <Refused DataPut leaves the record unchanged>
  mov dKey, 30
  OCall pIndex::DB_Index.InsertKey, addr dKey, 9
  TestResult <eax == DB_DUPLICATE_KEY>, <InsertKey refuses a duplicate>
  invoke PutDW, pTable, 2, 0, 20
  TestResult <eax == OBJ_OK>, <Writing the same key again is allowed>

  mov dKey, 25
  OCall pIndex::DB_Index.SeekGE, addr dKey
  TestResult <eax == 3>, <SeekGE between two keys>
  mov dKey, 30
  OCall pIndex::DB_Index.SeekGE, addr dKey
  TestResult <eax == 3>, <SeekGE on an existing key>
  mov dKey, 5
  OCall pIndex::DB_Index.SeekGE, addr dKey
  TestResult <eax == 1>, <SeekGE before the first key>
  mov dKey, 60
  OCall pIndex::DB_Index.SeekGE, addr dKey
  TestResult <eax == 0>, <SeekGE after the last key>

  New DB_Query
  mov pQuery, xax
  OCall pQuery::DB_Query.Init, NULL, pTable
  mov dLow, 15
  mov dHigh, 40
  OCall pQuery::DB_Query.StartRange, 0, addr dLow, addr dHigh, NULL
  TestResult <eax == 3>, <StartRange 15 to 40 finds 3 records>
  OCall pQuery::DB_Query.RecNoAt, 0
  mov ebx, eax
  OCall pQuery::DB_Query.RecNoAt, 2
  TestResult <ebx == 2 && eax == 4>, <StartRange returns index order>
  OCall pQuery::DB_Query.DeleteAll
  OCall pQuery::DB_Query.StartRange, 0, NULL, addr dLow, NULL
  TestResult <eax == 1>, <StartRange from the first key>
  OCall pQuery::DB_Query.DeleteAll
  OCall pQuery::DB_Query.StartRange, 0, addr dHigh, NULL, NULL
  TestResult <eax == 2>, <StartRange up to the last key>
  Destroy pQuery

  OCall pIndex::DB_Index.SetUnique, FALSE
  invoke PutDW, pTable, 5, 0, 10
  TestResult <eax == OBJ_OK>, <Duplicate allowed without the unique flag>
  OCall pIndex::DB_Index.SetUnique, TRUE
  OCall pIndex::DB_Index.Reindex, NULL
  TestResult <eax == DB_DUPLICATE_KEY>, <Reindex reports duplicates of a unique index>

  Destroy pTable
  ret
TestRelIndex endp

; --------------------------------------------------------------------------------------------------
; Test:       TestDbFrontDoor
; Purpose:    Catalog, keys, relation rules (restrict, cascade update), back doors, reopen, joins.

TestDbFrontDoor proc uses xbx xdi xsi
  local cDir[MAX_PATH]:CHR, pDb:POINTER, pCust:POINTER, pOrd:POINTER, pQuery:POINTER
  local pJoin:POINTER, dRecNo:DWORD, dRow:DWORD, dSum:DWORD, dFound:DWORD

  TestSection <DB_Database front door>
  invoke MakeRelDir, addr cDir, $OfsCStrW("RelShop")
  New DB_Database
  mov pDb, xax
  OCall pDb::DB_Database.Init, NULL, offset AppSetup
  invoke BuildShopDb, pDb, addr cDir
  TestResult <eax == OBJ_OK>, <Create a database with tables keys and a relation>
  .if eax != OBJ_OK
    Destroy pDb
    ret
  .endif
  OCall pDb::DB_Database.TableGet, $OfsCStrW("customer")
  mov pCust, xax
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Orders")
  mov pOrd, xax
  TestResult <pCust !!= NULL && pOrd !!= NULL>, <TableGet is not case sensitive>
  OCall pDb::DB_Database.TableAdd, $OfsCStrW("Orders"), $OfsCStrW("Other.dbf"), NULL
  TestResult <eax !!= OBJ_OK>, <TableAdd refuses a used name>

  invoke InsCust, pDb, pCust, $OfsCStrA("Alice")
  TestResult <eax == OBJ_OK && ecx == 1>, <RecordInsert first customer>
  invoke GetDW, pCust, 1, 0
  TestResult <eax == 1>, <AutoInc primary key starts at 1>
  invoke InsCust, pDb, pCust, $OfsCStrA("Bob")
  invoke GetDW, pCust, 2, 0
  TestResult <eax == 2>, <Second AutoInc key>
  invoke SeekDW, pCust, 0, 2
  TestResult <eax == 2>, <RecordInsert indexes the new record>

  invoke InsOrder, pDb, pOrd, 1, 100
  TestResult <eax == OBJ_OK && ecx == 1>, <Insert order with an existing parent>
  invoke InsOrder, pDb, pOrd, 99, 5
  TestResult <eax == DB_FOREIGN_KEY_MISSING>, <Insert order with a missing parent is refused>
  invoke InsOrder, pDb, pOrd, 0, 5
  TestResult <eax == DB_FOREIGN_KEY_MISSING>, <Blank foreign key refused when the parent is required>
  invoke NumRecs, pOrd
  TestResult <eax == 1>, <Refused inserts append nothing>
  invoke InsOrder, pDb, pOrd, 1, 200
  invoke InsOrder, pDb, pOrd, 1, 300
  invoke InsOrder, pDb, pOrd, 2, 400
  TestResult <eax == OBJ_OK && ecx == 4>, <Four orders inserted>

  ;Back doors
  invoke PutDW, pOrd, 1, 1, 2
  TestResult <eax == DB_KEY_FIELD_PROTECTED>, <DataPutAt on a foreign key is refused>
  invoke PutDW, pCust, 1, 0, 7
  TestResult <eax == DB_KEY_FIELD_PROTECTED>, <DataPutAt on a primary key is refused>
  invoke PutDW, pOrd, 1, 2, 111
  TestResult <eax == OBJ_OK>, <DataPutAt on a normal field works>
  OCall pOrd::DB_Table.Delete, 1, TRUE
  TestResult <eax == DB_KEY_FIELD_PROTECTED>, <DB_Table.Delete is refused for database tables>

  ;Restrict
  OCall pDb::DB_Database.RecordDelete, pCust, 1
  TestResult <eax == DB_RESTRICT_VIOLATION>, <Delete of a parent with children is restricted>
  invoke IsDeleted, pCust, 1
  TestResult <eax == FALSE>, <Restricted parent is not deleted>
  invoke SeekDW, pCust, 0, 1
  TestResult <eax == 1>, <Restricted parent is still indexed>

  ;Cascade update 1 -> 10
  invoke UpdDW, pDb, pCust, 1, 0, 10
  TestResult <eax == OBJ_OK>, <Update of a parent key>
  invoke GetDW, pOrd, 1, 1
  mov ebx, eax
  invoke GetDW, pOrd, 3, 1
  TestResult <ebx == 10 && eax == 10>, <Cascade update changed the foreign keys>
  invoke GetDW, pOrd, 4, 1
  TestResult <eax == 2>, <Cascade update leaves other children alone>
  invoke SeekDW, pOrd, 1, 1
  mov ebx, eax
  invoke SeekDW, pOrd, 1, 10
  TestResult <ebx == 0 && eax !!= 0>, <Child index follows the cascade>
  invoke SeekDW, pCust, 0, 10
  TestResult <eax == 1>, <Parent index has the new key>

  ;Key checks on update
  invoke UpdDW, pDb, pCust, 2, 0, 10
  TestResult <eax == DB_DUPLICATE_KEY>, <Duplicate primary key is refused>
  invoke UpdDW, pDb, pCust, 2, 0, 0
  TestResult <eax == DB_KEY_BLANK>, <Blank primary key is refused>
  invoke UpdDW, pDb, pOrd, 4, 1, 77
  TestResult <eax == DB_FOREIGN_KEY_MISSING>, <Update to a missing parent is refused>
  invoke GetDW, pOrd, 4, 1
  TestResult <eax == 2>, <Refused update leaves the record unchanged>

  ;Delete and undelete
  OCall pDb::DB_Database.RecordDelete, pOrd, 4
  TestResult <eax == OBJ_OK>, <Delete a child record>
  invoke SeekDW, pOrd, 0, 4
  TestResult <eax == 0>, <A deleted record is removed from the index>
  OCall pDb::DB_Database.RecordDelete, pCust, 2
  TestResult <eax == OBJ_OK>, <Delete a parent without live children>
  OCall pDb::DB_Database.RecordDelete, pCust, 2
  TestResult <eax == DB_RECORD_DELETED>, <Deleting twice is reported>
  OCall pDb::DB_Database.RecordUndelete, pOrd, 4
  TestResult <eax == DB_FOREIGN_KEY_MISSING>, <Undelete of an orphan is refused>
  OCall pDb::DB_Database.RecordUndelete, pCust, 2
  TestResult <eax == OBJ_OK>, <Undelete a parent>
  OCall pDb::DB_Database.RecordUndelete, pOrd, 4
  TestResult <eax == OBJ_OK>, <Undelete the child after its parent>
  invoke SeekDW, pOrd, 0, 4
  TestResult <eax == 4>, <An undeleted record is indexed again>

  New DB_Query
  mov pQuery, xax
  OCall pQuery::DB_Query.Init, NULL, NULL
  OCall pDb::DB_Database.Validate, $OfsCStrW("CustOrders"), pQuery
  TestResult <eax == OBJ_OK && ecx == 0>, <Validate finds no orphans>
  Destroy pQuery

  ;Reopen: the catalog is replayed
  OCall pDb::DB_Database.Close
  TestResult <eax == OBJ_OK>, <Close the database>
  OCall pDb::DB_Database.Open, addr cDir
  TestResult <eax == OBJ_OK>, <Open the database from its catalog>
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Customer")
  mov pCust, xax
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Orders")
  mov pOrd, xax
  TestResult <pCust !!= NULL && pOrd !!= NULL>, <Tables restored from the catalog>
  .if pCust == NULL || pOrd == NULL
    Destroy pDb
    ret
  .endif
  OCall pDb::DB_Database.RelationGet, $OfsCStrW("CUSTORDERS")
  TestResult <xax !!= NULL>, <Relation restored from the catalog>
  invoke NumRecs, pOrd
  TestResult <eax == 4>, <Records persisted>
  OCall pDb::DB_Database.RecordDelete, pCust, 1
  TestResult <eax == DB_RESTRICT_VIOLATION>, <Rules restored from the catalog>
  invoke PutDW, pCust, 1, 0, 99
  TestResult <eax == DB_KEY_FIELD_PROTECTED>, <Key flags restored from the catalog>
  invoke UpdDW, pDb, pCust, 2, 0, 10
  TestResult <eax == DB_DUPLICATE_KEY>, <Unique index restored from the catalog>
  invoke InsCust, pDb, pCust, $OfsCStrA("Carol")
  mov dRecNo, ecx
  invoke GetDW, pCust, dRecNo, 0
  TestResult <eax == 3>, <AutoInc counter persisted>

  ;Joins
  New DB_Join
  mov pJoin, xax
  OCall pJoin::DB_Join.Init, NULL, pDb
  OCall pJoin::DB_Join.From, pCust, NULL
  OCall pJoin::DB_Join.GetCount
  TestResult <eax == 3>, <Join From takes all live customers>
  OCall pJoin::DB_Join.JoinOn, $OfsCStrW("CustOrders"), DB_JOIN_INNER
  TestResult <eax == OBJ_OK>, <JoinOn inner>
  OCall pJoin::DB_Join.GetCount
  TestResult <eax == 4>, <Inner join has one row per order>
  m2z dSum
  m2z dRow
  .while TRUE
    OCall pJoin::DB_Join.GetCount
    .break .if dRow >= eax
    OCall pJoin::DB_Join.DataGetFrom, dRow, 1, 2
    .if eax == OBJ_OK
      mov eax, [xcx]
      add dSum, eax
    .endif
    inc dRow
  .endw
  TestResult <dSum == 1011>, <Join rows point to the right orders>

  OCall pJoin::DB_Join.From, pCust, NULL
  OCall pJoin::DB_Join.JoinOn, $OfsCStrW("CustOrders"), DB_JOIN_LEFT
  OCall pJoin::DB_Join.GetCount
  TestResult <eax == 5>, <Left join keeps the customer without orders>
  m2z dFound
  m2z dRow
  .while TRUE
    OCall pJoin::DB_Join.GetCount
    .break .if dRow >= eax
    OCall pJoin::DB_Join.RecNoAt, dRow, 1
    .if eax == 0
      OCall pJoin::DB_Join.RecNoAt, dRow, 0
      mov dFound, eax
    .endif
    inc dRow
  .endw
  TestResult <dFound == 3>, <Left join row of the customer without orders>
  OCall pJoin::DB_Join.DataGetFrom, 0, 5, 0
  TestResult <eax == DB_NOT_FOUND>, <Join DataGetFrom outside the columns>

  OCall pJoin::DB_Join.From, pOrd, NULL
  OCall pJoin::DB_Join.JoinOn, $OfsCStrW("CustOrders"), DB_JOIN_INNER
  OCall pJoin::DB_Join.GetCount
  mov ebx, eax
  OCall pJoin::DB_Join.RecNoAt, 0, 1
  TestResult <ebx == 4 && eax == 1>, <Join from the child adds the parent>
  OCall pJoin::DB_Join.Filter, offset JoinFilterAmount, 300
  TestResult <eax == 2>, <Join Filter>
  Destroy pJoin

  Destroy pDb
  ret
TestDbFrontDoor endp

; --------------------------------------------------------------------------------------------------
; Test:       TestDbCascades
; Purpose:    Cascade delete over two levels, set blank, rollback of a failed cascade, Pack, Zap.

TestDbCascades proc uses xbx xdi xsi
  local cDir[MAX_PATH]:CHR, pDb:POINTER, pP:POINTER, pC:POINTER, pG:POINTER, pS:POINTER
  local pQuery:POINTER

  TestSection <DB_Database cascades>
  invoke MakeRelDir, addr cDir, $OfsCStrW("RelCasc")
  New DB_Database
  mov pDb, xax
  OCall pDb::DB_Database.Init, NULL, offset AppSetup
  OCall pDb::DB_Database.Create, addr cDir
  TestResult <eax == OBJ_OK>, <Create cascade database>
  invoke MakeIdTable, pDb, $OfsCStrW("P"), $OfsCStrW("P.dbf"), NULL
  mov pP, xax
  invoke MakeIdTable, pDb, $OfsCStrW("C"), $OfsCStrW("C.dbf"), $OfsCStrA("PID")
  mov pC, xax
  invoke MakeIdTable, pDb, $OfsCStrW("G"), $OfsCStrW("G.dbf"), $OfsCStrA("CID")
  mov pG, xax
  invoke MakeIdTable, pDb, $OfsCStrW("S"), $OfsCStrW("S.dbf"), $OfsCStrA("PID")
  mov pS, xax
  TestResult <pP !!= NULL && pC !!= NULL && pG !!= NULL && pS !!= NULL>, <Create four tables>
  .if pP == NULL || pC == NULL || pG == NULL || pS == NULL
    Destroy pDb
    ret
  .endif
  OCall pDb::DB_Database.RelationAdd, $OfsCStrW("PC"), $OfsCStrW("P"), $OfsCStrA("ID"), \
                                      $OfsCStrW("C"), $OfsCStrA("PID"), \
                                      DB_RULE_CASCADE, DB_RULE_RESTRICT, 0
  mov ebx, eax
  OCall pDb::DB_Database.RelationAdd, $OfsCStrW("CG"), $OfsCStrW("C"), $OfsCStrA("ID"), \
                                      $OfsCStrW("G"), $OfsCStrA("CID"), \
                                      DB_RULE_CASCADE, DB_RULE_CASCADE, 0
  or ebx, eax
  OCall pDb::DB_Database.RelationAdd, $OfsCStrW("PS"), $OfsCStrW("P"), $OfsCStrA("ID"), \
                                      $OfsCStrW("S"), $OfsCStrA("PID"), \
                                      DB_RULE_SET_BLANK, DB_RULE_RESTRICT, 0
  or ebx, eax
  TestResult <ebx == OBJ_OK>, <Three relations>
  OCall pDb::DB_Database.RelationAdd, $OfsCStrW("Bad"), $OfsCStrW("C"), $OfsCStrA("PID"), \
                                      $OfsCStrW("G"), $OfsCStrA("CID"), \
                                      DB_RULE_CASCADE, DB_RULE_CASCADE, 0
  TestResult <eax !!= OBJ_OK>, <RelationAdd refuses a parent field that is not a key>

  invoke InsDW, pDb, pP, -1, 0                          ;P 1
  invoke InsDW, pDb, pP, -1, 0                          ;P 2
  invoke InsDW, pDb, pC, 1, 1                           ;C 1 -> P 1
  invoke InsDW, pDb, pC, 1, 1                           ;C 2 -> P 1
  invoke InsDW, pDb, pC, 1, 2                           ;C 3 -> P 2
  invoke InsDW, pDb, pG, 1, 1                           ;G 1 -> C 1
  invoke InsDW, pDb, pG, 1, 2                           ;G 2 -> C 2
  invoke InsDW, pDb, pG, 1, 3                           ;G 3 -> C 3
  invoke InsDW, pDb, pS, 1, 1                           ;S 1 -> P 1
  invoke InsDW, pDb, pS, 1, 2                           ;S 2 -> P 2
  TestResult <eax == OBJ_OK && ecx == 2>, <Fill the cascade tables>

  ;A blank foreign key is allowed when the parent is not required
  invoke InsDW, pDb, pS, -1, 0
  TestResult <eax == OBJ_OK>, <Blank foreign key allowed when not required>

  OCall pDb::DB_Database.RecordDelete, pP, 1
  TestResult <eax == OBJ_OK>, <Delete a parent with cascade>
  invoke IsDeleted, pC, 1
  mov ebx, eax
  invoke IsDeleted, pC, 2
  and ebx, eax
  invoke IsDeleted, pC, 3
  TestResult <ebx == TRUE && eax == FALSE>, <Children deleted by the cascade>
  invoke IsDeleted, pG, 1
  mov ebx, eax
  invoke IsDeleted, pG, 2
  and ebx, eax
  invoke IsDeleted, pG, 3
  TestResult <ebx == TRUE && eax == FALSE>, <Grandchildren deleted by the second level>
  invoke GetDW, pS, 1, 1
  mov ebx, eax
  invoke GetDW, pS, 2, 1
  TestResult <ebx == 0 && eax == 2>, <Set blank clears the foreign key>
  invoke IsDeleted, pS, 1
  TestResult <eax == FALSE>, <Set blank keeps the child record>
  invoke SeekDW, pC, 1, 1
  TestResult <eax == 0>, <Cascaded children removed from the index>

  ;Restrict on update after the parent record was already changed: rollback
  invoke UpdDW, pDb, pP, 2, 0, 5
  TestResult <eax == DB_RESTRICT_VIOLATION>, <Update restricted by a child>
  invoke GetDW, pP, 2, 0
  TestResult <eax == 2>, <Rollback restores the parent record>
  invoke SeekDW, pP, 0, 2
  mov ebx, eax
  invoke SeekDW, pP, 0, 5
  TestResult <ebx == 2 && eax == 0>, <Rollback restores the parent index>

  ;Pack renumbers but keeps the relations
  OCall pDb::DB_Database.Pack, pC, NULL
  TestResult <eax == OBJ_OK>, <Pack a child table>
  invoke NumRecs, pC
  TestResult <eax == 1>, <Pack removed the deleted children>
  invoke SeekDW, pC, 0, 3
  TestResult <eax == 1>, <Index rebuilt after Pack>
  New DB_Query
  mov pQuery, xax
  OCall pQuery::DB_Query.Init, NULL, NULL
  OCall pDb::DB_Database.Validate, $OfsCStrW("CG"), pQuery
  TestResult <eax == OBJ_OK && ecx == 0>, <Validate after Pack finds no orphans>
  Destroy pQuery

  OCall pDb::DB_Database.Zap, pP
  TestResult <eax == DB_RESTRICT_VIOLATION>, <Zap of a parent table with children is refused>
  OCall pDb::DB_Database.Zap, pS
  TestResult <eax == OBJ_OK>, <Zap of a child table>
  invoke NumRecs, pS
  TestResult <eax == 0>, <Zap emptied the table>

  Destroy pDb
  ret
TestDbCascades endp

; --------------------------------------------------------------------------------------------------
; Test:       TestDbTransactions
; Purpose:    Explicit transactions: rollback, rollback after a failed operation, commit, nesting.

TestDbTransactions proc uses xbx xdi xsi
  local cDir[MAX_PATH]:CHR, cPath[MAX_PATH]:CHR, pDb:POINTER, pCust:POINTER, pOrd:POINTER
  local dSize:DWORD

  TestSection <DB_Database transactions>
  invoke MakeRelDir, addr cDir, $OfsCStrW("RelTx")
  New DB_Database
  mov pDb, xax
  OCall pDb::DB_Database.Init, NULL, offset AppSetup
  invoke BuildShopDb, pDb, addr cDir
  TestResult <eax == OBJ_OK>, <Create transaction database>
  .if eax != OBJ_OK
    Destroy pDb
    ret
  .endif
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Customer")
  mov pCust, xax
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Orders")
  mov pOrd, xax
  invoke InsCust, pDb, pCust, $OfsCStrA("Alice")
  OCall pDb::DB_Database.MakePath, addr cPath, $OfsCStrW("Customer.dbf")
  invoke GetFileSize64, addr cPath
  mov dSize, eax

  OCall pDb::DB_Database.BeginTransaction
  TestResult <eax == OBJ_OK>, <BeginTransaction>
  invoke InsCust, pDb, pCust, $OfsCStrA("Tx1")
  invoke InsCust, pDb, pCust, $OfsCStrA("Tx2")
  invoke NumRecs, pCust
  TestResult <eax == 3>, <Inserts inside a transaction>
  OCall pDb::DB_Database.Rollback
  TestResult <eax == OBJ_OK>, <Rollback>
  invoke NumRecs, pCust
  TestResult <eax == 1>, <Rollback removes the inserted records>
  invoke SeekDW, pCust, 0, 2
  TestResult <eax == 0>, <Rollback restores the index>
  invoke GetFileSize64, addr cPath
  TestResult <eax == dSize>, <Rollback restores the file size>
  OCall pDb::DB_Database.Commit
  TestResult <eax == DB_TRANSACTION_ERROR>, <Commit without a transaction is refused>
  invoke InsCust, pDb, pCust, $OfsCStrA("Bob")
  invoke GetDW, pCust, 2, 0
  TestResult <eax == 2>, <Rollback restores the AutoInc counter>

  ;A failing operation rolls back the whole explicit transaction
  OCall pDb::DB_Database.BeginTransaction
  invoke InsCust, pDb, pCust, $OfsCStrA("Tx3")
  invoke InsOrder, pDb, pOrd, 1, 10
  OCall pDb::DB_Database.RecordDelete, pCust, 1
  TestResult <eax == DB_RESTRICT_VIOLATION>, <Failing operation inside a transaction>
  invoke NumRecs, pCust
  mov ebx, eax
  invoke NumRecs, pOrd
  TestResult <ebx == 2 && eax == 0>, <The whole transaction was rolled back>
  OCall pDb::DB_Database.Commit
  TestResult <eax == DB_TRANSACTION_ERROR>, <The transaction is over after the rollback>

  ;Nested transactions and commit
  OCall pDb::DB_Database.BeginTransaction
  OCall pDb::DB_Database.BeginTransaction
  invoke InsCust, pDb, pCust, $OfsCStrA("Dora")
  OCall pDb::DB_Database.Commit
  TestResult <eax == OBJ_OK>, <Inner commit>
  invoke InsOrder, pDb, pOrd, 2, 20
  OCall pDb::DB_Database.Commit
  TestResult <eax == OBJ_OK>, <Outer commit>
  OCall pDb::DB_Database.MakePath, addr cPath, $OfsCStrW("_journal.jnl")
  invoke GetFileSize64, addr cPath
  TestResult <eax == -1>, <Commit deletes the journal>
  OCall pDb::DB_Database.Close
  OCall pDb::DB_Database.Open, addr cDir
  TestResult <eax == OBJ_OK>, <Reopen after commit>
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Customer")
  mov pCust, xax
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Orders")
  mov pOrd, xax
  .if pCust != NULL && pOrd != NULL
    invoke NumRecs, pCust
    mov ebx, eax
    invoke NumRecs, pOrd
    TestResult <ebx == 3 && eax == 1>, <Committed records persisted>
  .else
    TestResult <FALSE>, <Committed records persisted>
  .endif
  Destroy pDb
  ret
TestDbTransactions endp

; --------------------------------------------------------------------------------------------------
; Test:       TestDbRecovery
; Purpose:    Crash recovery: changes written to the files while the journal is left behind are
;             undone by the next Open.

TestDbRecovery proc uses xbx xdi xsi
  local cDir[MAX_PATH]:CHR, cPath[MAX_PATH]:CHR, cJrn[MAX_PATH]:CHR
  local pDb:POINTER, pCust:POINTER, pOrd:POINTER, pTable:POINTER, dRecs:DWORD, dSize:DWORD

  TestSection <DB_Database crash recovery>
  invoke MakeRelDir, addr cDir, $OfsCStrW("RelCrash")
  New DB_Database
  mov pDb, xax
  OCall pDb::DB_Database.Init, NULL, offset AppSetup
  invoke BuildShopDb, pDb, addr cDir
  TestResult <eax == OBJ_OK>, <Create crash database>
  .if eax != OBJ_OK
    Destroy pDb
    ret
  .endif
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Customer")
  mov pCust, xax
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Orders")
  mov pOrd, xax
  invoke InsCust, pDb, pCust, $OfsCStrA("Alice")
  invoke InsCust, pDb, pCust, $OfsCStrA("Bob")
  invoke InsOrder, pDb, pOrd, 1, 10
  OCall pDb::DB_Database.MakePath, addr cPath, $OfsCStrW("Customer.dbf")
  OCall pDb::DB_Database.MakePath, addr cJrn, $OfsCStrW("_journal.jnl")
  invoke GetFileSize64, addr cPath
  mov dSize, eax

  ;Changes in a transaction, written to disk, then the program "crashes"
  OCall pDb::DB_Database.BeginTransaction
  invoke InsCust, pDb, pCust, $OfsCStrA("Crash")
  invoke InsOrder, pDb, pOrd, 2, 20
  invoke UpdDW, pDb, pCust, 1, 0, 50                    ;Cascade to the order
  OCall pDb::DB_Database.FlushAll
  mov xax, pDb
  m2z [xax].$Obj(DB_Database).dTxLevel                  ;Forget the transaction
  Destroy pDb                                           ;Writes and closes, keeps the journal
  invoke GetFileSize64, addr cJrn
  TestResult <eax !!= -1 && eax !> 8>, <The crash leaves a journal>

  invoke NewTableObj
  mov pTable, xax
  OCall pTable::DB_Table.Use, addr cPath
  mov xax, pTable
  mov ebx, [xax].$Obj(DB_Table).Descriptor.dNumRecs
  Destroy pTable
  TestResult <ebx == 3>, <The crash state is on disk>

  New DB_Database
  mov pDb, xax
  OCall pDb::DB_Database.Init, NULL, offset AppSetup
  OCall pDb::DB_Database.Open, addr cDir
  TestResult <eax == OBJ_OK>, <Open recovers the database>
  invoke GetFileSize64, addr cJrn
  TestResult <eax == -1>, <The journal is deleted after recovery>
  invoke GetFileSize64, addr cPath
  TestResult <eax == dSize>, <Recovery restores the file size>
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Customer")
  mov pCust, xax
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Orders")
  mov pOrd, xax
  .if pCust != NULL && pOrd != NULL
    invoke NumRecs, pCust
    mov ebx, eax
    invoke NumRecs, pOrd
    TestResult <ebx == 2 && eax == 1>, <Recovery restores the record counts>
    invoke GetDW, pCust, 1, 0
    mov ebx, eax
    invoke GetDW, pOrd, 1, 1
    TestResult <ebx == 1 && eax == 1>, <Recovery restores the updated keys>
    invoke SeekDW, pCust, 0, 50
    mov ebx, eax
    invoke SeekDW, pCust, 0, 1
    TestResult <ebx == 0 && eax == 1>, <Recovery restores the index>
    invoke InsCust, pDb, pCust, $OfsCStrA("After")
    TestResult <eax == OBJ_OK && ecx == 3>, <The recovered database accepts inserts>
  .else
    TestResult <FALSE>, <Tables after recovery>
  .endif
  Destroy pDb
  ret
TestDbRecovery endp

; --------------------------------------------------------------------------------------------------
; Test:       TestDbRegisters
; Purpose:    The front door methods preserve the non volatile registers.

TestDbRegisters proc uses xbx xdi xsi r12 r13 r14 r15
  local xSafeRSP:XWORD, xSafeRBP:XWORD, xSafeRSI:XWORD, xSafeRDI:XWORD, xSafeRBX:XWORD
  local xSafeR12:XWORD, xSafeR13:XWORD, xSafeR14:XWORD, xSafeR15:XWORD
  local cDir[MAX_PATH]:CHR, pDb:POINTER, pCust:POINTER, pOrd:POINTER, bImg[256]:BYTE
  local dFailedBefore:DWORD

  TestSection <DB_Database register preservation>
  m2m dFailedBefore, dTestsFailed, eax
  invoke MakeRelDir, addr cDir, $OfsCStrW("RelRegs")
  New DB_Database
  mov pDb, xax
  OCall pDb::DB_Database.Init, NULL, offset AppSetup
  invoke BuildShopDb, pDb, addr cDir
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Customer")
  mov pCust, xax
  OCall pDb::DB_Database.TableGet, $OfsCStrW("Orders")
  mov pOrd, xax
  OCall pDb::DB_Database.ImageInit, pCust, addr bImg

  CheckProc <OCall pDb::DB_Database.RecordInsert, pCust, addr bImg>, <DB_Database.RecordInsert>
  CheckProc <OCall pDb::DB_Database.RecordUpdate, pCust, 1, addr bImg>, <DB_Database.RecordUpdate>
  CheckProc <OCall pDb::DB_Database.BeginTransaction>, <DB_Database.BeginTransaction>
  CheckProc <OCall pDb::DB_Database.RecordDelete, pCust, 1>, <DB_Database.RecordDelete>
  CheckProc <OCall pDb::DB_Database.Rollback>, <DB_Database.Rollback>
  CheckProc <OCall pDb::DB_Database.RecordDelete, pCust, 1>, <DB_Database.RecordDelete 2>
  CheckProc <OCall pDb::DB_Database.RecordUndelete, pCust, 1>, <DB_Database.RecordUndelete>
  CheckProc <OCall pDb::DB_Database.Close>, <DB_Database.Close>
  CheckProc <OCall pDb::DB_Database.Open, addr cDir>, <DB_Database.Open>
  mov eax, dTestsFailed
  TestResult <eax == dFailedBefore>, <DB_Database methods preserve registers>
  Destroy pDb
  ret
TestDbRegisters endp

; --------------------------------------------------------------------------------------------------
; Procedure:  RunAllDatabaseTests
; Purpose:    Run every test group and print the summary.

RunAllDatabaseTests proc
  local bSummary[128]:BYTE

  invoke InitTestEnv
  DbgText "Database test runner - temp folder:"
  DbgStrW offset cTmpDir

  invoke TestRoutines
  invoke TestRegisterPreservation
  invoke TestTableBasics
  invoke TestHeaderValidation
  invoke TestFieldTypes
  invoke TestRecordOps
  invoke TestRecordCache
  invoke TestPack
  invoke TestZap
  invoke TestIndexOrder
  invoke TestIndexSeek
  invoke TestIndexReopen
  invoke TestPackWithIndex
  invoke TestIndexStress
  invoke TestMemo
  invoke TestMemoTable
  invoke TestQuery
  invoke TestRelIndex
  invoke TestDbFrontDoor
  invoke TestDbCascades
  invoke TestDbTransactions
  invoke TestDbRecovery
  invoke TestDbRegisters

  DbgLine2
  DbgDec dTestsPassed, "Tests passed"
  DbgDec dTestsFailed, "Tests failed"
  invoke wsprintfA, addr bSummary, $OfsCStrA("SUMMARY Passed: %u Failed: %u"), \
                    dTestsPassed, dTestsFailed
  invoke LogLine, addr bSummary
  .if dTestsFailed == 0
    DbgText "ALL DATABASE TESTS PASSED"
  .else
    DbgWarning "SOME DATABASE TESTS FAILED - search for FAIL above"
  .endif
  ret
RunAllDatabaseTests endp
