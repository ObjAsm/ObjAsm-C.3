; ==================================================================================================
; Title:      Test_BStr.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - BSTR.
; Version:    See ObjMemTest.asm
; ==================================================================================================


.const
align 4                                                 ;WIDE strings must be WORD aligned
;" ", TAB, " Hi Pepe", TAB, " "
BStr_BlankSrcW  WORD ' ', 9, ' ', 'H', 'i', ' ', 'P', 'e', 'p', 'e', 9, ' ', 0
BStr_LTrimResW  WORD 'H', 'i', ' ', 'P', 'e', 'p', 'e', 9, ' ', 0
BStr_RTrimResW  WORD ' ', 9, ' ', 'H', 'i', ' ', 'P', 'e', 'p', 'e', 0
BStr_AllBlankW  WORD ' ', 9, ' ', ' ', 0
align 4
                DWORD 0                                 ;Length prefix of BStr_Empty
BStr_Empty      WORD 0                                  ;Empty BSTR

.code
TestBStrFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local pTemp2:POINTER                                  ;Second dynamically allocated result
  local pBStr:POINTER                                   ;Source BSTR

  DbgText "Test group: BSTR"
  DbgLine

; ==================================================================================================
; StrA2BStr / StrW2BStr  (tested first — needed to produce BSTRs for all subsequent tests)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrA2BStr, addr BufW[4], $OfsCStrA("Hello Pepe Pepa")>, <StrA2BStr>
  .if DWORD ptr BufW[0] == 30
    TestPass "StrA2BStr test 1: Pass"
  .else
    TestFail "StrA2BStr test 1: FAIL"
  .endif
  invoke StrCompW, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")
  .if eax == 0
    TestPass "StrA2BStr test 2: Pass"
  .else
    TestFail "StrA2BStr test 2: FAIL"
  .endif

  CheckProc <invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")>, <StrW2BStr>
  .if DWORD ptr BufW[0] == 30
    TestPass "StrW2BStr test 3: Pass"
  .else
    TestFail "StrW2BStr test 3: FAIL"
  .endif
  invoke StrCompW, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")
  .if eax == 0
    TestPass "StrW2BStr test 4: Pass"
  .else
    TestFail "StrW2BStr test 4: FAIL"
  .endif

  ;Edge test: empty source string
  CheckProc <invoke StrA2BStr, addr BufW[4], addr szEmpty>, <StrA2BStr>
  .if DWORD ptr BufW[0] == 0
    TestPass "StrA2BStr test 5: Pass"
  .else
    TestFail "StrA2BStr test 5: FAIL"
  .endif
  invoke StrCompW, addr BufW[4], addr szEmpty
  .if eax == 0
    TestPass "StrA2BStr test 6: Pass"
  .else
    TestFail "StrA2BStr test 6: FAIL"
  .endif

  CheckProc <invoke StrW2BStr, addr BufW[4], addr szEmpty>, <StrW2BStr>
  .if DWORD ptr BufW[0] == 0
    TestPass "StrW2BStr test 7: Pass"
  .else
    TestFail "StrW2BStr test 7: FAIL"
  .endif
  invoke StrCompW, addr BufW[4], addr szEmpty
  .if eax == 0
    TestPass "StrW2BStr test 8: Pass"
  .else
    TestFail "StrW2BStr test 8: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; BStrAlloc  (allocate a BSTR of N wide characters; data area is uninitialized / zero-filled)
; ==================================================================================================
  ;Positive test: allocate, confirm the buffer is writable and readable
  CheckProc <invoke BStrAlloc, 16>, <BStrAlloc>
  mov pTemp, xax
  .if xax != NULL
    TestPass "BStrAlloc test 1: Pass"
  .else
    TestFail "BStrAlloc test 1: FAIL"
  .endif
  invoke StrW2BStr, pTemp, $OfsCStrW("Hello Pepe Pepa")
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
  .if eax == 0
    TestPass "BStrAlloc test 2: Pass"
  .else
    TestFail "BStrAlloc test 2: FAIL"
  .endif
  invoke SysFreeString, pTemp

  ;Edge test: zero-length allocation returns a valid (empty) BSTR
  CheckProc <invoke BStrAlloc, 0>, <BStrAlloc>
  mov pTemp, xax
  .if xax != NULL
    TestPass "BStrAlloc test 3: Pass"
  .else
    TestFail "BStrAlloc test 3: FAIL"
  .endif
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrCNew  (create a new BSTR from the first N wide characters of a source wide string)
; ==================================================================================================
  ;Positive test: count shorter than the source
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke BStrCNew, addr BufW[4], 5>, <BStrCNew>
  mov pTemp, xax
  .if DWORD ptr [xax - 4] == 10
    TestPass "BStrCNew test 1: Pass"
  .else
    TestFail "BStrCNew test 1: FAIL"
  .endif
  invoke StrCompW, xax, $OfsCStrW("Hello")
  .if eax == 0
    TestPass "BStrCNew test 2: Pass"
  .else
    TestFail "BStrCNew test 2: FAIL"
  .endif
  invoke SysFreeString, pTemp

  ;Edge test: count equals the full source length
  CheckProc <invoke BStrCNew, addr BufW[4], 15>, <BStrCNew>
  mov pTemp, xax
  .if DWORD ptr [xax - 4] == 30
    TestPass "BStrCNew test 3: Pass"
  .else
    TestFail "BStrCNew test 3: FAIL"
  .endif
  invoke StrCompW, xax, $OfsCStrW("Hello Pepe Pepa")
  .if eax == 0
    TestPass "BStrCNew test 4: Pass"
  .else
    TestFail "BStrCNew test 4: FAIL"
  .endif
  invoke SysFreeString, pTemp

  ;Edge test: zero count yields an empty BSTR
  CheckProc <invoke BStrCNew, addr BufW[4], 0>, <BStrCNew>
  mov pTemp, xax
  .if DWORD ptr [xax - 4] == 0
    TestPass "BStrCNew test 5: Pass"
  .else
    TestFail "BStrCNew test 5: FAIL"
  .endif
  invoke StrCompW, xax, addr szEmpty
  .if eax == 0
    TestPass "BStrCNew test 6: Pass"
  .else
    TestFail "BStrCNew test 6: FAIL"
  .endif
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrSize  (returns the byte length stored in the BSTR header, i.e. charCount * sizeof(WORD))
; ==================================================================================================
  ;Positive test: 15-character BSTR -> 30 bytes
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke BStrSize, addr BufW[4]>, <BStrSize>
  ;15*2 + sizeof(DWORD) + ZTC
  .if eax == 36
    TestPass "BStrSize test 1: Pass"
  .else
    TestFail "BStrSize test 1: FAIL"
  .endif

  ;Edge test: empty BSTR -> 0 + sizeof(DWORD) + ZTC = 6 bytes
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrSize, addr BufW[4]>, <BStrSize>
  TestAssert <eax == 6>, <BStrSize test 2>

  ;Heap BSTR from SysAllocString: 4 chars -> 8 + 4 + 2 = 14 bytes
  invoke SysAllocString, $OfsCStrW("Pepe")
  mov pTemp, xax
  CheckProc <invoke BStrSize, pTemp>, <BStrSize>
  TestAssert <eax == 14>, <BStrSize test 3>
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrEnd  (returns a pointer to the NUL terminator of the BSTR)
; ==================================================================================================
  ;Positive test: the end pointer of a 4-character BSTR must be 4*sizeof(WORD) = 8 bytes past base
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Pepe")
  CheckProc <invoke BStrEnd, addr BufW[4]>, <BStrEnd>
  lea xcx, BufW[4+4*sizeof(WORD)]
  .if xax == xcx
    TestPass "BStrEnd test 1: Pass"
  .else
    TestFail "BStrEnd test 1: FAIL"
  .endif

  ;Edge test: end pointer of an empty BSTR equals the base pointer itself
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrEnd, addr BufW[4]>, <BStrEnd>
  lea xcx, BufW[4]
  .if xax == xcx
    TestPass "BStrEnd test 2: Pass"
  .else
    TestFail "BStrEnd test 2: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; BStrMove  (memmove semantics over BSTR wide-character data)
