; ==================================================================================================
; Title:      Test_DateTime.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Date and time.
; Version:    See ObjMemTest.asm
; ==================================================================================================


.const
;FILETIME values (100 ns ticks since 1601-01-01 00:00:00 UTC)
DT_Hn20000229   QWORD 125963012967890000                ;2000-02-29 12:34:56.789
DT_Hn99991231   QWORD 2650467743999990000               ;9999-12-31 23:59:59.999
DT_HnDuration   QWORD 452967890000                      ;12:34:56.789 as a duration
DT_HnInvalid    QWORD 8000000000000000h                 ;Rejected by FileTimeToSystemTime
DT_HnMax        QWORD 0FFFFFFFFFFFFFFFFh

.code
;Check the absolute difference of two QWORD variables against a tolerance < 2^31; sets dRes
DT_CheckDiff macro VarA:req, VarB:req, Tol:req
  TestDiffQ VarA, VarB
  mov dRes, FALSE
  if TARGET_BITNESS eq 64
    test rax, rax
    .if SIGN?
      neg rax
    .endif
    .if rax < Tol
      mov dRes, TRUE
    .endif
  else
    test edx, edx
    .if SIGN?
      neg edx
      neg eax
      sbb edx, 0
    .endif
    .if edx == 0 && eax < Tol
      mov dRes, TRUE
    .endif
  endif
endm

;Check if VarA > VarB (signed difference of two QWORD variables); sets dRes
DT_CheckGreater macro VarA:req, VarB:req
  TestDiffQ VarA, VarB
  mov dRes, FALSE
  if TARGET_BITNESS eq 64
    .if SQWORD ptr rax > 0
      mov dRes, TRUE
    .endif
  else
    test edx, edx
    .if !SIGN?
      or eax, edx
      .if eax != 0
        mov dRes, TRUE
      .endif
    .endif
  endif
endm

TestDateTimeFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local dRes:DWORD, qVal1:QWORD, qVal2:QWORD, qRet:QWORD, qRef:QWORD
  local Date:DTL_DATE, Time:DTL_TIME, DateTime:DTL_DATETIME

  DbgText "Test group: Date and time"
  DbgLine

; ==================================================================================================
; IsLeapYear  (Gregorian rule)
; ==================================================================================================
  CheckProc <invoke IsLeapYear, 1900>, <IsLeapYear>
  TestAssert <eax == FALSE>, <IsLeapYear test 1>
  CheckProc <invoke IsLeapYear, 2000>, <IsLeapYear>
  TestAssert <eax == TRUE>, <IsLeapYear test 2>
  CheckProc <invoke IsLeapYear, 2024>, <IsLeapYear>
  TestAssert <eax == TRUE>, <IsLeapYear test 3>
  CheckProc <invoke IsLeapYear, 2023>, <IsLeapYear>
  TestAssert <eax == FALSE>, <IsLeapYear test 4>
  CheckProc <invoke IsLeapYear, 2100>, <IsLeapYear>
  TestAssert <eax == FALSE>, <IsLeapYear test 5>
  CheckProc <invoke IsLeapYear, 1600>, <IsLeapYear>
  TestAssert <eax == TRUE>, <IsLeapYear test 6>

  DbgLine

; ==================================================================================================
; GetSysHnsecs  (100 ns ticks since system start = interrupt time)
; ==================================================================================================
  CheckProc <invoke GetSysHnsecs, addr qVal1>, <GetSysHnsecs>
  TestSaveQ qRet
  TestAssertQV qRet, qVal1, <GetSysHnsecs test 1>        ;Return value == stored value
  invoke Sleep, 20
  CheckProc <invoke GetSysHnsecs, NULL>, <GetSysHnsecs>   ;NULL destination is accepted
  TestSaveQ qVal2
  DT_CheckGreater qVal2, qVal1
  TestAssert <dRes == TRUE>, <GetSysHnsecs test 2>        ;Monotonic and advancing
  ;Plausibility: within 60 s of GetTickCount64 (both measure the time since boot)
  invoke GetTickCount64
  TestSaveQ qRef
  mov eax, DWORD ptr [qRef]                               ;qRef = qRef * 10000
  mov ecx, 10000
  mul ecx
  imul ecx, DWORD ptr [qRef + 4]
  add edx, ecx
  mov DWORD ptr [qRef], eax
  mov DWORD ptr [qRef + 4], edx
  DT_CheckDiff qVal2, qRef, 600000000
  TestAssert <dRes == TRUE>, <GetSysHnsecs test 3>

  DbgLine

