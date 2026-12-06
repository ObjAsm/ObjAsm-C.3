; ==================================================================================================
; Title:      Test_Error.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Errors and exceptions.
; Version:    See ObjMemTest.asm
; ==================================================================================================


ERR_MSG_CHARS equ 512                                   ;Message buffer size in chars
ERR_NERR_NET_NOT_STARTED equ 2102                       ;NERR_NetNotStarted (NetMsg.dll)

.code
TestErrorFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local cMsgA1[ERR_MSG_CHARS]:BYTE                      ;ANSI message buffer (proc under test)
  local cMsgA2[ERR_MSG_CHARS]:BYTE                      ;ANSI message buffer (reference)
  local cMsgW1[ERR_MSG_CHARS]:WORD                      ;WIDE message buffer (proc under test)
  local cMsgW2[ERR_MSG_CHARS]:WORD                      ;WIDE message buffer (reference)
  local hLib:HANDLE, dRet:DWORD

  DbgText "Test group: Errors and exceptions"
  DbgLine

; ==================================================================================================
; Err2StrA / Err2StrW  (system error code -> FormatMessage text)
;   The OS language may vary => compare with a direct FormatMessage call instead of fixed text.
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): (32 bit) Err2StrW clears only 1 BYTE of the buffer => test 4 fails for an unknown code.
  ;ERROR_FILE_NOT_FOUND
  invoke MemFillB, addr cMsgA1, ERR_MSG_CHARS, "#"
  CheckProc <invoke Err2StrA, ERROR_FILE_NOT_FOUND, addr cMsgA1, ERR_MSG_CHARS>, <Err2StrA>
  invoke FormatMessageA, FORMAT_MESSAGE_FROM_SYSTEM, 0, ERROR_FILE_NOT_FOUND, 0, \
                         addr cMsgA2, ERR_MSG_CHARS, 0
  invoke StrCompA, addr cMsgA1, addr cMsgA2
  TestAssert <eax == 0>, <Err2StrA test 1>
  invoke StrLengthA, addr cMsgA1
  TestAssert <eax !> 0>, <Err2StrA test 2>
  ;ERROR_ACCESS_DENIED
  CheckProc <invoke Err2StrA, ERROR_ACCESS_DENIED, addr cMsgA1, ERR_MSG_CHARS>, <Err2StrA>
  invoke FormatMessageA, FORMAT_MESSAGE_FROM_SYSTEM, 0, ERROR_ACCESS_DENIED, 0, \
                         addr cMsgA2, ERR_MSG_CHARS, 0
  invoke StrCompA, addr cMsgA1, addr cMsgA2
  TestAssert <eax == 0>, <Err2StrA test 3>
  ;Unknown code => empty string
  invoke MemFillB, addr cMsgA1, ERR_MSG_CHARS, "#"
  CheckProc <invoke Err2StrA, 0DEADBEEFh, addr cMsgA1, ERR_MSG_CHARS>, <Err2StrA>
  movzx eax, BYTE ptr [cMsgA1]
  TestAssert <eax == 0>, <Err2StrA test 4>
  ;NULL buffer is ignored
  ;Was LIBRARY BUG (fixed): the 32-bit version had no NULL check
  CheckProc <invoke Err2StrA, ERROR_FILE_NOT_FOUND, NULL, ERR_MSG_CHARS>, <Err2StrA>
  TestPass "Err2StrA test 5: Pass"

  invoke MemFillB, addr cMsgW1, 2*ERR_MSG_CHARS, "#"
  CheckProc <invoke Err2StrW, ERROR_FILE_NOT_FOUND, addr cMsgW1, ERR_MSG_CHARS>, <Err2StrW>
  invoke FormatMessageW, FORMAT_MESSAGE_FROM_SYSTEM, 0, ERROR_FILE_NOT_FOUND, 0, \
                         addr cMsgW2, ERR_MSG_CHARS, 0
  invoke StrCompW, addr cMsgW1, addr cMsgW2
  TestAssert <eax == 0>, <Err2StrW test 1>
  invoke StrLengthW, addr cMsgW1
  TestAssert <eax !> 0>, <Err2StrW test 2>
  ;A and W versions return the same number of characters
  mov dRet, eax
  invoke Err2StrA, ERROR_FILE_NOT_FOUND, addr cMsgA1, ERR_MSG_CHARS
  invoke StrLengthA, addr cMsgA1
  TestAssert <eax == dRet>, <Err2StrW test 3>
  invoke MemFillB, addr cMsgW1, 2*ERR_MSG_CHARS, "#"
  CheckProc <invoke Err2StrW, 0DEADBEEFh, addr cMsgW1, ERR_MSG_CHARS>, <Err2StrW>
  movzx eax, WORD ptr [cMsgW1]
  TestAssert <eax == 0>, <Err2StrW test 4>
  CheckProc <invoke Err2StrW, ERROR_FILE_NOT_FOUND, NULL, ERR_MSG_CHARS>, <Err2StrW>
  TestPass "Err2StrW test 5: Pass"

  DbgLine