; ==================================================================================================
  ;Positive test: non-overlapping move of 9 wide characters
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Pepe Pepa")
  invoke BStrAlloc, 16
  mov pTemp, xax
  CheckProc <invoke BStrMove, pTemp, addr BufW[4], 9>, <BStrMove>
  invoke StrCompW, pTemp, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "BStrMove test 1: Pass"
  .else
    TestFail "BStrMove test 1: FAIL"
  .endif
  invoke SysFreeString, pTemp

  ;Note: BStrMove moves 4 + 2*Count + 2 bytes from Src-4 to Dst-4, i.e. the length DWORD that
  ;      precedes Src, Count chars and the following char (the ZTC if Count = source length).

  ;Edge test: overlapping move, shift left by 2 chars inside the same buffer.
  ;Src = BufW[8] ("llo Pepe Pepa", 13 chars + ZTC), Dst = BufW[4]. The DWORD before Src holds
  ;the chars "He", which ends up in the length field BufW[0] (not checked).
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke BStrMove, addr BufW[4], addr BufW[4 + 2*sizeof(WORD)], 13>, <BStrMove>
  invoke StrCompW, addr BufW[4], $OfsCStrW("llo Pepe Pepa")
  TestAssert <eax == 0>, <BStrMove test 2>

  ;Edge test: overlapping move, shift right by 2 chars (backward copy required).
  ;Src = BufW[4] (length 30, 15 chars + ZTC), Dst = BufW[8]: the whole BSTR including its length
  ;field moves 4 bytes up, so BufW[8] is again a valid BSTR "Hello Pepe Pepa".
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke BStrMove, addr BufW[4 + 2*sizeof(WORD)], addr BufW[4], 15>, <BStrMove>
  TestAssert <DWORD ptr BufW[4] == 30>, <BStrMove test 3>
  invoke StrCompW, addr BufW[4 + 2*sizeof(WORD)], $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <BStrMove test 4>

  DbgLine

; ==================================================================================================
; BStrECopy  (copy BSTR, returns pointer to the end / NULL terminator of the destination)
; ==================================================================================================
  ;Positive test
  invoke BStrAlloc, 16
  mov pTemp, xax
  CheckProc <invoke BStrECopy, pTemp, $OfsCBStr("Pepe")>, <BStrECopy>
  mov xcx, pTemp
  add xcx, 4*sizeof(WORD)
  .if xax == xcx
    TestPass "BStrECopy test 1: Pass"
  .else
    TestFail "BStrECopy test 1: FAIL"
  .endif
  invoke StrCompW, pTemp, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "BStrECopy test 2: Pass"
  .else
    TestFail "BStrECopy test 2: FAIL"
  .endif
  invoke SysFreeString, pTemp

  ;Edge test: copy an empty BSTR; end pointer equals destination base
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  invoke BStrAlloc, 4
  mov pTemp, xax
  CheckProc <invoke BStrECopy, pTemp, addr BufW[4]>, <BStrECopy>
  .if xax == pTemp
    TestPass "BStrECopy test 3: Pass"
  .else
    TestFail "BStrECopy test 3: FAIL"
  .endif
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrCECopy  (counted copy of N wide characters, returns end pointer)
; ==================================================================================================
  ;Positive test: copy only the first 5 characters
  invoke BStrAlloc, 16
  mov pTemp, xax
  CheckProc <invoke BStrCECopy, pTemp, $OfsCBStr("Hello Pepe Pepa"), 5>, <BStrCECopy>
  mov xcx, pTemp
  add xcx, 5*sizeof(WORD)
  .if xax == xcx
    TestPass "BStrCECopy test 1: Pass"
  .else
    TestFail "BStrCECopy test 1: FAIL"
  .endif
  invoke StrCompW, pTemp, $OfsCStrW("Hello")
  .if eax == 0
    TestPass "BStrCECopy test 2: Pass"
  .else
    TestFail "BStrCECopy test 2: FAIL"
  .endif
  invoke SysFreeString, pTemp

  ;Edge test: requested count exceeds the source length; should clamp to the source
  invoke BStrAlloc, 16
  mov pTemp, xax
  CheckProc <invoke BStrCECopy, pTemp, $OfsCBStr("Hi"), 10>, <BStrCECopy>
  invoke StrCompW, pTemp, $OfsCStrW("Hi")
  .if eax == 0
    TestPass "BStrCECopy test 3: Pass"
  .else
    TestFail "BStrCECopy test 3: FAIL"
  .endif
  invoke SysFreeString, pTemp

  ;Edge test: zero count leaves an empty destination
  invoke BStrAlloc, 16
  mov pTemp, xax
  CheckProc <invoke BStrCECopy, pTemp, $OfsCBStr("Hello"), 0>, <BStrCECopy>
  invoke StrCompW, pTemp, addr szEmpty
  .if eax == 0
    TestPass "BStrCECopy test 4: Pass"
  .else
    TestFail "BStrCECopy test 4: FAIL"
  .endif
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrCatChar  (append a single wide character to a BSTR in place)
; ==================================================================================================
  ;Positive test
  mov xax, $OfsDBStr("Pep")
  mov pTemp, xax
  CheckProc <invoke BStrCatChar, pTemp, 'e'>, <BStrCatChar>
  invoke StrCompW, pTemp, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "BStrCatChar test 1: Pass"
  .else
    TestFail "BStrCatChar test 1: FAIL"
  .endif

  ;Edge test: append to an empty BSTR
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrCatChar, addr BufW[4], 'P'>, <BStrCatChar>
  invoke StrCompW, addr BufW[4], $OfsCStrW("P")
  .if eax == 0
    TestPass "BStrCatChar test 2: Pass"
  .else
    TestFail "BStrCatChar test 2: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; BStrECatChar  (append single wide character, returns end pointer)