; ==================================================================================================
; GetSystemMillis  (GetTickCount64)
; ==================================================================================================
  CheckProc <invoke GetSystemMillis, addr qVal1>, <GetSystemMillis>
  TestSaveQ qRet
  TestAssertQV qRet, qVal1, <GetSystemMillis test 1>
  invoke GetTickCount64
  TestSaveQ qRef
  DT_CheckDiff qRef, qVal1, 1000
  TestAssert <dRes == TRUE>, <GetSystemMillis test 2>
  invoke Sleep, 40
  CheckProc <invoke GetSystemMillis, addr qVal2>, <GetSystemMillis>
  DT_CheckGreater qVal2, qVal1
  TestAssert <dRes == TRUE>, <GetSystemMillis test 3>     ;Monotonic

  DbgLine

; ==================================================================================================
; HnsecsToDateTime  (FILETIME -> DTL_DATETIME)
; ==================================================================================================
  CheckProc <invoke HnsecsToDateTime, addr DateTime, offset DT_Hn20000229>, <HnsecsToDateTime>
  TestAssert <eax == TRUE>, <HnsecsToDateTime test 1>
  TestAssert <DateTime.wCalID == CAL_GREGORIAN>, <HnsecsToDateTime test 2>
  TestAssert <DateTime.wYear == 2000>, <HnsecsToDateTime test 3>
  TestAssert <DateTime.wMonth == 2>, <HnsecsToDateTime test 4>
  TestAssert <DateTime.wDay == 29>, <HnsecsToDateTime test 5>
  TestAssert <DateTime.wHour == 12>, <HnsecsToDateTime test 6>
  TestAssert <DateTime.wMinute == 34>, <HnsecsToDateTime test 7>
  TestAssert <DateTime.wSecond == 56>, <HnsecsToDateTime test 8>
  TestAssert <DateTime.wMilli == 789>, <HnsecsToDateTime test 9>

  ;Epoch: 0 => 1601-01-01 00:00:00.000
  mov qVal1, 0
  CheckProc <invoke HnsecsToDateTime, addr DateTime, addr qVal1>, <HnsecsToDateTime>
  TestAssert <eax == TRUE>, <HnsecsToDateTime test 10>
  mov dRes, FALSE
  .if DateTime.wYear == 1601 && DateTime.wMonth == 1 && DateTime.wDay == 1 && DateTime.wHour == 0
    mov dRes, TRUE
  .endif
  TestAssert <dRes == TRUE>, <HnsecsToDateTime test 11>

  ;9999-12-31 23:59:59.999
  CheckProc <invoke HnsecsToDateTime, addr DateTime, offset DT_Hn99991231>, <HnsecsToDateTime>
  TestAssert <eax == TRUE>, <HnsecsToDateTime test 12>
  mov dRes, FALSE
  .if DateTime.wYear == 9999 && DateTime.wMonth == 12 && DateTime.wDay == 31 && \
      DateTime.wHour == 23 && DateTime.wMinute == 59 && DateTime.wSecond == 59 && DateTime.wMilli == 999
    mov dRes, TRUE
  .endif
  TestAssert <dRes == TRUE>, <HnsecsToDateTime test 13>

  ;Invalid FILETIME (bit 63 set) => FALSE and zeroed output
  CheckProc <invoke HnsecsToDateTime, addr DateTime, offset DT_HnInvalid>, <HnsecsToDateTime>
  TestAssert <eax == FALSE>, <HnsecsToDateTime test 14>
  TestAssert <DateTime.wYear == 0>, <HnsecsToDateTime test 15>

  DbgLine

