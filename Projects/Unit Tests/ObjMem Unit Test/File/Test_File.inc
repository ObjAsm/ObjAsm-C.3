; ==================================================================================================
; Title:      Test_File.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Files, paths and shell.
; Version:    See ObjMemTest.asm
; Note:       All files and folders are created below %TEMP%\ObjMemTest_File and deleted at the end.
; ==================================================================================================


;PathSegmentsToEnvVarsA/W use a SortedDataCollection internally (TPL_OA_SortedDataCollection must be
;available at link time).
MakeObjects Collection, DataCollection, SortedCollection, SortedDataCollection

TF_BIG_LINES equ 1000                                  ;Lines in the multi-buffer GetFileLines test
TF_BIG_LINE_LEN equ 5                                   ;"abc", CR, LF

.const
TF_Lines1 BYTE "ab", 13, 10, "cd", 13, 10, "ef"                         ;10 bytes, 3 lines
TF_Lines2 BYTE "a", 13, 10, "b", 13, 10, "c", 13, 10, "d", 13, 10, "e"  ;13 bytes, 5 lines
TF_Lines3 BYTE "ab", 13, 10                                             ;4 bytes, 1 line
TF_Hello  BYTE "hello"


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  TF_WriteFileA
; Purpose:    Helper: create (or overwrite) a file with the given content.
; Arguments:  Arg1: -> ANSI file name.
;             Arg2: -> Data.
;             Arg3: Data size in bytes.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

TF_WriteFileA proc pFileName:POINTER, pData:POINTER, dSize:DWORD
  local hFile:HANDLE, dWritten:DWORD

  invoke CreateFileA, pFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL
  .if xax != INVALID_HANDLE_VALUE
    mov hFile, xax
    invoke WriteFile, hFile, pData, dSize, addr dWritten, NULL
    invoke CloseHandle, hFile
    mov eax, TRUE
  .else
    xor eax, eax
  .endif
  ret
TF_WriteFileA endp

; --------------------------------------------------------------------------------------------------
; Procedure:  TF_PathA / TF_PathW
; Purpose:    Helper: pDest = pBase + pSuffix.

TF_PathA proc pDest:POINTER, pBase:POINTER, pSuffix:POINTER
  invoke StrCopyA, pDest, pBase
  invoke StrCatA, pDest, pSuffix
  ret
TF_PathA endp

TF_PathW proc pDest:POINTER, pBase:POINTER, pSuffix:POINTER
  invoke StrCopyW, pDest, pBase
  invoke StrCatW, pDest, pSuffix
  ret
TF_PathW endp

TestFileFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local cBaseA[MAX_PATH]:BYTE                           ;%TEMP%\ObjMemTest_File
  local cPathA[MAX_PATH]:BYTE
  local cPath2A[MAX_PATH]:BYTE
  local cListA[2*MAX_PATH]:BYTE                         ;Path list for FindFileA
  local cBaseW[MAX_PATH]:WORD
  local cPathW[MAX_PATH]:WORD
  local cPath2W[MAX_PATH]:WORD
  local cListW[2*MAX_PATH]:WORD                         ;Path list for FindFileW
  local hFile:HANDLE, dCount:DWORD, dRet:DWORD

  DbgText "Test group: Files, paths and shell"
  DbgLine

  ;Setup: test folder and files
  invoke GetTempPathA, MAX_PATH, addr cBaseA
  invoke StrCatA, addr cBaseA, $OfsCStrA("ObjMemTest_File")
  invoke GetTempPathW, MAX_PATH, addr cBaseW
  invoke StrCatW, addr cBaseW, $OfsCStrW("ObjMemTest_File")
  invoke CreateDirectoryA, addr cBaseA, NULL
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\sub")
  invoke CreateDirectoryA, addr cPathA, NULL
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\a.txt")
  invoke TF_WriteFileA, addr cPathA, offset TF_Hello, sizeof TF_Hello
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\sub\b.txt")
  invoke TF_WriteFileA, addr cPathA, offset TF_Hello, sizeof TF_Hello