; ==================================================================================================
  ;Positive test
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Pep")
  CheckProc <invoke BStrECatChar, addr BufW[4], 'e'>, <BStrECatChar>
  lea xcx, BufW[4 + 4*sizeof(WORD)]
  .if xax == xcx
    TestPass "BStrECatChar test 1: Pass"
  .else
    TestFail "BStrECatChar test 1: FAIL"
  .endif
  invoke StrCompW, addr BufW[4], $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "BStrECatChar test 2: Pass"
  .else
    TestFail "BStrECatChar test 2: FAIL"
  .endif

  ;Edge test: append to an empty BSTR; end pointer is exactly one wide-char past base
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrECatChar, addr BufW[4], 'P'>, <BStrECatChar>
  lea xcx, BufW[4 + sizeof(WORD)]
  .if xax == xcx
    TestPass "BStrECatChar test 3: Pass"
  .else
    TestFail "BStrECatChar test 3: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; BStrCCatChar  (counted append of a single wide character — appends only if room permits)
; ==================================================================================================
  ;Positive test: current length 3, max 10 -> room available, 'e' is appended
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Pep")
  CheckProc <invoke BStrCCatChar, addr BufW[4], 'e', 10>, <BStrCCatChar>
  invoke StrCompW, addr BufW[4], $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "BStrCCatChar test 1: Pass"
  .else
    TestFail "BStrCCatChar test 1: FAIL"
  .endif

  ;Edge test: max set to the current length (no room), char must NOT be appended
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Pepe")
  CheckProc <invoke BStrCCatChar, addr BufW[4], 'X', 4>, <BStrCCatChar>
  invoke StrCompW, addr BufW[4], $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "BStrCCatChar test 2: Pass"
  .else
    TestFail "BStrCCatChar test 2: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; BStrECat  (concatenate two BSTRs, returns end pointer of the destination)
; ==================================================================================================
  ;Positive test
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello ")
  CheckProc <invoke BStrECat, addr BufW[4], $OfsCBStr("Pepe")>, <BStrECat>
  lea xcx, BufW[4 + 10*sizeof(WORD)]
  .if xax == xcx
    TestPass "BStrECat test 1: Pass"
  .else
    TestFail "BStrECat test 1: FAIL"
  .endif
  invoke StrCompW, addr BufW[4], $OfsCStrW("Hello Pepe")
  .if eax == 0
    TestPass "BStrECat test 2: Pass"
  .else
    TestFail "BStrECat test 2: FAIL"
  .endif

  ;Edge test: concatenate an empty string (no-op)
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello ")
  CheckProc <invoke BStrECat, addr BufW[4], addr BStr_Empty>, <BStrECat>
  invoke StrCompW, addr BufW[4], $OfsCStrW("Hello ")
  .if eax == 0
    TestPass "BStrECat test 3: Pass"
  .else
    TestFail "BStrECat test 3: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; BStrCCat  (counted concatenate — append only the first N wide characters of the source)
; ==================================================================================================
  ;Positive test: append first 4 chars of "Pepe Pepa"
  invoke BStrAlloc, 32
  mov pTemp, xax
  invoke StrW2BStr, pTemp, $OfsCStrW("Hello ")
  CheckProc <invoke BStrCCat, pTemp, $OfsCBStr("Pepe Pepa"), 10>, <BStrCCat>
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe")
  .if eax == 0
    TestPass "BStrCCat test 1: Pass"
  .else
    TestFail "BStrCCat test 1: FAIL"
  .endif
  invoke SysFreeString, pTemp

  ;Edge test: zero count is a no-op
  invoke BStrAlloc, 32
  mov pTemp, xax
  invoke StrCopyW, pTemp, $OfsCStrW("Hello ")
  CheckProc <invoke BStrCCat, pTemp, $OfsCStrW("Pepe"), 0>, <BStrCCat>
  invoke StrCompW, pTemp, $OfsCStrW("Hello ")
  .if eax == 0
    TestPass "BStrCCat test 2: Pass"
  .else
    TestFail "BStrCCat test 2: FAIL"
  .endif
  invoke SysFreeString, pTemp

  ;Edge test: requested count exceeds the source length; should clamp to the source
  invoke BStrAlloc, 32
  mov pTemp, xax
  invoke StrW2BStr, pTemp, $OfsCStrW("Hello ")
  CheckProc <invoke BStrCCat, pTemp, $OfsCBStr("Hi"), 10>, <BStrCCat>
  invoke StrCompW, pTemp, $OfsCStrW("Hello Hi")
  .if eax == 0
    TestPass "BStrCCat test 3: Pass"
  .else
    TestFail "BStrCCat test 3: FAIL"
  .endif
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrCECat  (counted concatenate + end pointer)
; ==================================================================================================
  ;Positive test: append first 4 chars, return end pointer
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello ")
  CheckProc <invoke BStrCECat, addr BufW[4], $OfsCBStr("Pepe Pepa"), 10>, <BStrCECat>
  lea xcx, BufW[4 + 10*sizeof(WORD)]
  .if xax == xcx
    TestPass "BStrCECat test 1: Pass"
  .else
    TestFail "BStrCECat test 1: FAIL"
  .endif
  invoke StrCompW, addr BufW[4], $OfsCStrW("Hello Pepe")
  .if eax == 0
    TestPass "BStrCECat test 2: Pass"
  .else
    TestFail "BStrCECat test 2: FAIL"
  .endif

  ;Edge test: zero count leaves destination unchanged, end pointer == current end
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello ")
  CheckProc <invoke BStrCECat, addr BufW[4], $OfsCBStr("Pepe"), 6>, <BStrCECat>
  lea xcx, BufW[4 + 6*sizeof(WORD)]
  .if xax == xcx
    TestPass "BStrCECat test 3: Pass"
  .else
    TestFail "BStrCECat test 3: FAIL"
  .endif
  invoke StrCompW, addr BufW[4], $OfsCStrW("Hello ")
  .if eax == 0
    TestPass "BStrCECat test 4: Pass"
  .else
    TestFail "BStrCECat test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; BStrCScan  (bounded wide-character scan — find char within the first N characters)