; ==================================================================================================
; HnsecsToDate  (FILETIME -> DTL_DATE)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): HnsecsToDate_X.inc stores the day with "m2m [xcx].DTL_DATE.wDay, SysTime.wDay, cx",
  ;   which loads cx (the low word of the destination pointer!) before the store. The day is
  ;   written to ((pDate and not 0FFFFh) or wDay) + 6 instead of pDate.wDay.
  ;   To keep that stray write harmless, the DTL_DATE is placed in a private 128 kB VirtualAlloc
  ;   block at offset 10100h, so the stray write lands inside that block (offset 10000h + day + 6).
  invoke VirtualAlloc, NULL, 20000h, MEM_RESERVE or MEM_COMMIT, PAGE_READWRITE
  mov pTemp, xax
  .if xax != NULL
    add xax, 10100h
    CheckProc <invoke HnsecsToDate, xax, offset DT_Hn20000229>, <HnsecsToDate>
    TestAssert <eax == TRUE>, <HnsecsToDate test 1>
    mov xcx, pTemp
    add xcx, 10100h
    TestAssert <[xcx].DTL_DATE.wCalID == CAL_GREGORIAN>, <HnsecsToDate test 2>
    mov xcx, pTemp
    add xcx, 10100h
    TestAssert <[xcx].DTL_DATE.wYear == 2000>, <HnsecsToDate test 3>
    mov xcx, pTemp
    add xcx, 10100h
    TestAssert <[xcx].DTL_DATE.wMonth == 2>, <HnsecsToDate test 4>
    mov xcx, pTemp
    add xcx, 10100h
    TestAssert <[xcx].DTL_DATE.wDay == 29>, <HnsecsToDate test 5>

    ;Invalid FILETIME => FALSE (error path does not use the faulty m2m)
    mov xax, pTemp
    add xax, 10100h
    CheckProc <invoke HnsecsToDate, xax, offset DT_HnInvalid>, <HnsecsToDate>
    TestAssert <eax == FALSE>, <HnsecsToDate test 6>
    mov xcx, pTemp
    add xcx, 10100h
    TestAssert <[xcx].DTL_DATE.wYear == 0>, <HnsecsToDate test 7>
    invoke VirtualFree, pTemp, 0, MEM_RELEASE
  .else
    TestFail "HnsecsToDate: VirtualAlloc failed"
  .endif

  DbgLine

; ==================================================================================================
; HnsecsToTime  (100 ns duration -> DTL_TIME; hours are not wrapped at 24)
; ==================================================================================================
  CheckProc <invoke HnsecsToTime, addr Time, offset DT_HnDuration>, <HnsecsToTime>
  TestAssert <eax == TRUE>, <HnsecsToTime test 1>
  mov dRes, FALSE
  .if Time.wHour == 12 && Time.wMinute == 34 && Time.wSecond == 56 && Time.wMilli == 789
    mov dRes, TRUE
  .endif
  TestAssert <dRes == TRUE>, <HnsecsToTime test 2>
  ;25 hours => wHour = 25
  TestSetQ qVal1, 900000000000                          ;25 h
  CheckProc <invoke HnsecsToTime, addr Time, addr qVal1>, <HnsecsToTime>
  TestAssert <eax == TRUE>, <HnsecsToTime test 3>
  TestAssert <Time.wHour == 25>, <HnsecsToTime test 4>
  ;Overflow: hours > 0FFFFh => FALSE
  CheckProc <invoke HnsecsToTime, addr Time, offset DT_HnMax>, <HnsecsToTime>
  TestAssert <eax == FALSE>, <HnsecsToTime test 5>

  DbgLine

; ==================================================================================================
; TimeToHnsecs  (DTL_TIME -> 100 ns ticks)
; ==================================================================================================
  ; Was CRASH (fixed in the library): TimeToHnsecs_X.inc (64-bit) keeps pTime in rdx and then executes "mul rcx", which
  ;   overwrites rdx with the high half of the product (0). The next "movzx eax, [rdx].wMinute"
  ;   reads address 2 => access violation. (The 32-bit version has the same edx problem.)
  ;   Was LIBRARY BUG (fixed): the factors are also wrong by 1000: hour*36'000'000, minute*600'000,
  ;   second*10'000, milli*10 (correct: 36'000'000'000, 600'000'000, 10'000'000, 10'000).
  mov Time.wHour, 12
  mov Time.wMinute, 34
  mov Time.wSecond, 56
  mov Time.wMilli, 789
  CheckProc <invoke TimeToHnsecs, addr qVal1, addr Time>, <TimeToHnsecs>
  TestSaveQ qRet
  TestAssertQV qVal1, DT_HnDuration, <TimeToHnsecs test 1>
  TestAssertQV qRet, DT_HnDuration, <TimeToHnsecs test 2>

  DbgLine