; ==================================================================================================
; FileExistA / FileExistW
; ==================================================================================================
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\a.txt")
  CheckProc <invoke FileExistA, addr cPathA>, <FileExistA>
  TestAssert <eax == TRUE>, <FileExistA test 1>
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\nope.txt")
  CheckProc <invoke FileExistA, addr cPathA>, <FileExistA>
  TestAssert <eax == FALSE>, <FileExistA test 2>
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\sub\b.txt")
  CheckProc <invoke FileExistA, addr cPathA>, <FileExistA>
  TestAssert <eax == TRUE>, <FileExistA test 3>
  CheckProc <invoke FileExistA, offset szEmpty>, <FileExistA>
  TestAssert <eax == FALSE>, <FileExistA test 4>

  invoke TF_PathW, addr cPathW, addr cBaseW, $OfsCStrW("\a.txt")
  CheckProc <invoke FileExistW, addr cPathW>, <FileExistW>
  TestAssert <eax == TRUE>, <FileExistW test 1>
  invoke TF_PathW, addr cPathW, addr cBaseW, $OfsCStrW("\nope.txt")
  CheckProc <invoke FileExistW, addr cPathW>, <FileExistW>
  TestAssert <eax == FALSE>, <FileExistW test 2>

  DbgLine

; ==================================================================================================
; FindFileA / FindFileW  (search a file in a ZTC-terminated list of paths, wildcards recurse)
; ==================================================================================================
  ;Plain path list with one entry
  invoke StrCopyA, addr cListA, addr cBaseA
  invoke StrEndA, addr cListA
  mov BYTE ptr [xax + 1], 0                             ;End of list
  invoke MemFillB, addr cPathA, MAX_PATH, "#"
  CheckProc <invoke FindFileA, $OfsCStrA("a.txt"), addr cListA, addr cPathA>, <FindFileA>
  mov dRet, eax
  invoke TF_PathA, addr cPath2A, addr cBaseA, $OfsCStrA("\a.txt")
  invoke StrICompA, addr cPathA, addr cPath2A
  TestAssert <eax == 0>, <FindFileA test 1>
  invoke StrLengthA, addr cPathA
  TestAssert <eax == dRet>, <FindFileA test 2>
  ;Not found
  CheckProc <invoke FindFileA, $OfsCStrA("zzz.txt"), addr cListA, addr cPathA>, <FindFileA>
  mov dRet, eax
  movzx ecx, BYTE ptr [cPathA]
  TestAssert <(dRet == 0) && (ecx == 0)>, <FindFileA test 3>
  ;Two paths: first one does not contain the file
  invoke TF_PathA, addr cListA, addr cBaseA, $OfsCStrA("\nodir")
  invoke StrEndA, addr cListA
  lea xcx, [xax + 1]
  mov pTemp, xcx
  invoke TF_PathA, pTemp, addr cBaseA, $OfsCStrA("\sub")
  invoke StrEndA, pTemp
  mov BYTE ptr [xax + 1], 0                             ;End of list
  CheckProc <invoke FindFileA, $OfsCStrA("b.txt"), addr cListA, addr cPathA>, <FindFileA>
  mov dRet, eax
  invoke TF_PathA, addr cPath2A, addr cBaseA, $OfsCStrA("\sub\b.txt")
  invoke StrICompA, addr cPathA, addr cPath2A
  TestAssert <(eax == 0) && (dRet !> 0)>, <FindFileA test 4>
  ;Wildcard: recurse into the sub folders
  invoke TF_PathA, addr cListA, addr cBaseA, $OfsCStrA("\*")
  invoke StrEndA, addr cListA
  mov BYTE ptr [xax + 1], 0
  CheckProc <invoke FindFileA, $OfsCStrA("b.txt"), addr cListA, addr cPathA>, <FindFileA>
  mov dRet, eax
  invoke FileExistA, addr cPathA
  TestAssert <(eax == TRUE) && (dRet !> 0)>, <FindFileA test 5>
  invoke StrEndA, addr cPathA
  sub xax, 10
  invoke StrICompA, xax, $OfsCStrA("\sub\b.txt")
  TestAssert <eax == 0>, <FindFileA test 6>
  ;NULL arguments
  CheckProc <invoke FindFileA, NULL, addr cListA, addr cPathA>, <FindFileA>
  TestAssert <eax == 0>, <FindFileA test 7>
  CheckProc <invoke FindFileA, $OfsCStrA("a.txt"), addr cListA, NULL>, <FindFileA>
  TestAssert <eax == 0>, <FindFileA test 8>

  ;WIDE
  invoke StrCopyW, addr cListW, addr cBaseW
  invoke StrEndW, addr cListW
  mov WORD ptr [xax + 2], 0
  invoke MemFillB, addr cPathW, 2*MAX_PATH, "#"
  CheckProc <invoke FindFileW, $OfsCStrW("a.txt"), addr cListW, addr cPathW>, <FindFileW>
  mov dRet, eax
  invoke TF_PathW, addr cPath2W, addr cBaseW, $OfsCStrW("\a.txt")
  invoke StrICompW, addr cPathW, addr cPath2W
  ; Was LIBRARY BUG (fixed): ??SearchInDir (FindFile_TX.inc) appends the file name with StrCopyA also in
  ;               the WIDE build, so only the first character of a WIDE file name is copied.
  TestAssert <eax == 0>, <FindFileW test 1>
  invoke StrLengthW, addr cPathW
  TestAssert <eax == dRet>, <FindFileW test 2>
  CheckProc <invoke FindFileW, $OfsCStrW("zzz.txt"), addr cListW, addr cPathW>, <FindFileW>
  mov dRet, eax
  movzx ecx, WORD ptr [cPathW]
  TestAssert <(dRet == 0) && (ecx == 0)>, <FindFileW test 3>
  invoke TF_PathW, addr cListW, addr cBaseW, $OfsCStrW("\*")
  invoke StrEndW, addr cListW
  mov WORD ptr [xax + 2], 0
  CheckProc <invoke FindFileW, $OfsCStrW("b.txt"), addr cListW, addr cPathW>, <FindFileW>
  mov dRet, eax
  invoke FileExistW, addr cPathW
  ; Was LIBRARY BUG (fixed): same StrCopyA issue as in FindFileW test 1.
  TestAssert <(eax == TRUE) && (dRet !> 0)>, <FindFileW test 4>

  DbgLine