; ==================================================================================================
  ;Positive test: 'P' is found within the full 15-character bound
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke BStrCScan, addr BufW[4], 15, 'P'>, <BStrCScan>
  invoke StrCompW, xax, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "BStrCScan test 1: Pass"
  .else
    TestFail "BStrCScan test 1: FAIL"
  .endif

  ;Edge test: 'P' exists at position 6 but the bound is only 5 chars; must return NULL
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke BStrCScan, addr BufW[4], 5, 'P'>, <BStrCScan>
  .if xax == 0
    TestPass "BStrCScan test 2: Pass"
  .else
    TestFail "BStrCScan test 2: FAIL"
  .endif

  ;Negative test: character not present anywhere in the BSTR
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke BStrCScan, addr BufW[4], 15, 'Z'>, <BStrCScan>
  .if xax == 0
    TestPass "BStrCScan test 3: Pass"
  .else
    TestFail "BStrCScan test 3: FAIL"
  .endif

  ;Edge test: scanning an empty BSTR with a non-zero bound
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrCScan, addr BufW[4], 15, 'P'>, <BStrCScan>
  .if xax == 0
    TestPass "BStrCScan test 4: Pass"
  .else
    TestFail "BStrCScan test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; BStrNew  (allocate a new copy of a BSTR)
; ==================================================================================================
  ;Positive test
  mov xax, $OfsCBStr("Hello Pepe Pepa")
  mov pBStr, xax
  CheckProc <invoke BStrNew, pBStr>, <BStrNew>
  mov pTemp, xax
  .if xax != NULL && xax != pBStr
    TestPass "BStrNew test 1: Pass"
  .else
    TestFail "BStrNew test 1: FAIL"
  .endif
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 30>, <BStrNew test 2>
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <BStrNew test 3>
  invoke BStrDispose, pTemp

  ;Edge test: NULL source returns NULL
  CheckProc <invoke BStrNew, NULL>, <BStrNew>
  TestAssert <xax == NULL>, <BStrNew test 4>

  ;Edge test: empty source BSTR => new empty BSTR (like StrNewA/W).
  ;(Expectation changed: the header used to say NULL; the header was corrected to match the code
  ; and StrNew, see the library change "fix documentation mismatches".)
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrNew, addr BufW[4]>, <BStrNew>
  mov pTemp, xax
  mov xcx, pTemp
  xor eax, eax
  .if xcx != NULL
    .if DWORD ptr [xcx - 4] == 0 && WORD ptr [xcx] == 0
      mov eax, TRUE
    .endif
  .endif
  TestAssert <eax == TRUE>, <BStrNew test 5>
  invoke BStrDispose, pTemp

  DbgLine

; ==================================================================================================
; BStrDispose  (free a BSTR, NULL is accepted)
; ==================================================================================================
  ;Positive test: free a BSTR allocated by SysAllocString
  invoke SysAllocString, $OfsCStrW("Pepe")
  mov pTemp, xax
  CheckProc <invoke BStrDispose, pTemp>, <BStrDispose>
  TestPass "BStrDispose test 1: Pass"

  ;Positive test: free a BSTR allocated by BStrAlloc
  invoke BStrAlloc, 10
  mov pTemp, xax
  CheckProc <invoke BStrDispose, pTemp>, <BStrDispose>
  TestPass "BStrDispose test 2: Pass"

  ;Edge test: NULL does nothing
  CheckProc <invoke BStrDispose, NULL>, <BStrDispose>
  TestPass "BStrDispose test 3: Pass"

  DbgLine

; ==================================================================================================
; BStrLength  (character count from the BSTR length prefix)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke BStrLength, $OfsCBStr("Hello Pepe Pepa")>, <BStrLength>
  TestAssert <eax == 15>, <BStrLength test 1>

  ;Edge test: empty BSTR
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrLength, addr BufW[4]>, <BStrLength>
  TestAssert <eax == 0>, <BStrLength test 2>

  ;Edge test: embedded NUL - the length comes from the prefix, not from the first NUL
  invoke SysAllocStringLen, $OfsCStrW("abcde"), 5
  mov pTemp, xax
  mov WORD ptr [xax + 2*sizeof(WORD)], 0                ;"ab", 0, "de"
  CheckProc <invoke BStrLength, pTemp>, <BStrLength>
  TestAssert <eax == 5>, <BStrLength test 3>
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrCopy  (copy a BSTR including its length prefix and ZTC)
; ==================================================================================================
  ;Positive test
  invoke BStrAlloc, 32
  mov pTemp, xax
  CheckProc <invoke BStrCopy, pTemp, $OfsCBStr("Hello Pepe Pepa")>, <BStrCopy>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 30>, <BStrCopy test 1>
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <BStrCopy test 2>

  ;Edge test: copying an empty BSTR overwrites the previous content
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrCopy, pTemp, addr BufW[4]>, <BStrCopy>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 0>, <BStrCopy test 3>
  invoke StrCompW, pTemp, addr szEmpty
  TestAssert <eax == 0>, <BStrCopy test 4>
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrCat  (concatenate 2 BSTRs in place)
; ==================================================================================================
  ;Positive test
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Hello ")
  CheckProc <invoke BStrCat, addr BufW[4], $OfsCBStr("Pepe")>, <BStrCat>
  TestAssert <DWORD ptr BufW[0] == 20>, <BStrCat test 1>
  invoke StrCompW, addr BufW[4], $OfsCStrW("Hello Pepe")
  TestAssert <eax == 0>, <BStrCat test 2>

  ;Edge test: appending an empty BSTR is a no-op
  invoke StrW2BStr, addr BufW2[4], addr szEmpty
  CheckProc <invoke BStrCat, addr BufW[4], addr BufW2[4]>, <BStrCat>
  TestAssert <DWORD ptr BufW[0] == 20>, <BStrCat test 3>
  invoke StrCompW, addr BufW[4], $OfsCStrW("Hello Pepe")
  TestAssert <eax == 0>, <BStrCat test 4>

  ;Edge test: appending to an empty BSTR
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrCat, addr BufW[4], $OfsCBStr("Pepe")>, <BStrCat>
  TestAssert <DWORD ptr BufW[0] == 8>, <BStrCat test 5>
  invoke StrCompW, addr BufW[4], $OfsCStrW("Pepe")
  TestAssert <eax == 0>, <BStrCat test 6>

  DbgLine