; ==================================================================================================
; NetErr2StrA / NetErr2StrW  (network error code -> text from NetMsg.dll or system)
; ==================================================================================================
  ;Reference text using the same message sources
  m2z BYTE ptr [cMsgA2]
  invoke LoadLibraryExA, $OfsCStrA("NetMsg.dll"), 0, LOAD_LIBRARY_AS_DATAFILE
  mov hLib, xax
  .if xax != 0
    invoke FormatMessageA, FORMAT_MESSAGE_FROM_HMODULE or FORMAT_MESSAGE_FROM_SYSTEM, hLib, \
                           ERR_NERR_NET_NOT_STARTED, 0, addr cMsgA2, ERR_MSG_CHARS, 0
    invoke FormatMessageW, FORMAT_MESSAGE_FROM_HMODULE or FORMAT_MESSAGE_FROM_SYSTEM, hLib, \
                           ERR_NERR_NET_NOT_STARTED, 0, addr cMsgW2, ERR_MSG_CHARS, 0
    invoke FreeLibrary, hLib
  .endif
  CheckProc <invoke NetErr2StrA, ERR_NERR_NET_NOT_STARTED, addr cMsgA1, ERR_MSG_CHARS>, <NetErr2StrA>
  mov dRet, eax
  TestAssert <dRet !> 0>, <NetErr2StrA test 1>
  invoke StrLengthA, addr cMsgA1
  TestAssert <eax == dRet>, <NetErr2StrA test 2>
  invoke StrCompA, addr cMsgA1, addr cMsgA2
  TestAssert <eax == 0>, <NetErr2StrA test 3>
  ;System error codes are also resolved (FORMAT_MESSAGE_FROM_SYSTEM)
  CheckProc <invoke NetErr2StrA, ERROR_FILE_NOT_FOUND, addr cMsgA1, ERR_MSG_CHARS>, <NetErr2StrA>
  TestAssert <eax !> 0>, <NetErr2StrA test 4>
  ;Unknown code => 0 and empty string
  CheckProc <invoke NetErr2StrA, 0DEADBEEFh, addr cMsgA1, ERR_MSG_CHARS>, <NetErr2StrA>
  mov dRet, eax
  movzx ecx, BYTE ptr [cMsgA1]
  TestAssert <(dRet == 0) && (ecx == 0)>, <NetErr2StrA test 5>

  CheckProc <invoke NetErr2StrW, ERR_NERR_NET_NOT_STARTED, addr cMsgW1, ERR_MSG_CHARS>, <NetErr2StrW>
  mov dRet, eax
  TestAssert <dRet !> 0>, <NetErr2StrW test 1>
  invoke StrLengthW, addr cMsgW1
  TestAssert <eax == dRet>, <NetErr2StrW test 2>
  invoke StrCompW, addr cMsgW1, addr cMsgW2
  TestAssert <eax == 0>, <NetErr2StrW test 3>
  CheckProc <invoke NetErr2StrW, 0DEADBEEFh, addr cMsgW1, ERR_MSG_CHARS>, <NetErr2StrW>
  mov dRet, eax
  movzx ecx, WORD ptr [cMsgW1]
  TestAssert <(dRet == 0) && (ecx == 0)>, <NetErr2StrW test 4>

  DbgLine