; ==================================================================================================
; CreatePathA / CreatePathW  (create all missing folders of a path)
; ==================================================================================================
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\cp\x\y")
  CheckProc <invoke CreatePathA, addr cPathA>, <CreatePathA>
  invoke GetFileAttributesA, addr cPathA
  .if eax != INVALID_FILE_ATTRIBUTES
    and eax, FILE_ATTRIBUTE_DIRECTORY
  .else
    xor eax, eax
  .endif
  TestAssert <eax == FILE_ATTRIBUTE_DIRECTORY>, <CreatePathA test 1>
  ;Already existing path
  CheckProc <invoke CreatePathA, addr cPathA>, <CreatePathA>
  invoke GetFileAttributesA, addr cPathA
  TestAssert <eax !< INVALID_FILE_ATTRIBUTES>, <CreatePathA test 2>
  ;Cleanup
  invoke RemoveDirectoryA, addr cPathA
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\cp\x")
  invoke RemoveDirectoryA, addr cPathA
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\cp")
  invoke RemoveDirectoryA, addr cPathA

  invoke TF_PathW, addr cPathW, addr cBaseW, $OfsCStrW("\cpw\x\y")
  CheckProc <invoke CreatePathW, addr cPathW>, <CreatePathW>
  invoke GetFileAttributesW, addr cPathW
  .if eax != INVALID_FILE_ATTRIBUTES
    and eax, FILE_ATTRIBUTE_DIRECTORY
  .else
    xor eax, eax
  .endif
  TestAssert <eax == FILE_ATTRIBUTE_DIRECTORY>, <CreatePathW test 1>
  invoke RemoveDirectoryW, addr cPathW
  invoke TF_PathW, addr cPathW, addr cBaseW, $OfsCStrW("\cpw\x")
  invoke RemoveDirectoryW, addr cPathW
  invoke TF_PathW, addr cPathW, addr cBaseW, $OfsCStrW("\cpw")
  invoke RemoveDirectoryW, addr cPathW

  DbgLine