; ==================================================================================================
; BStrComp  (compare 2 BSTRs, eax = 0 if identical)
; ==================================================================================================
  ;Positive test: identical content, different storage
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Pepe")
  CheckProc <invoke BStrComp, addr BufW[4], $OfsCBStr("Pepe")>, <BStrComp>
  TestAssert <eax == 0>, <BStrComp test 1>

  ;Negative test: same length, different content
  CheckProc <invoke BStrComp, addr BufW[4], $OfsCBStr("Pepa")>, <BStrComp>
  .if eax != 0
    TestPass "BStrComp test 2: Pass"
  .else
    TestFail "BStrComp test 2: FAIL"
  .endif

  ;Negative test: different length (prefix)
  CheckProc <invoke BStrComp, addr BufW[4], $OfsCBStr("Pep")>, <BStrComp>
  .if eax != 0
    TestPass "BStrComp test 3: Pass"
  .else
    TestFail "BStrComp test 3: FAIL"
  .endif

  ;Edge test: 2 empty BSTRs
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  invoke StrW2BStr, addr BufW2[4], addr szEmpty
  CheckProc <invoke BStrComp, addr BufW[4], addr BufW2[4]>, <BStrComp>
  TestAssert <eax == 0>, <BStrComp test 4>

  DbgLine

; ==================================================================================================
; BStrLeft  (copy the left n characters, returns the number of copied characters)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): 64-bit BStrLeft compares the source BYTE length with the CHARACTER count and
  ;               stores min(ByteLength, CharCount) as byte length, i.e. it copies only half of
  ;               the requested characters (Left("Hello Pepe Pepa", 5) gives length 5 bytes,
  ;               not 10) and returns twice the byte count instead of the character count.
  ;Positive test: Left 5
  invoke BStrAlloc, 32
  mov pTemp, xax
  CheckProc <invoke BStrLeft, pTemp, $OfsCBStr("Hello Pepe Pepa"), 5>, <BStrLeft>
  TestAssert <eax == 5>, <BStrLeft test 1>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 10>, <BStrLeft test 2>
  invoke StrCompW, pTemp, $OfsCStrW("Hello")
  TestAssert <eax == 0>, <BStrLeft test 3>

  ;Edge test: count larger than the source length is clamped to the source length
  CheckProc <invoke BStrLeft, pTemp, $OfsCBStr("Hello Pepe Pepa"), 20>, <BStrLeft>
  TestAssert <eax == 15>, <BStrLeft test 4>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 30>, <BStrLeft test 5>
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <BStrLeft test 6>

  ;Edge test: count 0 gives an empty BSTR
  CheckProc <invoke BStrLeft, pTemp, $OfsCBStr("Hello Pepe Pepa"), 0>, <BStrLeft>
  TestAssert <eax == 0>, <BStrLeft test 7>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 0>, <BStrLeft test 8>
  invoke StrCompW, pTemp, addr szEmpty
  TestAssert <eax == 0>, <BStrLeft test 9>
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrMid  (extract a substring: start index 0 based, character count; returns the length)
; ==================================================================================================
  invoke BStrAlloc, 32
  mov pTemp, xax

  ;Positive test: Mid("Hello Pepe Pepa", 6, 4) = "Pepe"
  ; Was CRASH (fixed in the library): 64-bit BStrMid compares the BYTE length with dStartChar/dStartChar+dCharCount and, when
  ;        the range is inside the source (inverted condition compared to the 32-bit version), sets
  ;        dCharCount = ecx - dStartChar where ecx holds the low DWORD of the pSrcBStr pointer.
  ;        MemShift is then called with a huge byte count => access violation. In addition, the
  ;        source address is computed as pSrcBStr + 2*(dStartChar - 1) (1-based index, while the
  ;        header documents 0-based indexes).
  ; Was LIBRARY BUG (fixed): the 32-bit version was 1-based, the 64-bit version and StrMidA/W are 0-based.
  CheckProc <invoke BStrMid, pTemp, $OfsCBStr("Hello Pepe Pepa"), 6, 4>, <BStrMid>
  TestAssert <eax == 4>, <BStrMid test 1>
  invoke StrCompW, pTemp, $OfsCStrW("Pepe")
  TestAssert <eax == 0>, <BStrMid test 2>

  ;Edge test: start index beyond the end (also beyond the byte length) gives an empty BSTR
  invoke StrW2BStr, pTemp, $OfsCStrW("Garbage")
  CheckProc <invoke BStrMid, pTemp, $OfsCBStr("Hello Pepe Pepa"), 40, 4>, <BStrMid>
  TestAssert <eax == 0>, <BStrMid test 3>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 0>, <BStrMid test 4>
  invoke StrCompW, pTemp, addr szEmpty
  TestAssert <eax == 0>, <BStrMid test 5>
  ;First character and clipping at the end
  CheckProc <invoke BStrMid, pTemp, $OfsCBStr("Hello Pepe Pepa"), 0, 5>, <BStrMid>
  TestAssert <eax == 5>, <BStrMid test 6>
  invoke StrCompW, pTemp, $OfsCStrW("Hello")
  TestAssert <eax == 0>, <BStrMid test 7>
  CheckProc <invoke BStrMid, pTemp, $OfsCBStr("Hello Pepe Pepa"), 14, 5>, <BStrMid>
  TestAssert <eax == 1>, <BStrMid test 8>
  invoke StrCompW, pTemp, $OfsCStrW("a")
  TestAssert <eax == 0>, <BStrMid test 9>
  CheckProc <invoke BStrMid, pTemp, $OfsCBStr("Hello Pepe Pepa"), 15, 5>, <BStrMid>
  TestAssert <eax == 0>, <BStrMid test 10>
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrRight  (copy the right n characters, returns the number of copied characters)
; ==================================================================================================
  ;Positive test
  invoke BStrAlloc, 32
  mov pTemp, xax
  CheckProc <invoke BStrRight, pTemp, $OfsCBStr("Hello Pepe Pepa"), 4>, <BStrRight>
  TestAssert <eax == 4>, <BStrRight test 1>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 8>, <BStrRight test 2>
  invoke StrCompW, pTemp, $OfsCStrW("Pepa")
  TestAssert <eax == 0>, <BStrRight test 3>

  ;Edge test: count larger than the source length is clamped
  CheckProc <invoke BStrRight, pTemp, $OfsCBStr("Hello Pepe Pepa"), 20>, <BStrRight>
  TestAssert <eax == 15>, <BStrRight test 4>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 30>, <BStrRight test 5>
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <BStrRight test 6>

  ;Edge test: count 0 gives an empty BSTR
  CheckProc <invoke BStrRight, pTemp, $OfsCBStr("Hello Pepe Pepa"), 0>, <BStrRight>
  TestAssert <eax == 0>, <BStrRight test 7>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 0>, <BStrRight test 8>
  invoke StrCompW, pTemp, addr szEmpty
  TestAssert <eax == 0>, <BStrRight test 9>
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrLTrim  (trim leading spaces and tabs)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): BStrLTrim stores (CharCount - 1) as length prefix instead of 2*CharCount
  ;               (the length including the ZTC is decremented twice but never converted to
  ;               bytes). An all-blank source gets the length 0FFFFFFFFh.
  ;Positive test: " \t Hi Pepe\t " -> "Hi Pepe\t " (9 chars = 18 bytes)
  invoke StrW2BStr, addr BufW[4], offset BStr_BlankSrcW
  CheckProc <invoke BStrLTrim, addr BufW2[4], addr BufW[4]>, <BStrLTrim>
  invoke StrCompW, addr BufW2[4], offset BStr_LTrimResW
  TestAssert <eax == 0>, <BStrLTrim test 1>
  TestAssert <DWORD ptr BufW2[0] == 18>, <BStrLTrim test 2>

  ;Edge test: in place (destination = source)
  CheckProc <invoke BStrLTrim, addr BufW[4], addr BufW[4]>, <BStrLTrim>
  invoke StrCompW, addr BufW[4], offset BStr_LTrimResW
  TestAssert <eax == 0>, <BStrLTrim test 3>

  ;Edge test: nothing to trim
  invoke StrW2BStr, addr BufW[4], $OfsCStrW("Pepe")
  CheckProc <invoke BStrLTrim, addr BufW2[4], addr BufW[4]>, <BStrLTrim>
  invoke StrCompW, addr BufW2[4], $OfsCStrW("Pepe")
  TestAssert <eax == 0>, <BStrLTrim test 4>
  TestAssert <DWORD ptr BufW2[0] == 8>, <BStrLTrim test 5>

  ;Edge test: all blanks -> empty BSTR
  invoke StrW2BStr, addr BufW[4], offset BStr_AllBlankW
  CheckProc <invoke BStrLTrim, addr BufW2[4], addr BufW[4]>, <BStrLTrim>
  invoke StrCompW, addr BufW2[4], addr szEmpty
  TestAssert <eax == 0>, <BStrLTrim test 6>
  TestAssert <DWORD ptr BufW2[0] == 0>, <BStrLTrim test 7>

  ; Was CRASH (fixed in the library): 64-bit BStrLTrim computes the string length with "mov ecx, 0FFFFFFFFh / repne scasw /
  ;        not rcx". The 64-bit NOT turns the zero-extended counter into 0FFFFFFFF000000xxh, so the
  ;        following "rep movsw" copies ~2^64 words => access violation (BStrRTrim/BStrLRTrim use
  ;        "not ecx"). All BStrLTrim checks are disabled.

  DbgLine