; ==================================================================================================
; DllErr2StrA / DllErr2StrW  (error code -> text from a given DLL message table or system)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): (32 bit) DllErr2StrA calls the neutral (WIDE) LoadLibraryEx with an ANSI name => no text.
  ;Same DLL as NetErr2Str => same text
  invoke MemFillB, addr cMsgA1, ERR_MSG_CHARS, "#"
  CheckProc <invoke DllErr2StrA, ERR_NERR_NET_NOT_STARTED, addr cMsgA1, ERR_MSG_CHARS, \
                                 $OfsCStrA("NetMsg.dll")>, <DllErr2StrA>
  invoke StrCompA, addr cMsgA1, addr cMsgA2
  TestAssert <eax == 0>, <DllErr2StrA test 1>
  invoke StrLengthA, addr cMsgA1
  TestAssert <eax !> 0>, <DllErr2StrA test 2>
  ;Non existing DLL => empty string
  invoke MemFillB, addr cMsgA1, ERR_MSG_CHARS, "#"
  CheckProc <invoke DllErr2StrA, ERROR_FILE_NOT_FOUND, addr cMsgA1, ERR_MSG_CHARS, \
                                 $OfsCStrA("ObjMemTest_NoSuch.dll")>, <DllErr2StrA>
  movzx eax, BYTE ptr [cMsgA1]
  TestAssert <eax == 0>, <DllErr2StrA test 3>

  invoke MemFillB, addr cMsgW1, 2*ERR_MSG_CHARS, "#"
  CheckProc <invoke DllErr2StrW, ERR_NERR_NET_NOT_STARTED, addr cMsgW1, ERR_MSG_CHARS, \
                                 $OfsCStrW("NetMsg.dll")>, <DllErr2StrW>
  invoke StrCompW, addr cMsgW1, addr cMsgW2
  TestAssert <eax == 0>, <DllErr2StrW test 1>
  invoke StrLengthW, addr cMsgW1
  TestAssert <eax !> 0>, <DllErr2StrW test 2>
  invoke MemFillB, addr cMsgW1, 2*ERR_MSG_CHARS, "#"
  CheckProc <invoke DllErr2StrW, ERROR_FILE_NOT_FOUND, addr cMsgW1, ERR_MSG_CHARS, \
                                 $OfsCStrW("ObjMemTest_NoSuch.dll")>, <DllErr2StrW>
  movzx eax, WORD ptr [cMsgW1]
  TestAssert <eax == 0>, <DllErr2StrW test 3>

  DbgLine