; ==================================================================================================
; GetFileLinesA  (array of line end offsets of a CRLF text file)
; ==================================================================================================
  ;3 lines, the last one without CRLF
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\Lines1.txt")
  invoke TF_WriteFileA, addr cPathA, offset TF_Lines1, sizeof TF_Lines1
  invoke CreateFileA, addr cPathA, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, \
                      FILE_ATTRIBUTE_NORMAL, NULL
  mov hFile, xax
  CheckProc <invoke GetFileLinesA, hFile>, <GetFileLinesA>
  mov dCount, eax
  mov pTemp, xcx
  invoke CloseHandle, hFile
  TestAssert <dCount == 3>, <GetFileLinesA test 1>
  mov xcx, pTemp
  .if xcx != NULL
    .if (DWORD ptr [xcx] == 4) && (DWORD ptr [xcx + 4] == 8) && (DWORD ptr [xcx + 8] == 10)
      TestPass "GetFileLinesA test 2: Pass"
    .else
      TestFail "GetFileLinesA test 2: FAIL"
    .endif
    MemFree pTemp
  .else
    TestFail "GetFileLinesA test 2: FAIL"
  .endif

  ;5 lines, 13 bytes (size mod 8 = 5)
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\Lines2.txt")
  invoke TF_WriteFileA, addr cPathA, offset TF_Lines2, sizeof TF_Lines2
  invoke CreateFileA, addr cPathA, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, \
                      FILE_ATTRIBUTE_NORMAL, NULL
  mov hFile, xax
  CheckProc <invoke GetFileLinesA, hFile>, <GetFileLinesA>
  mov dCount, eax
  mov pTemp, xcx
  invoke CloseHandle, hFile
  ; Was LIBRARY BUG (fixed): GetFileLines_AX.inc masks the tail with "and eax, $Log2(sizeof(QWORD))" (= 3)
  ;               instead of sizeof(QWORD) - 1 (= 7). For 13 bytes the mask keeps only 1 of the
  ;               5 tail bytes, so the CR at offset 10 is lost (4 lines instead of 5).
  TestAssert <dCount == 5>, <GetFileLinesA test 3>
  mov xcx, pTemp
  .if xcx != NULL
    .if (DWORD ptr [xcx] == 3) && (DWORD ptr [xcx + 4] == 6) && (DWORD ptr [xcx + 8] == 9) && \
        (DWORD ptr [xcx + 12] == 12) && (DWORD ptr [xcx + 16] == 13)
      TestPass "GetFileLinesA test 4: Pass"
    .else
      TestFail "GetFileLinesA test 4: FAIL"
    .endif
    MemFree pTemp
  .else
    TestFail "GetFileLinesA test 4: FAIL"
  .endif

  ;1 line terminated with CRLF => no extra line
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\Lines3.txt")
  invoke TF_WriteFileA, addr cPathA, offset TF_Lines3, sizeof TF_Lines3
  invoke CreateFileA, addr cPathA, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, \
                      FILE_ATTRIBUTE_NORMAL, NULL
  mov hFile, xax
  CheckProc <invoke GetFileLinesA, hFile>, <GetFileLinesA>
  mov dCount, eax
  mov pTemp, xcx
  invoke CloseHandle, hFile
  TestAssert <dCount == 1>, <GetFileLinesA test 5>
  mov xcx, pTemp
  .if xcx != NULL
    mov eax, DWORD ptr [xcx]
    TestAssert <eax == 4>, <GetFileLinesA test 6>
    MemFree pTemp
  .else
    TestFail "GetFileLinesA test 6: FAIL"
  .endif

  ;1000 lines of 5 bytes = 5000 bytes (more than the internal 4096 byte read buffer)
  MemAlloc TF_BIG_LINES*TF_BIG_LINE_LEN
  mov pTemp, xax
  .if xax != NULL
    mov xcx, xax
    xor edx, edx
    .while edx < TF_BIG_LINES
      mov DWORD ptr [xcx], 0D636261h                    ;"abc", CR
      mov BYTE ptr [xcx + 4], 10                        ;LF
      add xcx, TF_BIG_LINE_LEN
      inc edx
    .endw
    invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\Lines4.txt")
    invoke TF_WriteFileA, addr cPathA, pTemp, TF_BIG_LINES*TF_BIG_LINE_LEN
    MemFree pTemp
  .endif
  invoke CreateFileA, addr cPathA, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, \
                      FILE_ATTRIBUTE_NORMAL, NULL
  mov hFile, xax
  CheckProc <invoke GetFileLinesA, hFile>, <GetFileLinesA>
  mov dCount, eax
  mov pTemp, xcx
  invoke CloseHandle, hFile
  TestAssert <dCount == TF_BIG_LINES>, <GetFileLinesA test 7>
  mov xcx, pTemp
  .if xcx != NULL
    .if (DWORD ptr [xcx] == 5) && (DWORD ptr [xcx + 4*(TF_BIG_LINES - 1)] == 5000)
      TestPass "GetFileLinesA test 8: Pass"
    .else
      TestFail "GetFileLinesA test 8: FAIL"
    .endif
    MemFree pTemp
  .else
    TestFail "GetFileLinesA test 8: FAIL"
  .endif

  ;Invalid handle => 0, NULL
  CheckProc <invoke GetFileLinesA, INVALID_HANDLE_VALUE>, <GetFileLinesA>
  TestAssert <(eax == 0) && (xcx == NULL)>, <GetFileLinesA test 9>
  ; Note: an empty file is not tested. With dBytesRead == 0 on the first read, the proc reads
  ;       [pBufferEnd - 1] from an uninitialized local (Was LIBRARY BUG (fixed): undefined behaviour).

  DbgLine