; ==================================================================================================
; BStrRTrim  (trim trailing spaces and tabs)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): BStrRTrim stores the CHARACTER count as length prefix instead of the BYTE count.
  ;Positive test: " \t Hi Pepe\t " -> " \t Hi Pepe" (10 chars = 20 bytes)
  invoke StrW2BStr, addr BufW[4], offset BStr_BlankSrcW
  CheckProc <invoke BStrRTrim, addr BufW2[4], addr BufW[4]>, <BStrRTrim>
  invoke StrCompW, addr BufW2[4], offset BStr_RTrimResW
  TestAssert <eax == 0>, <BStrRTrim test 1>
  TestAssert <DWORD ptr BufW2[0] == 20>, <BStrRTrim test 2>

  ;Edge test: in place
  CheckProc <invoke BStrRTrim, addr BufW[4], addr BufW[4]>, <BStrRTrim>
  invoke StrCompW, addr BufW[4], offset BStr_RTrimResW
  TestAssert <eax == 0>, <BStrRTrim test 3>

  ;Edge test: all blanks -> empty BSTR
  invoke StrW2BStr, addr BufW[4], offset BStr_AllBlankW
  CheckProc <invoke BStrRTrim, addr BufW2[4], addr BufW[4]>, <BStrRTrim>
  invoke StrCompW, addr BufW2[4], addr szEmpty
  TestAssert <eax == 0>, <BStrRTrim test 4>
  TestAssert <DWORD ptr BufW2[0] == 0>, <BStrRTrim test 5>

  ;Edge test: empty source
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrRTrim, addr BufW2[4], addr BufW[4]>, <BStrRTrim>
  invoke StrCompW, addr BufW2[4], addr szEmpty
  TestAssert <eax == 0>, <BStrRTrim test 6>
  TestAssert <DWORD ptr BufW2[0] == 0>, <BStrRTrim test 7>

  DbgLine