; ==================================================================================================
; DateToStrA / DateToStrW  (eax = BYTEs written incl. ZTC)
; ==================================================================================================
  mov Date.wCalID, CAL_GREGORIAN
  mov Date.wYear, 2000
  mov Date.wMonth, 2
  mov Date.wDay, 29
  CheckProc <invoke DateToStrA, addr BufA, DF_EUROPEAN, addr Date>, <DateToStrA>
  TestAssert <eax == 11>, <DateToStrA test 1>
  invoke StrCompA, addr BufA, $OfsCStrA("29.02.2000")
  TestAssert <eax == 0>, <DateToStrA test 2>
  CheckProc <invoke DateToStrA, addr BufA, DF_ISO, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("2000.02.29")
  TestAssert <eax == 0>, <DateToStrA test 3>
  CheckProc <invoke DateToStrA, addr BufA, DF_AMERICAN, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("02/29/2000")
  TestAssert <eax == 0>, <DateToStrA test 4>
  CheckProc <invoke DateToStrA, addr BufA, DF_YYYYMMDD or DF_DATESEP_MINUS, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("2000-02-29")
  TestAssert <eax == 0>, <DateToStrA test 5>
  CheckProc <invoke DateToStrA, addr BufA, DF_YYYYMM or DF_DATESEP_SLASH, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("2000/02")
  TestAssert <eax == 0>, <DateToStrA test 6>
  CheckProc <invoke DateToStrA, addr BufA, DF_YYYY, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("2000")
  TestAssert <eax == 0>, <DateToStrA test 7>

  ;Two-digit years
  ; Was LIBRARY BUG (fixed): DF_DDMMYY / DF_YYMMDD / DF_MMDDYY use "cmod 1000" instead of "cmod 100"
  ;   (1974 => "974"), and DF_YY pads using wYear instead of the remainder (2005 => "5").
  mov Date.wYear, 1974
  mov Date.wMonth, 3
  mov Date.wDay, 27
  CheckProc <invoke DateToStrA, addr BufA, DF_DDMMYY or DF_DATESEP_DOT, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("27.03.74")
  TestAssert <eax == 0>, <DateToStrA test 8>
  CheckProc <invoke DateToStrA, addr BufA, DF_YYMM or DF_DATESEP_SLASH, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("74/03")
  TestAssert <eax == 0>, <DateToStrA test 9>
  mov Date.wYear, 2005
  CheckProc <invoke DateToStrA, addr BufA, DF_YY, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("05")
  TestAssert <eax == 0>, <DateToStrA test 10>

  ;Invalid dates => "?"
  mov Date.wYear, 2023
  mov Date.wMonth, 2
  mov Date.wDay, 29                                     ;2023 is not a leap year
  CheckProc <invoke DateToStrA, addr BufA, DF_EUROPEAN, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("?")
  TestAssert <eax == 0>, <DateToStrA test 11>
  mov Date.wYear, 2023
  mov Date.wMonth, 13
  mov Date.wDay, 1
  CheckProc <invoke DateToStrA, addr BufA, DF_EUROPEAN, addr Date>, <DateToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("?")
  TestAssert <eax == 0>, <DateToStrA test 12>

  ;WIDE
  mov Date.wYear, 2000
  mov Date.wMonth, 2
  mov Date.wDay, 29
  CheckProc <invoke DateToStrW, addr BufW, DF_EUROPEAN, addr Date>, <DateToStrW>
  TestAssert <eax == 22>, <DateToStrW test 1>
  invoke StrCompW, addr BufW, $OfsCStrW("29.02.2000")
  TestAssert <eax == 0>, <DateToStrW test 2>
  CheckProc <invoke DateToStrW, addr BufW, DF_AMERICAN, addr Date>, <DateToStrW>
  invoke StrCompW, addr BufW, $OfsCStrW("02/29/2000")
  TestAssert <eax == 0>, <DateToStrW test 3>
  mov Date.wDay, 30
  CheckProc <invoke DateToStrW, addr BufW, DF_ISO, addr Date>, <DateToStrW>
  invoke StrCompW, addr BufW, $OfsCStrW("?")
  TestAssert <eax == 0>, <DateToStrW test 4>

  DbgLine