; ==================================================================================================
; ShortToLongPathNameA  (expand 8.3 path segments containing "~")
; ==================================================================================================
  ;No "~" => unchanged copy
  CheckProc <invoke ShortToLongPathNameA, $OfsCStrA("C:\ObjMemTest\NoTilde\file.txt")>, <ShortToLongPathNameA>
  mov pTemp, xax
  .if xax != NULL
    invoke StrCompA, pTemp, $OfsCStrA("C:\ObjMemTest\NoTilde\file.txt")
    TestAssert <eax == 0>, <ShortToLongPathNameA test 1>
    invoke StrDisposeA, pTemp
  .else
    TestFail "ShortToLongPathNameA test 1: FAIL"
  .endif

  ;Real short path (only if 8.3 names are generated on this volume)
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\LongDirectoryName12345")
  invoke CreateDirectoryA, addr cPathA, NULL
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\LongDirectoryName12345\LongFileName12345.txt")
  invoke TF_WriteFileA, addr cPathA, offset TF_Hello, sizeof TF_Hello
  m2z BYTE ptr [cListA]
  invoke GetShortPathNameA, addr cPathA, addr cListA, MAX_PATH
  invoke StrLScanA, addr cListA, "~"
  .if xax != NULL
    invoke GetLongPathNameA, addr cListA, addr cPath2A, MAX_PATH
    ; Was LIBRARY BUG (fixed): ShortToLongPathNameA.asm does not set TARGET_STR_TYPE = STR_TYPE_ANSI, so the
    ;               generic FindFirstFile / WIN32_FIND_DATA resolve to the WIDE (default) versions
    ;               while ANSI buffers are passed; the FindFirstFile result is not checked either.
    ;               Observed result: "C:..." instead of the long path.
    CheckProc <invoke ShortToLongPathNameA, addr cListA>, <ShortToLongPathNameA>
    mov pTemp, xax
    .if xax != NULL
      invoke StrICompA, pTemp, addr cPath2A
      TestAssert <eax == 0>, <ShortToLongPathNameA test 2>
      invoke StrDisposeA, pTemp
    .else
      TestFail "ShortToLongPathNameA test 2: FAIL"
    .endif
  .else
    DbgText "ShortToLongPathNameA test 2: not run - no 8.3 names on this volume"
  .endif
  invoke DeleteFileA, addr cPathA
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\LongDirectoryName12345")
  invoke RemoveDirectoryA, addr cPathA

  DbgLine