; ==================================================================================================
; BStrLRTrim  (trim leading and trailing spaces and tabs)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): BStrLRTrim stores the CHARACTER count as length prefix instead of the BYTE count.
  ;Positive test: " \t Hi Pepe\t " -> "Hi Pepe" (7 chars = 14 bytes)
  invoke StrW2BStr, addr BufW[4], offset BStr_BlankSrcW
  CheckProc <invoke BStrLRTrim, addr BufW2[4], addr BufW[4]>, <BStrLRTrim>
  invoke StrCompW, addr BufW2[4], $OfsCStrW("Hi Pepe")
  TestAssert <eax == 0>, <BStrLRTrim test 1>
  TestAssert <DWORD ptr BufW2[0] == 14>, <BStrLRTrim test 2>

  ;Edge test: in place
  CheckProc <invoke BStrLRTrim, addr BufW[4], addr BufW[4]>, <BStrLRTrim>
  invoke StrCompW, addr BufW[4], $OfsCStrW("Hi Pepe")
  TestAssert <eax == 0>, <BStrLRTrim test 3>

  ;Edge test: all blanks / empty source -> empty BSTR
  ; Was CRASH (fixed in the library): for an all-blank or empty source BStrLRTrim jumps to @@4 and executes "stosw" with rdi
  ;        never loaded (it still holds the caller's rdi; -1 under CheckProc) => access violation.
  ;        The ZTC should be written to [r8] (destination).
  invoke StrW2BStr, addr BufW[4], offset BStr_AllBlankW
  CheckProc <invoke BStrLRTrim, addr BufW2[4], addr BufW[4]>, <BStrLRTrim>
  invoke StrCompW, addr BufW2[4], addr szEmpty
  TestAssert <eax == 0>, <BStrLRTrim test 4>
  TestAssert <DWORD ptr BufW2[0] == 0>, <BStrLRTrim test 5>

  DbgLine

; ==================================================================================================
; BStrStartsWith  (TRUE if the BSTR begins with the prefix BSTR)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke BStrStartsWith, $OfsCBStr("Hello Pepe Pepa"), $OfsCBStr("Hello")>, <BStrStartsWith>
  TestAssert <eax == TRUE>, <BStrStartsWith test 1>

  ;Negative test
  CheckProc <invoke BStrStartsWith, $OfsCBStr("Hello Pepe Pepa"), $OfsCBStr("Pepe")>, <BStrStartsWith>
  TestAssert <eax == FALSE>, <BStrStartsWith test 2>

  ;Edge test: the whole string is the prefix
  CheckProc <invoke BStrStartsWith, $OfsCBStr("Hello Pepe Pepa"), $OfsCBStr("Hello Pepe Pepa")>, <BStrStartsWith>
  TestAssert <eax == TRUE>, <BStrStartsWith test 3>

  ;Edge test: prefix longer than the string
  CheckProc <invoke BStrStartsWith, $OfsCBStr("Hello"), $OfsCBStr("Hello Pepe")>, <BStrStartsWith>
  TestAssert <eax == FALSE>, <BStrStartsWith test 4>

  ;Edge test: empty prefix always matches
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrStartsWith, $OfsCBStr("Hello"), addr BufW[4]>, <BStrStartsWith>
  TestAssert <eax == TRUE>, <BStrStartsWith test 5>

  DbgLine

; ==================================================================================================
; BStrEndsWith  (TRUE if the BSTR ends with the suffix BSTR)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke BStrEndsWith, $OfsCBStr("Hello Pepe Pepa"), $OfsCBStr("Pepa")>, <BStrEndsWith>
  TestAssert <eax == TRUE>, <BStrEndsWith test 1>

  ;Negative test
  CheckProc <invoke BStrEndsWith, $OfsCBStr("Hello Pepe Pepa"), $OfsCBStr("Pepe")>, <BStrEndsWith>
  TestAssert <eax == FALSE>, <BStrEndsWith test 2>

  ;Edge test: the whole string is the suffix
  CheckProc <invoke BStrEndsWith, $OfsCBStr("Hello Pepe Pepa"), $OfsCBStr("Hello Pepe Pepa")>, <BStrEndsWith>
  TestAssert <eax == TRUE>, <BStrEndsWith test 3>

  ;Edge test: empty suffix always matches
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStrEndsWith, $OfsCBStr("Hello"), addr BufW[4]>, <BStrEndsWith>
  TestAssert <eax == TRUE>, <BStrEndsWith test 4>
  ;Not tested: a suffix longer than the string makes BStrEndsWith read memory before the BSTR.

  DbgLine

; ==================================================================================================
; BStrFillChr  (fill a preallocated BSTR with n characters; sets the length and the ZTC)
; ==================================================================================================
  ;Positive test
  invoke BStrAlloc, 16
  mov pTemp, xax
  CheckProc <invoke BStrFillChr, pTemp, 5, 'x'>, <BStrFillChr>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 10>, <BStrFillChr test 1>
  invoke StrCompW, pTemp, $OfsCStrW("xxxxx")
  TestAssert <eax == 0>, <BStrFillChr test 2>

  ;Edge test: count with a remainder of 2 and 1 words for the internal fill loop
  CheckProc <invoke BStrFillChr, pTemp, 7, 'y'>, <BStrFillChr>
  invoke StrCompW, pTemp, $OfsCStrW("yyyyyyy")
  TestAssert <eax == 0>, <BStrFillChr test 3>

  ;Edge test: count 0 gives an empty BSTR
  CheckProc <invoke BStrFillChr, pTemp, 0, 'x'>, <BStrFillChr>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 0>, <BStrFillChr test 4>
  invoke StrCompW, pTemp, addr szEmpty
  TestAssert <eax == 0>, <BStrFillChr test 5>
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrRepChr  (new BSTR with a character repeated n times)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): BStrRepChr fills the characters and the ZTC but never sets the length prefix
  ;               (BStrAlloc leaves it at 0), so BStrLength/SysStringLen return 0.
  ;Positive test
  CheckProc <invoke BStrRepChr, 'a', 5>, <BStrRepChr>
  mov pTemp, xax
  .if xax != NULL
    TestPass "BStrRepChr test 1: Pass"
  .else
    TestFail "BStrRepChr test 1: FAIL"
  .endif
  invoke StrCompW, pTemp, $OfsCStrW("aaaaa")
  TestAssert <eax == 0>, <BStrRepChr test 2>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 10>, <BStrRepChr test 3>
  invoke BStrDispose, pTemp

  ;Edge test: 0 repetitions gives an empty BSTR
  CheckProc <invoke BStrRepChr, 'a', 0>, <BStrRepChr>
  mov pTemp, xax
  invoke StrCompW, pTemp, addr szEmpty
  TestAssert <eax == 0>, <BStrRepChr test 4>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 0>, <BStrRepChr test 5>
  invoke BStrDispose, pTemp

  DbgLine