; ==================================================================================================
; TimeToStrA / TimeToStrW  (eax = BYTEs written incl. ZTC)
; ==================================================================================================
  mov Time.wHour, 12
  mov Time.wMinute, 34
  mov Time.wSecond, 56
  mov Time.wMilli, 789
  CheckProc <invoke TimeToStrA, addr BufA, TF_EUROPEAN, addr Time>, <TimeToStrA>
  TestAssert <eax == 9>, <TimeToStrA test 1>
  invoke StrCompA, addr BufA, $OfsCStrA("12:34:56")
  TestAssert <eax == 0>, <TimeToStrA test 2>
  CheckProc <invoke TimeToStrA, addr BufA, TF_HHMMSSFFF or TF_TIMESEP_COLON or TF_MSECSEP_DOT, addr Time>, <TimeToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("12:34:56.789")
  TestAssert <eax == 0>, <TimeToStrA test 3>
  CheckProc <invoke TimeToStrA, addr BufA, TF_HHMMSS, addr Time>, <TimeToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("123456")
  TestAssert <eax == 0>, <TimeToStrA test 4>              ;No separator
  mov Time.wHour, 13
  mov Time.wMinute, 5
  mov Time.wSecond, 9
  CheckProc <invoke TimeToStrA, addr BufA, TF_AMERICAN, addr Time>, <TimeToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("01:05:09 PM")
  TestAssert <eax == 0>, <TimeToStrA test 5>
  mov Time.wHour, 49                                    ;2 days + 1 hour
  CheckProc <invoke TimeToStrA, addr BufA, TF_DDHHMMSS or TF_TIMESEP_COLON, addr Time>, <TimeToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("02:01:05:09")
  TestAssert <eax == 0>, <TimeToStrA test 6>
  ;Invalid => "?"
  mov Time.wHour, 12
  mov Time.wMinute, 60
  CheckProc <invoke TimeToStrA, addr BufA, TF_EUROPEAN, addr Time>, <TimeToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("?")
  TestAssert <eax == 0>, <TimeToStrA test 7>
  mov Time.wHour, 24
  mov Time.wMinute, 0
  CheckProc <invoke TimeToStrA, addr BufA, TF_EUROPEAN, addr Time>, <TimeToStrA>
  invoke StrCompA, addr BufA, $OfsCStrA("?")
  TestAssert <eax == 0>, <TimeToStrA test 8>

  ;WIDE
  mov Time.wHour, 12
  mov Time.wMinute, 34
  mov Time.wSecond, 56
  mov Time.wMilli, 789
  CheckProc <invoke TimeToStrW, addr BufW, TF_EUROPEAN, addr Time>, <TimeToStrW>
  TestAssert <eax == 18>, <TimeToStrW test 1>
  invoke StrCompW, addr BufW, $OfsCStrW("12:34:56")
  TestAssert <eax == 0>, <TimeToStrW test 2>
  CheckProc <invoke TimeToStrW, addr BufW, TF_HHMMSSFFF or TF_TIMESEP_COLON or TF_MSECSEP_COMA, addr Time>, <TimeToStrW>
  invoke StrCompW, addr BufW, $OfsCStrW("12:34:56,789")
  TestAssert <eax == 0>, <TimeToStrW test 3>

  DbgLine

; ==================================================================================================
; DateTimeToStrA / DateTimeToStrW  (date, space, time; eax = BYTEs incl. ZTC)
; ==================================================================================================
  mov Date.wYear, 2000
  mov Date.wMonth, 2
  mov Date.wDay, 29
  CheckProc <invoke DateTimeToStrA, addr BufA, DF_ISO, addr Date, TF_EUROPEAN, addr Time>, <DateTimeToStrA>
  TestAssert <eax == 20>, <DateTimeToStrA test 1>
  invoke StrCompA, addr BufA, $OfsCStrA("2000.02.29 12:34:56")
  TestAssert <eax == 0>, <DateTimeToStrA test 2>
  CheckProc <invoke DateTimeToStrW, addr BufW, DF_EUROPEAN, addr Date, TF_EUROPEAN, addr Time>, <DateTimeToStrW>
  TestAssert <eax == 40>, <DateTimeToStrW test 1>
  invoke StrCompW, addr BufW, $OfsCStrW("29.02.2000 12:34:56")
  TestAssert <eax == 0>, <DateTimeToStrW test 2>

  DbgLine

; ==================================================================================================
; GetUtcHnsecs  (GetSystemTimeAsFileTime)
; ==================================================================================================
  ; Was CRASH (fixed in the library): GetUtcHnsecs_X.inc has no "ret" after "invoke GetSystemTimeAsFileTime, pDest", so
  ;   execution falls through into the following padding/code. The test run terminated with
  ;   exit code 80000003h (STATUS_BREAKPOINT, int3 padding) right after this call.
  CheckProc <invoke GetUtcHnsecs, addr qVal1>, <GetUtcHnsecs>
  invoke GetSystemTimeAsFileTime, addr qRef
  DT_CheckDiff qRef, qVal1, 10000000                                ;Within 1 s
  TestAssert <dRes == TRUE>, <GetUtcHnsecs test 1>

  DbgLine

  ret
TestDateTimeFunctions endp