; ==================================================================================================
; PathSegmentsToEnvVarsA / PathSegmentsToEnvVarsW  (replace path segments by %ENVVAR%)
;   A private process-scope variable with a long unique value is used, so it wins over any other.
; ==================================================================================================
  invoke SetEnvironmentVariableA, $OfsCStrA("OBJMEMTEST_PSV"), $OfsCStrA("C:\ObjMemTestPsv\Very\Long\Unique\Path\X")

  CheckProc <invoke PathSegmentsToEnvVarsA, $OfsCStrA("C:\ObjMemTestPsv\Very\Long\Unique\Path\X\file.txt")>, <PathSegmentsToEnvVarsA>
  mov pTemp, xax
  invoke StrCompA, pTemp, $OfsCStrA("%OBJMEMTEST_PSV%\file.txt")
  TestAssert <eax == 0>, <PathSegmentsToEnvVarsA test 1>
  invoke StrDisposeA, pTemp
  ;Case insensitive, value at the end of the string
  CheckProc <invoke PathSegmentsToEnvVarsA, $OfsCStrA("c:\objmemtestpsv\very\long\unique\path\x")>, <PathSegmentsToEnvVarsA>
  mov pTemp, xax
  invoke StrCompA, pTemp, $OfsCStrA("%OBJMEMTEST_PSV%")
  TestAssert <eax == 0>, <PathSegmentsToEnvVarsA test 2>
  invoke StrDisposeA, pTemp
  ;Partial segment must not match
  CheckProc <invoke PathSegmentsToEnvVarsA, $OfsCStrA("C:\ObjMemTestPsv\Very\Long\Unique\Path\XY\f")>, <PathSegmentsToEnvVarsA>
  mov pTemp, xax
  invoke StrCompA, pTemp, $OfsCStrA("C:\ObjMemTestPsv\Very\Long\Unique\Path\XY\f")
  TestAssert <eax == 0>, <PathSegmentsToEnvVarsA test 3>
  invoke StrDisposeA, pTemp
  ;Quoted path, terminated by '"'
  CheckProc <invoke PathSegmentsToEnvVarsA, $OfsCStrA(34, "C:\ObjMemTestPsv\Very\Long\Unique\Path\X", 34)>, <PathSegmentsToEnvVarsA>
  mov pTemp, xax
  invoke StrCompA, pTemp, $OfsCStrA(34, "%OBJMEMTEST_PSV%", 34)
  TestAssert <eax == 0>, <PathSegmentsToEnvVarsA test 4>
  invoke StrDisposeA, pTemp
  ;Empty string
  CheckProc <invoke PathSegmentsToEnvVarsA, offset szEmpty>, <PathSegmentsToEnvVarsA>
  mov pTemp, xax
  .if xax != NULL
    movzx eax, BYTE ptr [xax]
    TestAssert <eax == 0>, <PathSegmentsToEnvVarsA test 5>
    invoke StrDisposeA, pTemp
  .else
    TestFail "PathSegmentsToEnvVarsA test 5: FAIL"
  .endif

  CheckProc <invoke PathSegmentsToEnvVarsW, $OfsCStrW("C:\ObjMemTestPsv\Very\Long\Unique\Path\X\file.txt")>, <PathSegmentsToEnvVarsW>
  mov pTemp, xax
  invoke StrCompW, pTemp, $OfsCStrW("%OBJMEMTEST_PSV%\file.txt")
  TestAssert <eax == 0>, <PathSegmentsToEnvVarsW test 1>
  invoke StrDisposeW, pTemp
  CheckProc <invoke PathSegmentsToEnvVarsW, $OfsCStrW("C:\ObjMemTestPsv\Very\Long\Unique\Path\XY\f")>, <PathSegmentsToEnvVarsW>
  mov pTemp, xax
  invoke StrCompW, pTemp, $OfsCStrW("C:\ObjMemTestPsv\Very\Long\Unique\Path\XY\f")
  TestAssert <eax == 0>, <PathSegmentsToEnvVarsW test 2>
  invoke StrDisposeW, pTemp

  invoke SetEnvironmentVariableA, $OfsCStrA("OBJMEMTEST_PSV"), NULL

  DbgLine

; ==================================================================================================
; Procedures not called (they change the system or need user interaction)
; ==================================================================================================
  ; skipped: RegisterFileTypeA/W write to the registry (file associations).
  TestSkip "RegisterFileTypeA: skipped - modifies the registry"
  TestSkip "RegisterFileTypeW: skipped - modifies the registry"
  ; skipped: SetShellAssociationA/W write to the registry.
  TestSkip "SetShellAssociationA: skipped - modifies the registry"
  TestSkip "SetShellAssociationW: skipped - modifies the registry"
  ; skipped: SetShellPerceivedTypeA/W write to the registry.
  TestSkip "SetShellPerceivedTypeA: skipped - modifies the registry"
  TestSkip "SetShellPerceivedTypeW: skipped - modifies the registry"
  ; skipped: PdfViewA/W launch an external viewer.
  TestSkip "PdfViewA: skipped - launches an external application"
  TestSkip "PdfViewW: skipped - launches an external application"

  ;Cleanup
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\a.txt")
  invoke DeleteFileA, addr cPathA
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\sub\b.txt")
  invoke DeleteFileA, addr cPathA
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\Lines1.txt")
  invoke DeleteFileA, addr cPathA
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\Lines2.txt")
  invoke DeleteFileA, addr cPathA
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\Lines3.txt")
  invoke DeleteFileA, addr cPathA
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\Lines4.txt")
  invoke DeleteFileA, addr cPathA
  invoke TF_PathA, addr cPathA, addr cBaseA, $OfsCStrA("\sub")
  invoke RemoveDirectoryA, addr cPathA
  invoke RemoveDirectoryA, addr cBaseA
  invoke GetFileAttributesA, addr cBaseA
  .if eax != INVALID_FILE_ATTRIBUTES
    DbgWarning "Test_File: cleanup of %TEMP%\ObjMemTest_File incomplete"
  .endif

  DbgLine

  ret
TestFileFunctions endp