; ==================================================================================================
; BStrReplace  (dispose *pp and replace it with another BSTR)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): BStrReplace stores a NEW COPY (BStrNew) of the replacing BSTR instead of the
  ;               replacing BSTR itself (StrReplaceA/W store the pointer). Consequently the caller's
  ;               BSTR is never owned/freed, and BStrReplaceWithCopy (BStrNew + BStrReplace)
  ;               leaks its intermediate copy.
  invoke SysAllocString, $OfsCStrW("Old")
  mov pTemp, xax
  invoke SysAllocString, $OfsCStrW("New")
  mov pTemp2, xax
  CheckProc <invoke BStrReplace, addr pTemp, pTemp2>, <BStrReplace>
  mov pBStr, xax
  TestAssert <xax == pTemp2>, <BStrReplace test 1>
  mov xax, pTemp
  TestAssert <xax == pBStr>, <BStrReplace test 2>
  invoke StrCompW, pTemp, $OfsCStrW("New")
  TestAssert <eax == 0>, <BStrReplace test 3>
  mov xax, pTemp
  .if xax != pTemp2
    invoke SysFreeString, pTemp2                        ;Library made a copy, free ours too
  .endif
  invoke SysFreeString, pTemp

  ;Edge test: *pp = NULL (nothing to dispose)
  m2z pTemp
  invoke SysAllocString, $OfsCStrW("New")
  mov pTemp2, xax
  CheckProc <invoke BStrReplace, addr pTemp, pTemp2>, <BStrReplace>
  invoke StrCompW, pTemp, $OfsCStrW("New")
  TestAssert <eax == 0>, <BStrReplace test 4>
  mov xax, pTemp
  .if xax != pTemp2
    invoke SysFreeString, pTemp2
  .endif
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStrReplaceWithCopy  (dispose *pp and replace it with a copy of another BSTR)
; ==================================================================================================
  ;Positive test
  invoke SysAllocString, $OfsCStrW("Old")
  mov pTemp, xax
  mov xax, $OfsCBStr("Copy source")
  mov pBStr, xax
  CheckProc <invoke BStrReplaceWithCopy, addr pTemp, pBStr>, <BStrReplaceWithCopy>
  .if xax != NULL && xax != pBStr && xax == pTemp
    TestPass "BStrReplaceWithCopy test 1: Pass"
  .else
    TestFail "BStrReplaceWithCopy test 1: FAIL"
  .endif
  invoke StrCompW, pTemp, $OfsCStrW("Copy source")
  TestAssert <eax == 0>, <BStrReplaceWithCopy test 2>
  mov xax, pTemp
  TestAssert <DWORD ptr [xax - 4] == 22>, <BStrReplaceWithCopy test 3>
  invoke SysFreeString, pTemp

  DbgLine

; ==================================================================================================
; BStr2NewStrA / BStr2NewStrW  (new GlobalAlloc'ed string from a BSTR, free with StrDispose)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke BStr2NewStrA, $OfsCBStr("Hello Pepe Pepa")>, <BStr2NewStrA>
  mov pTemp, xax
  invoke StrCompA, pTemp, $OfsCStrA("Hello Pepe Pepa")
  TestAssert <eax == 0>, <BStr2NewStrA test 1>
  invoke StrDispose, pTemp

  ;Edge test: empty BSTR -> empty string
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStr2NewStrA, addr BufW[4]>, <BStr2NewStrA>
  mov pTemp, xax
  invoke StrCompA, pTemp, addr szEmpty
  TestAssert <eax == 0>, <BStr2NewStrA test 2>
  invoke StrDispose, pTemp

  ;Positive test
  CheckProc <invoke BStr2NewStrW, $OfsCBStr("Hello Pepe Pepa")>, <BStr2NewStrW>
  mov pTemp, xax
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <BStr2NewStrW test 1>
  invoke StrDispose, pTemp

  ;Edge test: empty BSTR -> empty string
  invoke StrW2BStr, addr BufW[4], addr szEmpty
  CheckProc <invoke BStr2NewStrW, addr BufW[4]>, <BStr2NewStrW>
  mov pTemp, xax
  invoke StrCompW, pTemp, addr szEmpty
  TestAssert <eax == 0>, <BStr2NewStrW test 2>
  invoke StrDispose, pTemp

  DbgLine

; ==================================================================================================
; StrA2NewBStr / StrW2NewBStr  (new BSTR from a regular string, free with BStrDispose)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrA2NewBStr, $OfsCStrA("Hello Pepe Pepa")>, <StrA2NewBStr>
  mov pTemp, xax
  TestAssert <DWORD ptr [xax - 4] == 30>, <StrA2NewBStr test 1>
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <StrA2NewBStr test 2>
  invoke BStrDispose, pTemp

  ;Edge test: empty string -> NULL (current implementation) or an empty BSTR
  CheckProc <invoke StrA2NewBStr, addr szEmpty>, <StrA2NewBStr>
  mov pTemp, xax
  .if xax == NULL
    TestPass "StrA2NewBStr test 3: Pass"
  .elseif DWORD ptr [xax - 4] == 0 && WORD ptr [xax] == 0
    TestPass "StrA2NewBStr test 3: Pass"
  .else
    TestFail "StrA2NewBStr test 3: FAIL"
  .endif
  invoke BStrDispose, pTemp

  ;Positive test
  CheckProc <invoke StrW2NewBStr, $OfsCStrW("Hello Pepe Pepa")>, <StrW2NewBStr>
  mov pTemp, xax
  TestAssert <DWORD ptr [xax - 4] == 30>, <StrW2NewBStr test 1>
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <StrW2NewBStr test 2>
  invoke BStrLength, pTemp
  TestAssert <eax == 15>, <StrW2NewBStr test 3>
  invoke BStrDispose, pTemp

  ;Edge test: empty string -> empty BSTR (or NULL)
  CheckProc <invoke StrW2NewBStr, addr szEmpty>, <StrW2NewBStr>
  mov pTemp, xax
  .if xax == NULL
    TestPass "StrW2NewBStr test 4: Pass"
  .elseif DWORD ptr [xax - 4] == 0 && WORD ptr [xax] == 0
    TestPass "StrW2NewBStr test 4: Pass"
  .else
    TestFail "StrW2NewBStr test 4: FAIL"
  .endif
  invoke BStrDispose, pTemp

  DbgLine

  ret
TestBStrFunctions endp