; ==================================================================================================
; GetExceptionStrA / GetExceptionStrW  (exception code -> constant name)
; ==================================================================================================
  CheckProc <invoke GetExceptionStrA, EXCEPTION_ACCESS_VIOLATION>, <GetExceptionStrA>
  invoke StrCompA, xax, $OfsCStrA("EXCEPTION_ACCESS_VIOLATION")
  TestAssert <eax == 0>, <GetExceptionStrA test 1>
  CheckProc <invoke GetExceptionStrA, EXCEPTION_INT_DIVIDE_BY_ZERO>, <GetExceptionStrA>
  invoke StrCompA, xax, $OfsCStrA("EXCEPTION_INT_DIVIDE_BY_ZERO")
  TestAssert <eax == 0>, <GetExceptionStrA test 2>
  CheckProc <invoke GetExceptionStrA, EXCEPTION_BREAKPOINT>, <GetExceptionStrA>
  invoke StrCompA, xax, $OfsCStrA("EXCEPTION_BREAKPOINT")
  TestAssert <eax == 0>, <GetExceptionStrA test 3>
  CheckProc <invoke GetExceptionStrA, EXCEPTION_SINGLE_STEP>, <GetExceptionStrA>
  invoke StrCompA, xax, $OfsCStrA("EXCEPTION_SINGLE_STEP")
  TestAssert <eax == 0>, <GetExceptionStrA test 4>
  CheckProc <invoke GetExceptionStrA, 0>, <GetExceptionStrA>
  invoke StrCompA, xax, $OfsCStrA("UNKNOWN_EXCEPTION")
  TestAssert <eax == 0>, <GetExceptionStrA test 5>
  CheckProc <invoke GetExceptionStrA, 0E06D7363h>, <GetExceptionStrA>   ;C++ exception
  invoke StrCompA, xax, $OfsCStrA("UNKNOWN_EXCEPTION")
  TestAssert <eax == 0>, <GetExceptionStrA test 6>

  CheckProc <invoke GetExceptionStrW, EXCEPTION_ACCESS_VIOLATION>, <GetExceptionStrW>
  invoke StrCompW, xax, $OfsCStrW("EXCEPTION_ACCESS_VIOLATION")
  TestAssert <eax == 0>, <GetExceptionStrW test 1>
  CheckProc <invoke GetExceptionStrW, EXCEPTION_FLT_DIVIDE_BY_ZERO>, <GetExceptionStrW>
  invoke StrCompW, xax, $OfsCStrW("EXCEPTION_FLT_DIVIDE_BY_ZERO")
  TestAssert <eax == 0>, <GetExceptionStrW test 2>
  CheckProc <invoke GetExceptionStrW, EXCEPTION_ILLEGAL_INSTRUCTION>, <GetExceptionStrW>
  invoke StrCompW, xax, $OfsCStrW("EXCEPTION_ILLEGAL_INSTRUCTION")
  TestAssert <eax == 0>, <GetExceptionStrW test 3>
  CheckProc <invoke GetExceptionStrW, 12345678h>, <GetExceptionStrW>
  invoke StrCompW, xax, $OfsCStrW("UNKNOWN_EXCEPTION")
  TestAssert <eax == 0>, <GetExceptionStrW test 4>

  DbgLine

; ==================================================================================================
; Procedures not called (process-wide side effects, runtime callbacks, UI or non-Windows)
; ==================================================================================================
  ; skipped: SetExceptionMessageA/W install a process-wide unhandled exception filter
  ;          (SetUnhandledExceptionFilter) that shows a MessageBox on a crash.
  TestSkip "SetExceptionMessageA: skipped - installs a global unhandled exception filter"
  TestSkip "SetExceptionMessageW: skipped - installs a global unhandled exception filter"
  ; skipped: EHandler is a language-specific SEH handler; it needs a real DISPATCHER_CONTEXT and
  ;          may call RtlUnwindEx or ExitProcess.
  TestSkip "EHandler: skipped - SEH language handler, only callable by the OS dispatcher"
  ; skipped: StkGrdCallback shows a modal MessageBox and may call ExitProcess.
  TestSkip "StkGrdCallback: skipped - shows a modal MessageBox / may exit the process"
  ; skipped: ErrorMessageBoxA/W show a MessageBox (user interaction).
  TestSkip "ErrorMessageBoxA: skipped - user interaction (MessageBox)"
  TestSkip "ErrorMessageBoxW: skipped - user interaction (MessageBox)"
  ; skipped: UefiGetErrStrA/W are UEFI-only procedures.
  TestSkip "UefiGetErrStrA: skipped - UEFI only"
  TestSkip "UefiGetErrStrW: skipped - UEFI only"

  DbgLine

  ret
TestErrorFunctions endp
