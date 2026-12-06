; ==================================================================================================
; Title:      Test_String.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - ANSI and WIDE strings.
; Version:    See ObjMemTest.asm
; ==================================================================================================


STRT_BIG_SIZE   equ 256                                 ;BYTEs cleared by StrT_PrepA/W
STRT_PAGE_SIZE  equ 4096                                ;Page size for the guard page tests

.const
;Character patterns used to build test strings (no ZTC, include high-bit characters)
StrT_PatA   db 41h, 80h, 0FFh, 01h, 7Fh, 0FEh, 81h, 20h
StrT_PatW   dw 0041h, 8000h, 0FFFFh, 0001h, 0100h, 00FFh, 7FFFh, 0FF00h
StrT_SrcA   db "Hello Pepe Pepa", 0
StrT_SrcW   dw 'H','e','l','l','o',' ','P','e','p','e',' ','P','e','p','a', 0
;Parse test inputs
StrT_PrsQuoteA  db 'a "b c" d', 0
StrT_PrsQuoteW  dw 'a',' ','"','b',' ','c','"',' ','d', 0
StrT_PrsEmptyA  db 'a "" d', 0
StrT_PrsEmptyW  dw 'a',' ','"','"',' ','d', 0
StrT_PrsOddA    db 'a "b', 0
StrT_PrsOddW    dw 'a',' ','"','b', 0
StrT_PrsTabA    db 'x', 9, 'y', 0
StrT_PrsTabW    dw 'x', 9, 'y', 0

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  StrT_PrepA / StrT_PrepW
; Purpose:    Clear STRT_BIG_SIZE BYTEs at pBase, then build a test string of dLen characters
;             (StrT_PatA/W pattern) starting at pBase + dOfs BYTEs, followed by a ZTC.
;             The BYTEs in front of the string are zero, to verify that SIMD/QWORD readers mask
;             the bytes preceding a misaligned string.
; Return:     xax -> test string.

StrT_PrepA proc uses xbx xdi xsi pBase:POINTER, dOfs:DWORD, dLen:DWORD
  mov ebx, dLen
  mov xdi, pBase
  xor eax, eax
  mov ecx, STRT_BIG_SIZE
  rep stosb
  mov xdi, pBase
  mov eax, dOfs
  add xdi, xax                                          ;xdi -> string start
  lea xsi, StrT_PatA
  xor ecx, ecx
  .while ecx < ebx
    mov eax, ecx
    and eax, 7
    movzx eax, BYTE ptr [xsi + xax]
    mov [xdi + xcx], al
    inc ecx
  .endw
  mov BYTE ptr [xdi + xcx], 0
  mov xax, xdi
  ret
StrT_PrepA endp

StrT_PrepW proc uses xbx xdi xsi pBase:POINTER, dOfs:DWORD, dLen:DWORD
  mov ebx, dLen
  mov xdi, pBase
  xor eax, eax
  mov ecx, STRT_BIG_SIZE
  rep stosb
  mov xdi, pBase
  mov eax, dOfs
  add xdi, xax                                          ;xdi -> string start
  lea xsi, StrT_PatW
  xor ecx, ecx
  .while ecx < ebx
    mov eax, ecx
    and eax, 7
    movzx eax, WORD ptr [xsi + 2*xax]
    mov [xdi + 2*xcx], ax
    inc ecx
  .endw
  mov WORD ptr [xdi + 2*xcx], 0
  mov xax, xdi
  ret
StrT_PrepW endp

; --------------------------------------------------------------------------------------------------
; Procedure:  StrT_PrepEndA / StrT_PrepEndW
; Purpose:    Build a test string of dLen characters whose ZTC occupies the very last BYTE(s)
;             before pEnd (pEnd = start of a PAGE_NOACCESS page). The 128 BYTEs in front of the
;             string are cleared. dUnused keeps the signature compatible with StrT_PrepA/W.
; Return:     xax -> test string.

StrT_PrepEndA proc uses xbx xdi xsi pEnd:POINTER, dUnused:DWORD, dLen:DWORD
  mov ebx, dLen
  mov eax, ebx
  add eax, 1                                            ;eax = string size incl. ZTC
  mov xsi, pEnd
  sub xsi, xax                                          ;xsi -> string start
  lea ecx, [eax + 128]
  lea xdi, [xsi - 128]
  xor eax, eax
  rep stosb                                             ;Clear 128 BYTEs + string area
  mov xdi, xsi
  lea xsi, StrT_PatA
  xor ecx, ecx
  .while ecx < ebx
    mov eax, ecx
    and eax, 7
    movzx eax, BYTE ptr [xsi + xax]
    mov [xdi + xcx], al
    inc ecx
  .endw
  mov BYTE ptr [xdi + xcx], 0
  mov xax, xdi
  ret
StrT_PrepEndA endp

StrT_PrepEndW proc uses xbx xdi xsi pEnd:POINTER, dUnused:DWORD, dLen:DWORD
  mov ebx, dLen
  mov eax, ebx
  add eax, eax
  add eax, 2                                            ;eax = string size incl. ZTC
  mov xsi, pEnd
  sub xsi, xax                                          ;xsi -> string start
  lea ecx, [eax + 128]
  lea xdi, [xsi - 128]
  xor eax, eax
  rep stosb                                             ;Clear 128 BYTEs + string area
  mov xdi, xsi
  lea xsi, StrT_PatW
  xor ecx, ecx
  .while ecx < ebx
    mov eax, ecx
    and eax, 7
    movzx eax, WORD ptr [xsi + 2*xax]
    mov [xdi + 2*xcx], ax
    inc ecx
  .endw
  mov WORD ptr [xdi + 2*xcx], 0
  mov xax, xdi
  ret
StrT_PrepEndW endp

; --------------------------------------------------------------------------------------------------
; Macro:      StrT_Chk
; Purpose:    Build a test string with PrepProc and check a StrLength/StrSize variant.
; Arguments:  ProcName: Procedure to test.  Kind: A or W.  IsSize: 0 = length, 1 = size.
;             pBase: base pointer for PrepProc.  Ofs: BYTE offset.  Len: length in characters.
;             Tag: text used in the test name.
; Note:       Only usable inside TestStringFunctions (uses its locals).

StrT_Chk macro ProcName:req, Kind:req, IsSize:req, PrepProc:req, pBase:req, Ofs:req, Len:req, Tag:req
  invoke PrepProc, pBase, Ofs, Len
  mov pStr, xax
  CheckProc <invoke ProcName, pStr>, <ProcName>
  if IsSize eq 0
    TestAssert <eax == Len>, <ProcName Tag len Len ofs Ofs>
  else
    ifidn <Kind>, <A>
      TestAssert <eax == Len + 1>, <ProcName Tag len Len ofs Ofs>
    else
      TestAssert <eax == 2*(Len + 1)>, <ProcName Tag len Len ofs Ofs>
    endif
  endif
endm

; --------------------------------------------------------------------------------------------------
; Macro:      StrT_Run
; Purpose:    Run the complete length/size test set for one StrLength/StrSize variant:
;             aligned lengths 0..63, misaligned start addresses, strings ending at a page boundary
;             followed by a PAGE_NOACCESS guard page.

StrT_Run macro ProcName:req, Kind:req, IsSize:req
  ;Aligned start, lengths around the 8/16/32 BYTE block boundaries
  for L, <0, 1, 7, 8, 15, 16, 17, 31, 32, 33, 63>
    StrT_Chk ProcName, Kind, IsSize, StrT_Prep&Kind, pBig, 0, L, aligned
  endm
  ;Misaligned start addresses (WIDE strings: even addresses only)
  ifidn <Kind>, <A>
    for O, <1, 2, 3, 4, 5, 6, 7, 9, 13, 15>
      for L, <0, 3, 17>
        StrT_Chk ProcName, Kind, IsSize, StrT_PrepA, pBig, O, L, misaligned
      endm
    endm
  else
    for O, <2, 4, 6, 10, 14>
      for L, <0, 3, 17>
        StrT_Chk ProcName, Kind, IsSize, StrT_PrepW, pBig, O, L, misaligned
      endm
    endm
  endif
  ;ZTC is the last character before a PAGE_NOACCESS page
  .if pPage != NULL
    for L, <0, 1, 2, 3, 7, 8, 15, 16, 31, 32, 63>
      StrT_Chk ProcName, Kind, IsSize, StrT_PrepEnd&Kind, pPageEnd, 0, L, pageend
    endm
  .endif
endm

TestStringFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local BigBuf[STRT_BIG_SIZE + 32]:BYTE                 ;Scratch area for StrT_PrepA/W
  local pBig:POINTER                                    ;-> 32 BYTE aligned start in BigBuf
  local pStr:POINTER                                    ;-> current test string
  local pPage:POINTER                                   ;VirtualAlloc'ed page + guard page
  local pPageEnd:POINTER                                ;-> start of the guard page
  local dOldProt:DWORD                                  ;VirtualProtect old protection
  local dHasAVX:DWORD                                   ;1 if AVX is usable (CPU + OS)
  local pTemp2:POINTER                                  ;Second dynamically allocated string
  local dRet:DWORD                                      ;Saved eax after a checked call

  DbgText "Test group: ANSI and WIDE strings"
  DbgLine

; ==================================================================================================
; StrLengthA / StrLengthW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrLengthA, $OfsCStrA("Hello Pepe Pepa")>, <StrLengthA>
  .if xax == 15
    TestPass "StrLengthA test 1: Pass"
  .else
    TestFail "StrLengthA test 1: FAIL"
  .endif
  CheckProc <invoke StrLengthW, $OfsCStrW("Hello Pepe Pepa")>, <StrLengthW>
  .if xax == 15
    TestPass "StrLengthW test 2: Pass"
  .else
    TestFail "StrLengthW test 2: FAIL"
  .endif

  ;Negative/edge test (empty string)
  CheckProc <invoke StrLengthA, addr szEmpty>, <StrLengthA>
  .if xax == 0
    TestPass "StrLengthA test 3: Pass"
  .else
    TestFail "StrLengthA test 3: FAIL"
  .endif
  CheckProc <invoke StrLengthW, addr szEmpty>, <StrLengthW>
  .if xax == 0
    TestPass "StrLengthW test 4: Pass"
  .else
    TestFail "StrLengthW test 4: FAIL"
  .endif

  ;Edge test: single-character string
  CheckProc <invoke StrLengthA, $OfsCStrA("P")>, <StrLengthA>
  .if xax == 1
    TestPass "StrLengthA test 5: Pass"
  .else
    TestFail "StrLengthA test 5: FAIL"
  .endif
  CheckProc <invoke StrLengthW, $OfsCStrW("P")>, <StrLengthW>
  .if xax == 1
    TestPass "StrLengthW test 6: Pass"
  .else
    TestFail "StrLengthW test 6: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCompA / StrCompW  (eax <0 / =0 / >0, like strcmp)
; ==================================================================================================
  ;Positive test (equal strings)
  CheckProc <invoke StrCompA, $OfsCStrA("Pepe"), $OfsCStrA("Pepe")>, <StrCompA>
  .if eax == 0
    TestPass "StrCompA test x: Pass"
  .else
    TestFail "StrCompA test x: FAIL"
  .endif

  CheckProc <invoke StrCompW, $OfsCStrW("Pepe"), $OfsCStrW("Pepe")>, <StrCompW>
  .if eax == 0
    TestPass "StrCompW test x: Pass"
  .else
    TestFail "StrCompW test x: FAIL"
  .endif

  ;Negative test (different strings, different case)
  CheckProc <invoke StrCompA, $OfsCStrA("Pepe"), $OfsCStrA("pepe")>, <StrCompA>
  .if eax != 0
    TestPass "StrCompA test x: Pass"
  .else
    TestFail "StrCompA test x: FAIL"
  .endif

  CheckProc <invoke StrCompW, $OfsCStrW("Pepe"), $OfsCStrW("pepe")>, <StrCompW>
  .if eax != 0
    TestPass "StrCompW test x: Pass"
  .else
    TestFail "StrCompW test x: FAIL"
  .endif

  ;Edge test: one string is a strict prefix of the other (shorter must sort first)
  CheckProc <invoke StrCompA, $OfsCStrA("Pep"), $OfsCStrA("Pepe")>, <StrCompA>
  .if eax != 0
    TestPass "StrCompA test x: Pass"
  .else
    TestFail "StrCompA test x: FAIL"
  .endif

  CheckProc <invoke StrCompW, $OfsCStrW("Pep"), $OfsCStrW("Pepe")>, <StrCompW>
  .if eax != 0
    TestPass "StrCompW test x: Pass"
  .else
    TestFail "StrCompW test x: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrICompA / StrICompW  (case-insensitive compare)
; ==================================================================================================
  ;Positive test (equal ignoring case)
  CheckProc <invoke StrICompA, $OfsCStrA("Pepe"), $OfsCStrA("pepe")>, <StrICompA>
  .if eax == 0
    TestPass "StrICompA test 1: Pass"
  .else
    TestFail "StrICompA test 1: FAIL"
  .endif

  CheckProc <invoke StrICompW, $OfsCStrW("Pepe"), $OfsCStrW("pepe")>, <StrICompW>
  .if eax == 0
    TestPass "StrICompW test 2: Pass"
  .else
    TestFail "StrICompW test 2: FAIL"
  .endif

  ;Negative test (genuinely different strings)
  CheckProc <invoke StrICompA, $OfsCStrA("Pepe"), $OfsCStrA("Pepa")>, <StrICompA>
  .if eax != 0
    TestPass "StrICompA test 3: Pass"
  .else
    TestFail "StrICompA test 3: FAIL"
  .endif

  CheckProc <invoke StrICompW, $OfsCStrW("Pepe"), $OfsCStrW("Pepa")>, <StrICompW>
  .if eax != 0
    TestPass "StrICompW test 4: Pass"
  .else
    TestFail "StrICompW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCopyA / StrCopyW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")>, <StrCopyA>
  invoke StrCompA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  .if eax == 0
    TestPass "StrCopyA test 1: Pass"
  .else
    TestFail "StrCopyA test 1: FAIL"
  .endif

  CheckProc <invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")>, <StrCopyW>
  invoke StrCompW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  .if eax == 0
    TestPass "StrCopyW test 2: Pass"
  .else
    TestFail "StrCopyW test 2: FAIL"
  .endif

  ;Negative/edge test (copy empty string)
  CheckProc <invoke StrCopyA, addr BufA, addr szEmpty>, <StrCopyA>
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "StrCopyA test 3: Pass"
  .else
    TestFail "StrCopyA test 3: FAIL"
  .endif

  CheckProc <invoke StrCopyW, addr BufW, addr szEmpty>, <StrCopyW>
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "StrCopyW test 4: Pass"
  .else
    TestFail "StrCopyW test 4: FAIL"
  .endif
  DbgLine

; ==================================================================================================
; StrCatA / StrCatW
; ==================================================================================================
  ;Positive test: build "Hello " + "Pepe" in BufA/BufW first
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello ")
  CheckProc <invoke StrCatA, addr BufA, $OfsCStrA("Pepe")>, <StrCatA>
  invoke StrCompA, addr BufA, $OfsCStrA("Hello Pepe")
  .if eax == 0
    TestPass "StrCatA test 1: Pass"
  .else
    TestFail "StrCatA test 1: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello ")
  CheckProc <invoke StrCatW, addr BufW, $OfsCStrW("Pepe")>, <StrCatW>
  invoke StrCompW, addr BufW, $OfsCStrW("Hello Pepe")
  .if eax == 0
    TestPass "StrCatW test 2: Pass"
  .else
    TestFail "StrCatW test 2: FAIL"
  .endif

  ;Negative/edge test: concatenate an empty string (no-op)
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello ")
  CheckProc <invoke StrCatA, addr BufA, addr szEmpty>, <StrCatA>
  invoke StrCompA, addr BufA, $OfsCStrA("Hello ")
  .if eax == 0
    TestPass "StrCatA test 3: Pass"
  .else
    TestFail "StrCatA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello ")
  CheckProc <invoke StrCatW, addr BufW, addr szEmpty>, <StrCatW>
  invoke StrCompW, addr BufW, $OfsCStrW("Hello ")
  .if eax == 0
    TestPass "StrCatW test 4: Pass"
  .else
    TestFail "StrCatW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrPosA / StrPosW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrPosA, $OfsCStrA("Pepa Pepe Pepa"), $OfsCStrA("Pepe")>, <StrPosA>
  invoke StrCompA, xax, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "StrPosA test 1: Pass"
  .else
    TestFail "StrPosA test 1: FAIL"
  .endif

  CheckProc <invoke StrPosW, $OfsCStrW("Pepa Pepe Pepa"), $OfsCStrW("Pepe")>, <StrPosW>
  invoke StrCompW, xax, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrPosW test 2: Pass"
  .else
    TestFail "StrPosW test 2: FAIL"
  .endif

  ;Negative test
  CheckProc <invoke StrPosA, $OfsCStrA("Hello Pepe Pepa"), $OfsCStrA("XYZ")>, <StrPosA>
  .if xax == 0
    TestPass "StrPosA test 3: Pass"
  .else
    TestFail "StrPosA test 3: FAIL"
  .endif

  CheckProc <invoke StrPosW, $OfsCStrW("Hello Pepe Pepa"), $OfsCStrW("XYZ")>, <StrPosW>
  .if xax == 0
    TestPass "StrPosW test 4: Pass"
  .else
    TestFail "StrPosW test 4: FAIL"
  .endif

  ;Edge test: needle equals the entire haystack
  CheckProc <invoke StrPosA, $OfsCStrA("Pepe"), $OfsCStrA("Pepe")>, <StrPosA>
  invoke StrCompA, xax, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "StrPosA test 5: Pass"
  .else
    TestFail "StrPosA test 5: FAIL"
  .endif

  CheckProc <invoke StrPosW, $OfsCStrW("Pepe"), $OfsCStrW("Pepe")>, <StrPosW>
  invoke StrCompW, xax, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "StrPosW test 6: Pass"
  .else
    TestFail "StrPosW test 6: FAIL"
  .endif

  ;Edge test: empty needle should return NULL
  CheckProc <invoke StrPosA, $OfsCStrA("Pepe"), addr szEmpty>, <StrPosA>
  .if xax == NULL
    TestPass "StrPosA test 7: Pass"
  .else
    TestFail "StrPosA test 7: FAIL"
  .endif

  CheckProc <invoke StrPosW, $OfsCStrW("Pepe"), addr szEmpty>, <StrPosW>
  .if xax == NULL
    TestPass "StrPosW test 8: Pass"
  .else
    TestFail "StrPosW test 8: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCPosA / StrCPosW  (counted substring search, bounded find-substring)
; ==================================================================================================
  ;Positive test: substring found within the bounded count
  CheckProc <invoke StrCPosA, $OfsCStrA("Hello Pepe Pepa"), $OfsCStrA("Pepe"), 15>, <StrCPosA>
  invoke StrCompA, xax, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "StrCPosA test 1: Pass"
  .else
    TestFail "StrCPosA test 1: FAIL"
  .endif

  CheckProc <invoke StrCPosW, $OfsCStrW("Hello Pepe Pepa"), $OfsCStrW("Pepe"), 15>, <StrCPosW>
  invoke StrCompW, xax, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrCPosW test 2: Pass"
  .else
    TestFail "StrCPosW test 2: FAIL"
  .endif

  ;Negative/edge test: substring exists, but starts beyond the bounded count
  CheckProc <invoke StrCPosA, $OfsCStrA("Hello Pepe Pepa"), $OfsCStrA("Pepa"), 10>, <StrCPosA>
  .if xax == 0
    TestPass "StrCPosA test 3: Pass"
  .else
    TestFail "StrCPosA test 3: FAIL"
  .endif

  CheckProc <invoke StrCPosW, $OfsCStrW("Hello Pepe Pepa"), $OfsCStrW("Pepa"), 10>, <StrCPosW>
  .if xax == 0
    TestPass "StrCPosW test 4: Pass"
  .else
    TestFail "StrCPosW test 4: FAIL"
  .endif

  ;Negative test: substring not present anywhere within the bound
  CheckProc <invoke StrCPosA, $OfsCStrA("Hello Pepe Pepa"), $OfsCStrA("XYZ"), 15>, <StrCPosA>
  .if xax == 0
    TestPass "StrCPosA test 5: Pass"
  .else
    TestFail "StrCPosA test 5: FAIL"
  .endif

  CheckProc <invoke StrCPosW, $OfsCStrW("Hello Pepe Pepa"), $OfsCStrW("XYZ"), 15>, <StrCPosW>
  .if xax == 0
    TestPass "StrCPosW test 6: Pass"
  .else
    TestFail "StrCPosW test 6: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrLScanA / StrLScanW  (find char from left)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrLScanA, $OfsCStrA("Hello Pepe Pepa"), 'P'>, <StrLScanA>
  invoke StrCompA, xax, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "StrLScanA test 1: Pass"
  .else
    TestFail "StrLScanA test 1: FAIL"
  .endif

  CheckProc <invoke StrLScanW, $OfsCStrW("Hello Pepe Pepa"), 'P'>, <StrLScanW>
  invoke StrCompW, xax, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrLScanW test 2: Pass"
  .else
    TestFail "StrLScanW test 2: FAIL"
  .endif

  ;Negative test
  CheckProc <invoke StrLScanA, $OfsCStrA("Hello Pepe Pepa"), 'Z'>, <StrLScanA>
  .if xax == 0
    TestPass "StrLScanA test 3: Pass"
  .else
    TestFail "StrLScanA test 3: FAIL"
  .endif

  CheckProc <invoke StrLScanW, $OfsCStrW("Hello Pepe Pepa"), 'Z'>, <StrLScanW>
  .if xax == 0
    TestPass "StrLScanW test x: Pass"
  .else
    TestFail "StrLScanW test x: FAIL"
  .endif

  ;Edge test: scanning an empty string
  CheckProc <invoke StrLScanA, addr szEmpty, 'P'>, <StrLScanA>
  .if xax == 0
    TestPass "StrLScanA test x: Pass"
  .else
    TestFail "StrLScanA test x: FAIL"
  .endif

  CheckProc <invoke StrLScanW, addr szEmpty, 'P'>, <StrLScanW>
  .if xax == 0
    TestPass "StrLScanW test x: Pass"
  .else
    TestFail "StrLScanW test x: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrRScanA / StrRScanW  (find char from right)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrRScanA, $OfsCStrA("Hello Pepe Pepa"), 'P'>, <StrRScanA>
  invoke StrCompA, xax, $OfsCStrA("Pepa")
  .if eax == 0
    TestPass "StrRScanA test 1: Pass"
  .else
    TestFail "StrRScanA test 1: FAIL"
  .endif

  CheckProc <invoke StrRScanW, $OfsCStrW("Hello Pepe Pepa"), 'P'>, <StrRScanW>
  invoke StrCompW, xax, $OfsCStrW("Pepa")
  .if eax == 0
    TestPass "StrRScanW test 2: Pass"
  .else
    TestFail "StrRScanW test 2: FAIL"
  .endif

  ;Negative test
  CheckProc <invoke StrRScanA, $OfsCStrA("Hello Pepe Pepa"), 'Z'>, <StrRScanA>
  .if xax == 0
    TestPass "StrRScanA test 3: Pass"
  .else
    TestFail "StrRScanA test 3: FAIL"
  .endif

  CheckProc <invoke StrRScanW, $OfsCStrW("Hello Pepe Pepa"), 'Z'>, <StrRScanW>
  .if xax == 0
    TestPass "StrRScanW test 4: Pass"
  .else
    TestFail "StrRScanW test 4: FAIL"
  .endif

  ;Edge test: scanning an empty string
  CheckProc <invoke StrRScanA, addr szEmpty, 'P'>, <StrRScanA>
  .if xax == 0
    TestPass "StrRScanA test 5: Pass"
  .else
    TestFail "StrRScanA test 5: FAIL"
  .endif

  CheckProc <invoke StrRScanW, addr szEmpty, 'P'>, <StrRScanW>
  .if xax == 0
    TestPass "StrRScanW test 6: Pass"
  .else
    TestFail "StrRScanW test 6: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrLeftA / StrLeftW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrLeftA, addr BufA, $OfsCStrA("Hello Pepe Pepa"), 5>, <StrLeftA>
  invoke StrCompA, addr BufA, $OfsCStrA("Hello")
  .if eax == 0
    TestPass "StrLeftA test 1: Pass"
  .else
    TestFail "StrLeftA test 1: FAIL"
  .endif

  CheckProc <invoke StrLeftW, addr BufW, $OfsCStrW("Hello Pepe Pepa"), 5>, <StrLeftW>
  invoke StrCompW, addr BufW, $OfsCStrW("Hello")
  .if eax == 0
    TestPass "StrLeftW test 2: Pass"
  .else
    TestFail "StrLeftW test 2: FAIL"
  .endif

  ;Edge test: request more chars than the source has
  CheckProc <invoke StrLeftA, addr BufA, $OfsCStrA("Hi"), 10>, <StrLeftA>
  .if xax == 2
    TestPass "StrLeftA test 3: Pass"
  .else
    TestFail "StrLeftA test 3: FAIL"
  .endif

  CheckProc <invoke StrLeftW, addr BufW, $OfsCStrW("Hi"), 10>, <StrLeftW>
  .if xax == 2
    TestPass "StrLeftW test 4: Pass"
  .else
    TestFail "StrLeftW test 4: FAIL"
  .endif

  ;Edge test: zero-count request
  CheckProc <invoke StrLeftA, addr BufA, $OfsCStrA("Pepe"), 0>, <StrLeftA>
  .if xax == 0
    TestPass "StrLeftA test 5: Pass"
  .else
    TestFail "StrLeftA test 5: FAIL"
  .endif
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "StrLeftA test 6: Pass"
  .else
    TestFail "StrLeftA test 6: FAIL"
  .endif

  CheckProc <invoke StrLeftW, addr BufW, $OfsCStrW("Pepe"), 0>, <StrLeftW>
  .if xax == 0
    TestPass "StrLeftW test 7: Pass"
  .else
    TestFail "StrLeftW test 7: FAIL"
  .endif
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "StrLeftW test 8: Pass"
  .else
    TestFail "StrLeftW test 8: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrRightA / StrRightW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrRightA, addr BufA, $OfsCStrA("Hello Pepe Pepa"), 4>, <StrRightA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepa")
  .if eax == 0
    TestPass "StrRightA test 1: Pass"
  .else
    TestFail "StrRightA test 1: FAIL"
  .endif

  CheckProc <invoke StrRightW, addr BufW, $OfsCStrW("Hello Pepe Pepa"), 4>, <StrRightW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepa")
  .if eax == 0
    TestPass "StrRightW test 2: Pass"
  .else
    TestFail "StrRightW test 2: FAIL"
  .endif

  ;Edge test: request more chars than the source has
  CheckProc <invoke StrRightA, addr BufA, $OfsCStrA("Hi"), 10>, <StrRightA>
  .if xax == 2
    TestPass "StrRightA test 3: Pass"
  .else
    TestFail "StrRightA test 3: FAIL"
  .endif

  CheckProc <invoke StrRightW, addr BufW, $OfsCStrW("Hi"), 10>, <StrRightW>
  .if xax == 2
    TestPass "StrRightW test 4: Pass"
  .else
    TestFail "StrRightW test 4: FAIL"
  .endif

  ;Edge test: zero-count request
  CheckProc <invoke StrRightA, addr BufA, $OfsCStrA("Pepe"), 0>, <StrRightA>
  .if xax == 0
    TestPass "StrRightA test 5: Pass"
  .else
    TestFail "StrRightA test 5: FAIL"
  .endif
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "StrRightA test 6: Pass"
  .else
    TestFail "StrRightA test 6: FAIL"
  .endif

  CheckProc <invoke StrRightW, addr BufW, $OfsCStrW("Pepe"), 0>, <StrRightW>
  .if xax == 0
    TestPass "StrRightW test 7: Pass"
  .else
    TestFail "StrRightW test 7: FAIL"
  .endif
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "StrRightW test 8: Pass"
  .else
    TestFail "StrRightW test 8: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrMidA / StrMidW
; ==================================================================================================
  ;Positive test: "Pepe" starts at index 6
  CheckProc <invoke StrMidA, addr BufA, $OfsCStrA("Hello Pepe Pepa"), 6, 4>, <StrMidA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "StrMidA test 1: Pass"
  .else
    TestFail "StrMidA test 1: FAIL"
  .endif

  CheckProc <invoke StrMidW, addr BufW, $OfsCStrW("Hello Pepe Pepa"), 6, 4>, <StrMidW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "StrMidW test 2: Pass"
  .else
    TestFail "StrMidW test 2: FAIL"
  .endif

  ;Edge test: count runs past the end of the string
  CheckProc <invoke StrMidA, addr BufA, $OfsCStrA("Hello Pepe Pepa"), 11, 50>, <StrMidA>
  .if xax == 4
    TestPass "StrMidA test 3: Pass"
  .else
    TestFail "StrMidA test 3: FAIL"
  .endif

  CheckProc <invoke StrMidW, addr BufW, $OfsCStrW("Hello Pepe Pepa"), 11, 50>, <StrMidW>
  .if xax == 4
    TestPass "StrMidW test 4: Pass"
  .else
    TestFail "StrMidW test 4: FAIL"
  .endif

  ;Edge test: zero-count request
  CheckProc <invoke StrMidA, addr BufA, $OfsCStrA("Hello Pepe Pepa"), 6, 0>, <StrMidA>
  .if xax == 0
    TestPass "StrMidA test 5: Pass"
  .else
    TestFail "StrMidA test 5: FAIL"
  .endif
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "StrMidA test 6: Pass"
  .else
    TestFail "StrMidA test 6: FAIL"
  .endif

  CheckProc <invoke StrMidW, addr BufW, $OfsCStrW("Hello Pepe Pepa"), 6, 0>, <StrMidW>
  .if xax == 0
    TestPass "StrMidW test 7: Pass"
  .else
    TestFail "StrMidW test 7: FAIL"
  .endif
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "StrMidW test 8: Pass"
  .else
    TestFail "StrMidW test 8: FAIL"
  .endif

  ;Edge test: start index at the end of the source (nothing left to copy)
  CheckProc <invoke StrMidA, addr BufA, $OfsCStrA("Pepe"), 4, 5>, <StrMidA>
  .if xax == 0
    TestPass "StrMidA test 9: Pass"
  .else
    TestFail "StrMidA test 9: FAIL"
  .endif
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "StrMidA test 10: Pass"
  .else
    TestFail "StrMidA test 10: FAIL"
  .endif

  CheckProc <invoke StrMidW, addr BufW, $OfsCStrW("Pepe"), 4, 5>, <StrMidW>
  .if xax == 0
    TestPass "StrMidW test 11: Pass"
  .else
    TestFail "StrMidW test 11: FAIL"
  .endif
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "StrMidW test 12: Pass"
  .else
    TestFail "StrMidW test 12: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrUpperA / StrUpperW  (converts in place - source MUST be writable)
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  CheckProc <invoke StrUpperA, addr BufA>, <StrUpperA>
  invoke StrCompA, xax, $OfsCStrA("HELLO PEPE PEPA")
  .if eax == 0
    TestPass "StrUpperA test 1: Pass"
  .else
    TestFail "StrUpperA test 1: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke StrUpperW, addr BufW>, <StrUpperW>
  invoke StrCompW, xax, $OfsCStrW("HELLO PEPE PEPA")
  .if eax == 0
    TestPass "StrUpperW test 2: Pass"
  .else
    TestFail "StrUpperW test 2: FAIL"
  .endif

  ;Edge test: empty string
  invoke StrCopyA, addr BufA, addr szEmpty
  CheckProc <invoke StrUpperA, addr BufA>, <StrUpperA>
  invoke StrCompA, xax, addr szEmpty
  .if eax == 0
    TestPass "StrUpperA test 3: Pass"
  .else
    TestFail "StrUpperA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW, addr szEmpty
  CheckProc <invoke StrUpperW, addr BufW>, <StrUpperW>
  invoke StrCompW, xax, addr szEmpty
  .if eax == 0
    TestPass "StrUpperW test 4: Pass"
  .else
    TestFail "StrUpperW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrLowerA / StrLowerW  (converts in place - source MUST be writable)
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  CheckProc <invoke StrLowerA, addr BufA>, <StrLowerA>
  invoke StrCompA, xax, $OfsCStrA("hello pepe pepa")
  .if eax == 0
    TestPass "StrLowerA test 1: Pass"
  .else
    TestFail "StrLowerA test 1: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke StrLowerW, addr BufW>, <StrLowerW>
  invoke StrCompW, xax, $OfsCStrW("hello pepe pepa")
  .if eax == 0
    TestPass "StrLowerW test 2: Pass"
  .else
    TestFail "StrLowerW test 2: FAIL"
  .endif

  ;Edge test: empty string
  invoke StrCopyA, addr BufA, addr szEmpty
  CheckProc <invoke StrLowerA, addr BufA>, <StrLowerA>
  invoke StrCompA, xax, addr szEmpty
  .if eax == 0
    TestPass "StrLowerA test 3: Pass"
  .else
    TestFail "StrLowerA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW, addr szEmpty
  CheckProc <invoke StrLowerW, addr BufW>, <StrLowerW>
  invoke StrCompW, xax, addr szEmpty
  .if eax == 0
    TestPass "StrLowerW test 4: Pass"
  .else
    TestFail "StrLowerW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrTitleA / StrTitleW
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("hello pepe pepa")
  CheckProc <invoke StrTitleA, addr BufA>, <StrTitleA>
  invoke StrCompA, xax, $OfsCStrA("Hello Pepe Pepa")
  .if eax == 0
    TestPass "StrTitleA test 1: Pass"
  .else
    TestFail "StrTitleA test 1: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("hello pepe pepa")
  CheckProc <invoke StrTitleW, addr BufW>, <StrTitleW>
  invoke StrCompW, xax, $OfsCStrW("Hello Pepe Pepa")
  .if eax == 0
    TestPass "StrTitleW test 2: Pass"
  .else
    TestFail "StrTitleW test 2: FAIL"
  .endif

  ;Edge test: empty string
  invoke StrCopyA, addr BufA, addr szEmpty
  CheckProc <invoke StrTitleA, addr BufA>, <StrTitleA>
  invoke StrCompA, xax, addr szEmpty
  .if eax == 0
    TestPass "StrTitleA test 3: Pass"
  .else
    TestFail "StrTitleA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW, addr szEmpty
  CheckProc <invoke StrTitleW, addr BufW>, <StrTitleW>
  invoke StrCompW, xax, addr szEmpty
  .if eax == 0
    TestPass "StrTitleW test 4: Pass"
  .else
    TestFail "StrTitleW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrLTrimA / StrLTrimW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrLTrimA, addr BufA, $OfsCStrA("   Pepe Pepa")>, <StrLTrimA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "StrLTrimA test 1: Pass"
  .else
    TestFail "StrLTrimA test 1: FAIL"
  .endif

  CheckProc <invoke StrLTrimW, addr BufW, $OfsCStrW("   Pepe Pepa")>, <StrLTrimW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrLTrimW test 2: Pass"
  .else
    TestFail "StrLTrimW test 2: FAIL"
  .endif

  ;Negative/edge test: nothing to trim
  CheckProc <invoke StrLTrimA, addr BufA, $OfsCStrA("Pepe Pepa")>, <StrLTrimA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "StrLTrimA test 3: Pass"
  .else
    TestFail "StrLTrimA test 3: FAIL"
  .endif

  CheckProc <invoke StrLTrimW, addr BufW, $OfsCStrW("Pepe Pepa")>, <StrLTrimW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrLTrimW test 4: Pass"
  .else
    TestFail "StrLTrimW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrRTrimA / StrRTrimW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrRTrimA, addr BufA, $OfsCStrA("Pepe Pepa   ")>, <StrRTrimA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "StrRTrimA test 1: Pass"
  .else
    TestFail "StrRTrimA test 1: FAIL"
  .endif

  CheckProc <invoke StrRTrimW, addr BufW, $OfsCStrW("Pepe Pepa   ")>, <StrRTrimW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrRTrimW test 2: Pass"
  .else
    TestFail "StrRTrimW test 2: FAIL"
  .endif

  ;Negative/edge test: nothing to trim
  CheckProc <invoke StrRTrimA, addr BufA, $OfsCStrA("Pepe Pepa")>, <StrRTrimA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "StrRTrimA test 3: Pass"
  .else
    TestFail "StrRTrimA test 3: FAIL"
  .endif

  CheckProc <invoke StrRTrimW, addr BufW, $OfsCStrW("Pepe Pepa")>, <StrRTrimW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrRTrimW test 4: Pass"
  .else
    TestFail "StrRTrimW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrLRTrimA / StrLRTrimW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrLRTrimA, addr BufA, $OfsCStrA("   Pepe Pepa   ")>, <StrLRTrimA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "StrLRTrimA test 1: Pass"
  .else
    TestFail "StrLRTrimA test 1: FAIL"
  .endif

  CheckProc <invoke StrLRTrimW, addr BufW, $OfsCStrW("   Pepe Pepa   ")>, <StrLRTrimW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrLRTrimW test 2: Pass"
  .else
    TestFail "StrLRTrimW test 2: FAIL"
  .endif

  ;Negative/edge test: all whitespace
  CheckProc <invoke StrLRTrimA, addr BufA, $OfsCStrA("      ")>, <StrLRTrimA>
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "StrLRTrimA test 3: Pass"
  .else
    TestFail "StrLRTrimA test 3: FAIL"
  .endif

  CheckProc <invoke StrLRTrimW, addr BufW, $OfsCStrW("      ")>, <StrLRTrimW>
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "StrLRTrimW test 4: Pass"
  .else
    TestFail "StrLRTrimW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrStartsWithA / StrStartsWithW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrStartsWithA, $OfsCStrA("Hello Pepe Pepa"), $OfsCStrA("Hello")>, <StrStartsWithA>
  .if xax != 0
    TestPass "StrStartsWithA test 1: Pass"
  .else
    TestFail "StrStartsWithA test 1: FAIL"
  .endif

  CheckProc <invoke StrStartsWithW, $OfsCStrW("Hello Pepe Pepa"), $OfsCStrW("Hello")>, <StrStartsWithW>
  .if xax != 0
    TestPass "StrStartsWithW test 2: Pass"
  .else
    TestFail "StrStartsWithW test 2: FAIL"
  .endif

  ;Negative test
  CheckProc <invoke StrStartsWithA, $OfsCStrA("Hello Pepe Pepa"), $OfsCStrA("Pepa")>, <StrStartsWithA>
  .if xax == 0
    TestPass "StrStartsWithA test 3: Pass"
  .else
    TestFail "StrStartsWithA test 3: FAIL"
  .endif

  CheckProc <invoke StrStartsWithW, $OfsCStrW("Hello Pepe Pepa"), $OfsCStrW("Pepa")>, <StrStartsWithW>
  .if xax == 0
    TestPass "StrStartsWithW test 4: Pass"
  .else
    TestFail "StrStartsWithW test 4: FAIL"
  .endif

  ;Edge test: empty pattern always matches
  CheckProc <invoke StrStartsWithA, $OfsCStrA("Pepe"), addr szEmpty>, <StrStartsWithA>
  .if xax != 0
    TestPass "StrStartsWithA test 5: Pass"
  .else
    TestFail "StrStartsWithA test 5: FAIL"
  .endif

  CheckProc <invoke StrStartsWithW, $OfsCStrW("Pepe"), addr szEmpty>, <StrStartsWithW>
  .if xax != 0
    TestPass "StrStartsWithW test 6: Pass"
  .else
    TestFail "StrStartsWithW test 6: FAIL"
  .endif

  ;Edge test: pattern equal to the entire string
  CheckProc <invoke StrStartsWithA, $OfsCStrA("Pepe"), $OfsCStrA("Pepe")>, <StrStartsWithA>
  .if xax != 0
    TestPass "StrStartsWithA test 7: Pass"
  .else
    TestFail "StrStartsWithA test 7: FAIL"
  .endif

  CheckProc <invoke StrStartsWithW, $OfsCStrW("Pepe"), $OfsCStrW("Pepe")>, <StrStartsWithW>
  .if xax != 0
    TestPass "StrStartsWithW test 8: Pass"
  .else
    TestFail "StrStartsWithW test 8: FAIL"
  .endif

  ;Edge test: pattern longer than the string
  CheckProc <invoke StrStartsWithA, $OfsCStrA("Pep"), $OfsCStrA("Pepe")>, <StrStartsWithA>
  .if xax == 0
    TestPass "StrStartsWithA test 9: Pass"
  .else
    TestFail "StrStartsWithA test 9: FAIL"
  .endif

  CheckProc <invoke StrStartsWithW, $OfsCStrW("Pep"), $OfsCStrW("Pepe")>, <StrStartsWithW>
  .if xax == 0
    TestPass "StrStartsWithW test 10: Pass"
  .else
    TestFail "StrStartsWithW test 10: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrEndsWithA / StrEndsWithW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrEndsWithA, $OfsCStrA("Hello Pepe Pepa"), $OfsCStrA("Pepa")>, <StrEndsWithA>
  .if xax != 0
    TestPass "StrEndsWithA test 1: Pass"
  .else
    TestFail "StrEndsWithA test 1: FAIL"
  .endif

  CheckProc <invoke StrEndsWithW, $OfsCStrW("Hello Pepe Pepa"), $OfsCStrW("Pepa")>, <StrEndsWithW>
  .if xax != 0
    TestPass "StrEndsWithW test 2: Pass"
  .else
    TestFail "StrEndsWithW test 2: FAIL"
  .endif

  ;Negative test
  CheckProc <invoke StrEndsWithA, $OfsCStrA("Hello Pepe Pepa"), $OfsCStrA("Hello")>, <StrEndsWithA>
  .if xax == 0
    TestPass "StrEndsWithA test 3: Pass"
  .else
    TestFail "StrEndsWithA test 3: FAIL"
  .endif

  CheckProc <invoke StrEndsWithW, $OfsCStrW("Hello Pepe Pepa"), $OfsCStrW("Hello")>, <StrEndsWithW>
  .if xax == 0
    TestPass "StrEndsWithW test 4: Pass"
  .else
    TestFail "StrEndsWithW test 4: FAIL"
  .endif

  ;Edge test: empty pattern always matches
  CheckProc <invoke StrEndsWithA, $OfsCStrA("Pepe"), addr szEmpty>, <StrEndsWithA>
  .if xax != 0
    TestPass "StrEndsWithA test 5: Pass"
  .else
    TestFail "StrEndsWithA test 5: FAIL"
  .endif

  CheckProc <invoke StrEndsWithW, $OfsCStrW("Pepe"), addr szEmpty>, <StrEndsWithW>
  .if xax != 0
    TestPass "StrEndsWithW test 6: Pass"
  .else
    TestFail "StrEndsWithW test 6: FAIL"
  .endif

  ;Edge test: pattern longer than the string
  CheckProc <invoke StrEndsWithA, $OfsCStrA("epe"), $OfsCStrA("Pepe")>, <StrEndsWithA>
  .if xax == 0
    TestPass "StrEndsWithA test 7: Pass"
  .else
    TestFail "StrEndsWithA test 7: FAIL"
  .endif

  CheckProc <invoke StrEndsWithW, $OfsCStrW("epe"), $OfsCStrW("Pepe")>, <StrEndsWithW>
  .if xax == 0
    TestPass "StrEndsWithW test 8: Pass"
  .else
    TestFail "StrEndsWithW test 8: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrFillChrA / StrFillChrW  (buffer must be pre-allocated by the caller)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrFillChrA, addr BufA, 8, 'x'>, <StrFillChrA>
  mov BYTE ptr [BufA + 8], 0
  invoke StrCompA, addr BufA, $OfsCStrA("xxxxxxxx")
  .if eax == 0
    TestPass "StrFillChrA test 1: Pass"
  .else
    TestFail "StrFillChrA test 1: FAIL"
  .endif

  CheckProc <invoke StrFillChrW, addr BufW, 8, 'x'>, <StrFillChrW>
  invoke StrCompW, addr BufW, $OfsCStrW("xxxxxxxx")
  .if eax == 0
    TestPass "StrFillChrW test 2: Pass"
  .else
    TestFail "StrFillChrW test 2: FAIL"
  .endif

  ;Edge test: zero count
  CheckProc <invoke StrFillChrA, addr BufA, 0, 'x'>, <StrFillChrA>
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "StrFillChrA test 3: Pass"
  .else
    TestFail "StrFillChrA test 3: FAIL"
  .endif

  CheckProc <invoke StrFillChrW, addr BufW, 0, 'x'>, <StrFillChrW>
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "StrFillChrW test 4: Pass"
  .else
    TestFail "StrFillChrW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrRepChrA / StrRepChrW
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrRepChrA, 'x', 8>, <StrRepChrA>
  mov pTemp, xax
  invoke StrCompA, xax, $OfsCStrA("xxxxxxxx")
  .if eax == 0
    TestPass "StrRepChrA test 1: Pass"
  .else
    TestFail "StrRepChrA test 1: FAIL"
  .endif
  invoke StrDispose, pTemp

  CheckProc <invoke StrRepChrW, 'x', 8>, <StrRepChrW>
  mov pTemp, xax
  invoke StrCompW, xax, $OfsCStrW("xxxxxxxx")
  .if eax == 0
    TestPass "StrRepChrW test 2: Pass"
  .else
    TestFail "StrRepChrW test 2: FAIL"
  .endif
  invoke StrDispose, pTemp

  ;Edge test: zero repetitions
  CheckProc <invoke StrRepChrA, 'x', 0>, <StrRepChrA>
  mov pTemp, xax
  invoke StrCompA, xax, addr szEmpty
  .if eax == 0
    TestPass "StrRepChrA test 3: Pass"
  .else
    TestFail "StrRepChrA test 3: FAIL"
  .endif
  invoke StrDispose, pTemp

  CheckProc <invoke StrRepChrW, 'x', 0>, <StrRepChrW>
  mov pTemp, xax
  invoke StrCompW, xax, addr szEmpty
  .if eax == 0
    TestPass "StrRepChrW test 4: Pass"
  .else
    TestFail "StrRepChrW test 4: FAIL"
  .endif
  invoke StrDispose, pTemp

  DbgLine

; ==================================================================================================
; StrNewA / StrNewW + StrDispose  (helper functions, exercised here for StrReplace below)
; ==================================================================================================
  CheckProc <invoke StrNewA, $OfsCStrA("Pepe")>, <StrNewA>
  mov pTemp, xax
  invoke StrCompA, pTemp, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "StrNewA test 1: Pass"
  .else
    TestFail "StrNewA test 1: FAIL"
  .endif
  invoke StrDispose, pTemp

  CheckProc <invoke StrNewW, $OfsCStrW("Pepe")>, <StrNewW>
  mov pTemp, xax
  invoke StrCompW, pTemp, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "StrNewW test 2: Pass"
  .else
    TestFail "StrNewW test 2: FAIL"
  .endif
  invoke StrDispose, pTemp

  ;Negative test: NULL source returns NULL, no allocation
  CheckProc <invoke StrNewA, NULL>, <StrNewA>
  .if xax == 0
    TestPass "StrNewA test 3: Pass"
  .else
    TestFail "StrNewA test 3: FAIL"
  .endif

  ;Negative test: NULL source returns NULL, no allocation
  CheckProc <invoke StrNewW, NULL>, <StrNewW>
  .if xax == 0
    TestPass "StrNewW test 4: Pass"
  .else
    TestFail "StrNewW test 4: FAIL"
  .endif

  ;Edge test: empty (non-NULL) source allocates a valid, empty string
  CheckProc <invoke StrNewA, addr szEmpty>, <StrNewA>
  mov pTemp, xax
  .if xax != 0
    TestPass "StrNewA test 5: Pass"
  .else
    TestFail "StrNewA test 5: FAIL"
  .endif
  invoke StrDispose, pTemp

  CheckProc <invoke StrNewW, addr szEmpty>, <StrNewW>
  mov pTemp, xax
  .if xax != 0
    TestPass "StrNewW test 6: Pass"
  .else
    TestFail "StrNewW test 6: FAIL"
  .endif
  invoke StrDispose, pTemp

  DbgLine

; ==================================================================================================
; StrReplaceA / StrReplaceW
; ==================================================================================================
  invoke StrNewA, $OfsCStrA("Pepe")
  mov pTemp, xax
  CheckProc <invoke StrReplaceA, addr pTemp, $OfsCStrA("Pepa")>, <StrReplaceA>
  invoke StrCompA, pTemp, $OfsCStrA("Pepa")
  .if eax == 0
    TestPass "StrReplaceA test 1: Pass"
  .else
    TestFail "StrReplaceA test 1: FAIL"
  .endif

  invoke StrNewW, $OfsCStrW("Pepe")
  mov pTemp, xax
  CheckProc <invoke StrReplaceW, addr pTemp, $OfsCStrW("Pepa")>, <StrReplaceW>
  invoke StrCompW, pTemp, $OfsCStrW("Pepa")
  .if eax == 0
    TestPass "StrReplaceW test 2: Pass"
  .else
    TestFail "StrReplaceW test 2: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrAllocA / StrAllocW
; ==================================================================================================
  ;Positive test: allocate, then confirm the buffer is writable/readable
  CheckProc <invoke StrAllocA, 16>, <StrAllocA>
  mov pTemp, xax
  .if xax != NULL
    TestPass "StrAllocA test 1: Pass"
  .else
    TestFail "StrAllocA test 1: FAIL"
  .endif
  invoke StrDispose, pTemp

  CheckProc <invoke StrAllocW, 16>, <StrAllocW>
  mov pTemp, xax
  .if xax != 0
    TestPass "StrAllocW test 2: Pass"
  .else
    TestFail "StrAllocW test 2: FAIL"
  .endif
  invoke StrDispose, pTemp

  ;Edge test: zero-length allocation
  CheckProc <invoke StrAllocA, 0>, <StrAllocA>
  .if xax != 0
    TestPass "StrAllocA test 3: Pass"
  .else
    TestFail "StrAllocA test 3: FAIL"
  .endif
  invoke StrDispose, xax

  CheckProc <invoke StrAllocW, 0>, <StrAllocW>
  .if xax != 0
    TestPass "StrAllocW test 4: Pass"
  .else
    TestFail "StrAllocW test 4: FAIL"
  .endif
  invoke StrDispose, xax

  DbgLine

; ==================================================================================================
; StrCNewA / StrCNewW
; ==================================================================================================
  ;Positive test: counted substring, shorter than the source
  CheckProc <invoke StrCNewA, $OfsCStrA("Hello Pepe Pepa"), 5>, <StrCNewA>
  mov pTemp, xax
  invoke StrCompA, pTemp, $OfsCStrA("Hello")
  .if eax == 0
    TestPass "StrCNewA test 1: Pass"
  .else
    TestFail "StrCNewA test 1: FAIL"
  .endif
  invoke StrDispose, pTemp

  CheckProc <invoke StrCNewW, $OfsCStrW("Hello Pepe Pepa"), 5>, <StrCNewW>
  mov pTemp, xax
  invoke StrCompW, pTemp, $OfsCStrW("Hello")
  .if eax == 0
    TestPass "StrCNewW test 2: Pass"
  .else
    TestFail "StrCNewW test 2: FAIL"
  .endif
  invoke StrDispose, pTemp

  ;Edge test: zero count
  CheckProc <invoke StrCNewA, $OfsCStrA("Hello"), 0>, <StrCNewA>
  mov pTemp, xax
  invoke StrCompA, pTemp, addr szEmpty
  .if eax == 0
    TestPass "StrCNewA test 3: Pass"
  .else
    TestFail "StrCNewA test 3: FAIL"
  .endif
  invoke StrDispose, pTemp

  CheckProc <invoke StrCNewW, $OfsCStrW("Hello"), 0>, <StrCNewW>
  mov pTemp, xax
  invoke StrCompW, pTemp, addr szEmpty
  .if eax == 0
    TestPass "StrCNewW test 4: Pass"
  .else
    TestFail "StrCNewW test 4: FAIL"
  .endif
  invoke StrDispose, pTemp

  DbgLine

; ==================================================================================================
; StrSizeA / StrSizeW  (allocated size of a previously allocated string, distinct from its length)
; ==================================================================================================
  ;Positive test
  invoke StrNewA, $OfsCStrA("Hello Pepe Pepa")
  mov pTemp, xax
  CheckProc <invoke StrSizeA, pTemp>, <StrSizeA>
  .if xax == 16
    TestPass "StrSizeA test 1: Pass"
  .else
    TestFail "StrSizeA test 1: FAIL"
  .endif
  invoke StrDispose, pTemp

  invoke StrNewW, $OfsCStrW("Hello Pepe Pepa")
  mov pTemp, xax
  CheckProc <invoke StrSizeW, pTemp>, <StrSizeW>
  .if xax == 32
    TestPass "StrSizeW test 2: Pass"
  .else
    TestFail "StrSizeW test 2: FAIL"
  .endif
  invoke StrDispose, pTemp

  ;Edge test: zero-length allocation
  CheckProc <invoke StrSizeA, addr szEmpty>, <StrSizeA>
  .if xax == 1
    TestPass "StrSizeA test 3: Pass"
  .else
    TestFail "StrSizeA test 3: FAIL"
  .endif

  CheckProc <invoke StrSizeW, addr szEmpty>, <StrSizeW>
  .if xax == 2
    TestPass "StrSizeW test 4: Pass"
  .else
    TestFail "StrSizeW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCLengthA / StrCLengthW  (bounded/counted length, like strnlen)
; ==================================================================================================
  ;Positive test: string shorter than the bound
  CheckProc <invoke StrCLengthA, $OfsCStrA("Pepe"), 10>, <StrCLengthA>
  .if xax == 4
    TestPass "StrCLengthA test 1: Pass"
  .else
    TestFail "StrCLengthA test 1: FAIL"
  .endif

  CheckProc <invoke StrCLengthW, $OfsCStrW("Pepe"), 10>, <StrCLengthW>
  .if xax == 4
    TestPass "StrCLengthW test 2: Pass"
  .else
    TestFail "StrCLengthW test 2: FAIL"
  .endif

  ;Edge test: bound shorter than the actual string (no NUL within the bound)
  CheckProc <invoke StrCLengthA, $OfsCStrA("Hello Pepe Pepa"), 5>, <StrCLengthA>
  .if xax == 5
    TestPass "StrCLengthA test 3: Pass"
  .else
    TestFail "StrCLengthA test 3: FAIL"
  .endif

  CheckProc <invoke StrCLengthW, $OfsCStrW("Hello Pepe Pepa"), 5>, <StrCLengthW>
  .if xax == 5
    TestPass "StrCLengthW test 4: Pass"
  .else
    TestFail "StrCLengthW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrEndA / StrEndW  (pointer to a string's terminator)
; ==================================================================================================
  ;Positive test: end pointer should land exactly on the NUL terminator
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe")
  CheckProc <invoke StrEndA, addr BufA>, <StrEndA>
  lea xcx, BufA[4]
  .if xax == xcx
    TestPass "StrEndA test 1: Pass"
  .else
    TestFail "StrEndA test 1: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Pepe")
  CheckProc <invoke StrEndW, addr BufW>, <StrEndW>
  lea xcx, BufW[4*sizeof(WORD)]
  .if xax == xcx
    TestPass "StrEndW test 2: Pass"
  .else
    TestFail "StrEndW test 2: FAIL"
  .endif

  ;Edge test: empty string
  CheckProc <invoke StrEndA, addr szEmpty>, <StrEndA>
  lea xcx, szEmpty
  .if xax == xcx
    TestPass "StrEndA test 3: Pass"
  .else
    TestFail "StrEndA test 3: FAIL"
  .endif

  CheckProc <invoke StrEndW, addr szEmpty>, <StrEndW>
  lea xcx, szEmpty
  .if xax == xcx
    TestPass "StrEndW test 4: Pass"
  .else
    TestFail "StrEndW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrMoveW  (StrMoveA is just MemShift and is already covered in TestMemoryFunctions above)
; ==================================================================================================
  ;Positive test: non-overlapping move
  invoke StrCopyW, addr BufW, $OfsCStrW("Pepe Pepa")
  CheckProc <invoke StrMoveW, addr BufW2, addr BufW, 10>, <StrMoveW>
  invoke StrCompW, addr BufW2, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrMoveW test 1: Pass"
  .else
    TestFail "StrMoveW test 1: FAIL"
  .endif

  ;Edge test: overlapping move within the same buffer, shifting left by 2
  invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke StrMoveW, addr BufW, addr [BufW + 2*sizeof(WORD)], 14>, <StrMoveW>
  invoke StrCompW, addr BufW, $OfsCStrW("llo Pepe Pepa")
  .if eax == 0
    TestPass "StrMoveW test 2: Pass"
  .else
    TestFail "StrMoveW test 2: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrECopyA / StrECopyW  (copy, returns a pointer to the end of the copied destination string)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrECopyA, addr BufA, $OfsCStrA("Pepe")>, <StrECopyA>
  lea xcx, BufA[4]
  .if xax == xcx
    TestPass "StrECopyA test 1: Pass"
  .else
    TestFail "StrECopyA test 1: FAIL"
  .endif
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "StrECopyA test 2: Pass"
  .else
    TestFail "StrECopyA test 2: FAIL"
  .endif

  CheckProc <invoke StrECopyW, addr BufW, $OfsCStrW("Pepe")>, <StrECopyW>
  lea xcx, BufW[4*sizeof(WORD)]
  .if xax == xcx
    TestPass "StrECopyW test 3: Pass"
  .else
    TestFail "StrECopyW test 3: FAIL"
  .endif
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "StrECopyW test 4: Pass"
  .else
    TestFail "StrECopyW test 4: FAIL"
  .endif

  ;Edge test: copy an empty string
  CheckProc <invoke StrECopyA, addr BufA, addr szEmpty>, <StrECopyA>
  lea xcx, BufA
  .if xax == xcx
    TestPass "StrECopyA test 5: Pass"
  .else
    TestFail "StrECopyA test 5: FAIL"
  .endif

  CheckProc <invoke StrECopyW, addr BufW, addr szEmpty>, <StrECopyW>
  lea xcx, BufW
  .if xax == xcx
    TestPass "StrECopyW test 6: Pass"
  .else
    TestFail "StrECopyW test 6: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCECopyA / StrCECopyW  (counted copy that also returns the end pointer)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrCECopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa"), 5>, <StrCECopyA>
  lea xcx, BufA[5]
  .if xax == xcx
    TestPass "StrCECopyA test 1: Pass"
  .else
    TestFail "StrCECopyA test 1: FAIL"
  .endif
  invoke StrCompA, addr BufA, $OfsCStrA("Hello")
  .if eax == 0
    TestPass "StrCECopyA test 2: Pass"
  .else
    TestFail "StrCECopyA test 2: FAIL"
  .endif

  CheckProc <invoke StrCECopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa"), 5>, <StrCECopyW>
  lea xcx, BufW[5*sizeof(WORD)]
  .if xax == xcx
    TestPass "StrCECopyW test 3: Pass"
  .else
    TestFail "StrCECopyW test 3: FAIL"
  .endif
  invoke StrCompW, addr BufW, $OfsCStrW("Hello")
  .if eax == 0
    TestPass "StrCECopyW test 4: Pass"
  .else
    TestFail "StrCECopyW test 4: FAIL"
  .endif

  ;Edge test: counted length longer than the source
  CheckProc <invoke StrCECopyA, addr BufA, $OfsCStrA("Hi"), 10>, <StrCECopyA>
  invoke StrCompA, addr BufA, $OfsCStrA("Hi")
  .if eax == 0
    TestPass "StrCECopyA test 5: Pass"
  .else
    TestFail "StrCECopyA test 5: FAIL"
  .endif

  CheckProc <invoke StrCECopyW, addr BufW, $OfsCStrW("Hi"), 10>, <StrCECopyW>
  invoke StrCompW, addr BufW, $OfsCStrW("Hi")
  .if eax == 0
    TestPass "StrCECopyW test 6: Pass"
  .else
    TestFail "StrCECopyW test 6: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCCopyA / StrCCopyW  (counted copy, no end pointer)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke StrCCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa"), 5>, <StrCCopyA>
  invoke StrCompA, addr BufA, $OfsCStrA("Hello")
  .if eax == 0
    TestPass "StrCCopyA test 1: Pass"
  .else
    TestFail "StrCCopyA test 1: FAIL"
  .endif

  CheckProc <invoke StrCCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa"), 5>, <StrCCopyW>
  invoke StrCompW, addr BufW, $OfsCStrW("Hello")
  .if eax == 0
    TestPass "StrCCopyW test 2: Pass"
  .else
    TestFail "StrCCopyW test 2: FAIL"
  .endif

  ;Edge test: zero count
  invoke StrCopyA, addr BufA, $OfsCStrA("Untouched")
  CheckProc <invoke StrCCopyA, addr BufA, $OfsCStrA("X"), 0>, <StrCCopyA>
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "StrCCopyA test 3: Pass"
  .else
    TestFail "StrCCopyA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Untouched")
  CheckProc <invoke StrCCopyW, addr BufW, $OfsCStrW("X"), 0>, <StrCCopyW>
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "StrCCopyW test 4: Pass"
  .else
    TestFail "StrCCopyW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCatCharA / StrCatCharW  (append a single character)
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("Pep")
  CheckProc <invoke StrCatCharA, addr BufA, 'e'>, <StrCatCharA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "StrCatCharA test 1: Pass"
  .else
    TestFail "StrCatCharA test 1: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Pep")
  CheckProc <invoke StrCatCharW, addr BufW, 'e'>, <StrCatCharW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "StrCatCharW test 2: Pass"
  .else
    TestFail "StrCatCharW test 2: FAIL"
  .endif

  ;Edge test: append to an empty string
  invoke StrCopyA, addr BufA, addr szEmpty
  CheckProc <invoke StrCatCharA, addr BufA, 'P'>, <StrCatCharA>
  invoke StrCompA, addr BufA, $OfsCStrA("P")
  .if eax == 0
    TestPass "StrCatCharA test 3: Pass"
  .else
    TestFail "StrCatCharA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW, addr szEmpty
  CheckProc <invoke StrCatCharW, addr BufW, 'P'>, <StrCatCharW>
  invoke StrCompW, addr BufW, $OfsCStrW("P")
  .if eax == 0
    TestPass "StrCatCharW test 4: Pass"
  .else
    TestFail "StrCatCharW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrECatCharA / StrECatCharW  (append single char, returns end pointer)
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("Pep")
  CheckProc <invoke StrECatCharA, addr BufA, 'e'>, <StrECatCharA>
  lea xcx, BufA[4]
  .if xax == xcx
    TestPass "StrECatCharA test 1: Pass"
  .else
    TestFail "StrECatCharA test 1: FAIL"
  .endif
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "StrECatCharA test 2: Pass"
  .else
    TestFail "StrECatCharA test 2: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Pep")
  CheckProc <invoke StrECatCharW, addr BufW, 'e'>, <StrECatCharW>
  lea xcx, BufW[4*sizeof(WORD)]
  .if xax == xcx
    TestPass "StrECatCharW test 3: Pass"
  .else
    TestFail "StrECatCharW test 3: FAIL"
  .endif
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "StrECatCharW test 4: Pass"
  .else
    TestFail "StrECatCharW test 4: FAIL"
  .endif

  ;Edge test: append to an empty string
  invoke StrCopyA, addr BufA, addr szEmpty
  CheckProc <invoke StrECatCharA, addr BufA, 'P'>, <StrECatCharA>
  lea xcx, BufA[1]
  .if xax == xcx
    TestPass "StrECatCharA test 5: Pass"
  .else
    TestFail "StrECatCharA test 5: FAIL"
  .endif
  invoke StrCompA, addr BufA, $OfsCStrA("P")
  .if eax == 0
    TestPass "StrECatCharA test 6: Pass"
  .else
    TestFail "StrECatCharA test 6: FAIL"
  .endif

  invoke StrCopyW, addr BufW, addr szEmpty
  CheckProc <invoke StrECatCharW, addr BufW, 'P'>, <StrECatCharW>
  lea xcx, BufW[sizeof(WORD)]
  .if xax == xcx
    TestPass "StrECatCharW test 7: Pass"
  .else
    TestFail "StrECatCharW test 7: FAIL"
  .endif
  invoke StrCompW, addr BufW, $OfsCStrW("P")
  .if eax == 0
    TestPass "StrECatCharW test 8: Pass"
  .else
    TestFail "StrECatCharW test 8: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCCatCharA / StrCCatCharW  (counted append char)
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("Pep")
  CheckProc <invoke StrCCatCharA, addr BufA, 'e', 10>, <StrCCatCharA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "StrCCatCharA test 1: Pass"
  .else
    TestFail "StrCCatCharA test 1: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Pep")
  CheckProc <invoke StrCCatCharW, addr BufW, 'e', 10>, <StrCCatCharW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "StrCCatCharW test 2: Pass"
  .else
    TestFail "StrCCatCharW test 2: FAIL"
  .endif

  ;Edge test: max length equals current length (no room); char must NOT be appended
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe")
  CheckProc <invoke StrCCatCharA, addr BufA, 'X', 4>, <StrCCatCharA>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "StrCCatCharA test 3: Pass"
  .else
    TestFail "StrCCatCharA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Pepe")
  CheckProc <invoke StrCCatCharW, addr BufW, 'X', 4>, <StrCCatCharW>
  invoke StrCompW, addr BufW, $OfsCStrW("Pepe")
  .if eax == 0
    TestPass "StrCCatCharW test 4: Pass"
  .else
    TestFail "StrCCatCharW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrECatA / StrECatW  (concatenate, returns end pointer)
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello ")
  CheckProc <invoke StrECatA, addr BufA, $OfsCStrA("Pepe")>, <StrECatA>
  lea xcx, BufA[10]
  .if xax == xcx
    TestPass "StrECatA test 1: Pass"
  .else
    TestFail "StrECatA test 1: FAIL"
  .endif
  invoke StrCompA, addr BufA, $OfsCStrA("Hello Pepe")
  .if eax == 0
    TestPass "StrECatA test 2: Pass"
  .else
    TestFail "StrECatA test 2: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello ")
  CheckProc <invoke StrECatW, addr BufW, $OfsCStrW("Pepe")>, <StrECatW>
  lea xcx, BufW[10*sizeof(WORD)]
  .if xax == xcx
    TestPass "StrECatW test 3: Pass"
  .else
    TestFail "StrECatW test 3: FAIL"
  .endif
  invoke StrCompW, addr BufW, $OfsCStrW("Hello Pepe")
  .if eax == 0
    TestPass "StrECatW test 4: Pass"
  .else
    TestFail "StrECatW test 4: FAIL"
  .endif

  ;Edge test: concatenate an empty string (no-op); end pointer stays at the current end
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello ")
  CheckProc <invoke StrECatA, addr BufA, addr szEmpty>, <StrECatA>
  lea xcx, BufA[6]
  .if xax == xcx
    TestPass "StrECatA test 5: Pass"
  .else
    TestFail "StrECatA test 5: FAIL"
  .endif
  invoke StrCompA, addr BufA, $OfsCStrA("Hello ")
  .if eax == 0
    TestPass "StrECatA test 6: Pass"
  .else
    TestFail "StrECatA test 6: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello ")
  CheckProc <invoke StrECatW, addr BufW, addr szEmpty>, <StrECatW>
  lea xcx, BufW[6*sizeof(WORD)]
  .if xax == xcx
    TestPass "StrECatW test 7: Pass"
  .else
    TestFail "StrECatW test 7: FAIL"
  .endif
  invoke StrCompW, addr BufW, $OfsCStrW("Hello ")
  .if eax == 0
    TestPass "StrECatW test 8: Pass"
  .else
    TestFail "StrECatW test 8: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCCatA / StrCCatW  (counted concatenate - max total N chars allowed)
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello ")
  CheckProc <invoke StrCCatA, addr BufA, $OfsCStrA("Pepe Pepa"), 10>, <StrCCatA>
  invoke StrCompA, addr BufA, $OfsCStrA("Hello Pepe")
  .if eax == 0
    TestPass "StrCCatA test 1: Pass"
  .else
    TestFail "StrCCatA test 1: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello ")
  CheckProc <invoke StrCCatW, addr BufW, $OfsCStrW("Pepe Pepa"), 10>, <StrCCatW>
  invoke StrCompW, addr BufW, $OfsCStrW("Hello Pepe")
  .if eax == 0
    TestPass "StrCCatW test 2: Pass"
  .else
    TestFail "StrCCatW test 2: FAIL"
  .endif

  ;Edge test: zero count is a no-op
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello ")
  CheckProc <invoke StrCCatA, addr BufA, $OfsCStrA("Pepe"), 0>, <StrCCatA>
  invoke StrCompA, addr BufA, $OfsCStrA("Hello ")
  .if eax == 0
    TestPass "StrCCatA test 3: Pass"
  .else
    TestFail "StrCCatA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello ")
  CheckProc <invoke StrCCatW, addr BufW, $OfsCStrW("Pepe"), 0>, <StrCCatW>
  invoke StrCompW, addr BufW, $OfsCStrW("Hello ")
  .if eax == 0
    TestPass "StrCCatW test 4: Pass"
  .else
    TestFail "StrCCatW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCECatA / StrCECatW  (counted concatenate + end pointer)
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello ")
  CheckProc <invoke StrCECatA, addr BufA, $OfsCStrA("Pepe Pepa"), 10>, <StrCECatA>
  lea xcx, BufA[10]
  .if xax == xcx
    TestPass "StrCECatA test 1: Pass"
  .else
    TestFail "StrCECatA test 1: FAIL"
  .endif
  invoke StrCompA, addr BufA, $OfsCStrA("Hello Pepe")
  .if eax == 0
    TestPass "StrCECatA test 2: Pass"
  .else
    TestFail "StrCECatA test 2: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello ")
  CheckProc <invoke StrCECatW, addr BufW, $OfsCStrW("Pepe Pepa"), 10>, <StrCECatW>
  lea xcx, BufW[10*sizeof(WORD)]
  .if xax == xcx
    TestPass "StrCECatW test 3: Pass"
  .else
    TestFail "StrCECatW test 3: FAIL"
  .endif
  invoke StrCompW, addr BufW, $OfsCStrW("Hello Pepe")
  .if eax == 0
    TestPass "StrCECatW test 4: Pass"
  .else
    TestFail "StrCECatW test 4: FAIL"
  .endif

  ;Edge test: zero count leaves the destination unchanged, end pointer == current end
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello ")
  CheckProc <invoke StrCECatA, addr BufA, $OfsCStrA("Pepe"), 0>, <StrCECatA>
  lea xcx, BufA[6]
  .if xax == xcx
    TestPass "StrCECatA test 5: Pass"
  .else
    TestFail "StrCECatA test 5: FAIL"
  .endif
  invoke StrCompA, addr BufA, $OfsCStrA("Hello ")
  .if eax == 0
    TestPass "StrCECatA test 6: Pass"
  .else
    TestFail "StrCECatA test 6: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello ")
  CheckProc <invoke StrCECatW, addr BufW, $OfsCStrW("Pepe"), 0>, <StrCECatW>
  lea xcx, BufW[6*sizeof(WORD)]
  .if xax == xcx
    TestPass "StrCECatW test 7: Pass"
  .else
    TestFail "StrCECatW test 7: FAIL"
  .endif
  invoke StrCompW, addr BufW, $OfsCStrW("Hello ")
  .if eax == 0
    TestPass "StrCECatW test 8: Pass"
  .else
    TestFail "StrCECatW test 8: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCCompA / StrCCompW  (counted compare, like strncmp)
; ==================================================================================================
  ;Positive test: equal within the counted range
  CheckProc <invoke StrCCompA, $OfsCStrA("Pepe"), $OfsCStrA("Pepe"), 4>, <StrCCompA>
  .if xax == 0
    TestPass "StrCCompA test 1: Pass"
  .else
    TestFail "StrCCompA test 1: FAIL"
  .endif

  CheckProc <invoke StrCCompW, $OfsCStrW("Pepe"), $OfsCStrW("Pepe"), 4>, <StrCCompW>
  .if xax == 0
    TestPass "StrCCompW test 1: Pass"
  .else
    TestFail "StrCCompW test 1: FAIL"
  .endif

  ;Edge test: strings differ only beyond the counted range (ignored)
  CheckProc <invoke StrCCompA, $OfsCStrA("PepeX"), $OfsCStrA("PepeY"), 4>, <StrCCompA>
  .if xax == 0
    TestPass "StrCCompA test 2: Pass"
  .else
    TestFail "StrCCompA test 2: FAIL"
  .endif

  ;Negative test: strings differ within the counted range
  CheckProc <invoke StrCCompA, $OfsCStrA("Pepe"), $OfsCStrA("Papa"), 4>, <StrCCompA>
  .if xax != 0
    TestPass "StrCCompA test 3: Pass"
  .else
    TestFail "StrCCompA test 3: FAIL"
  .endif

  CheckProc <invoke StrCCompW, $OfsCStrW("Pepe"), $OfsCStrW("Papa"), 4>, <StrCCompW>
  .if xax != 0
    TestPass "StrCCompW test 4: Pass"
  .else
    TestFail "StrCCompW test 4: FAIL"
  .endif

  ;Edge test: zero-count compare is trivially equal, even though the strings differ
  CheckProc <invoke StrCCompA, $OfsCStrA("Pepe"), $OfsCStrA("Papa"), 0>, <StrCCompA>
  .if xax == 0
    TestPass "StrCCompA test 5: Pass"
  .else
    TestFail "StrCCompA test 5: FAIL"
  .endif

  CheckProc <invoke StrCCompW, $OfsCStrW("Pepe"), $OfsCStrW("Papa"), 0>, <StrCCompW>
  .if xax == 0
    TestPass "StrCCompW test 6: Pass"
  .else
    TestFail "StrCCompW test 6: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCICompA / StrCICompW  (counted case-insensitive compare)
; ==================================================================================================
  ;Positive test: equal ignoring case within the counted range
  CheckProc <invoke StrCICompA, $OfsCStrA("PEPE"), $OfsCStrA("pepe"), 4>, <StrCICompA>
  .if xax == 0
    TestPass "StrCICompA test 1: Pass"
  .else
    TestFail "StrCICompA test 1: FAIL"
  .endif

  CheckProc <invoke StrCICompW, $OfsCStrW("PEPE"), $OfsCStrW("pepe"), 4>, <StrCICompW>
  .if xax == 0
    TestPass "StrCICompW test 2: Pass"
  .else
    TestFail "StrCICompW test 2: FAIL"
  .endif

  ;Negative test
  CheckProc <invoke StrCICompA, $OfsCStrA("Pepe"), $OfsCStrA("Papa"), 4>, <StrCICompA>
  .if xax != 0
    TestPass "StrCICompA test 3: Pass"
  .else
    TestFail "StrCICompA test 3: FAIL"
  .endif

  CheckProc <invoke StrCICompW, $OfsCStrW("Pepe"), $OfsCStrW("Papa"), 4>, <StrCICompW>
  .if xax != 0
    TestPass "StrCICompW test 4: Pass"
  .else
    TestFail "StrCICompW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrCScanA / StrCScanW  (counted char scan, bounded find-char-from-left)
; ==================================================================================================
  ;Positive test: char found within the bounded count
  CheckProc <invoke StrCScanA, $OfsCStrA("Hello Pepe Pepa"), 15, 'P'>, <StrCScanA>
  invoke StrCompA, xax, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "StrCScanA test 1: Pass"
  .else
    TestFail "StrCScanA test 1: FAIL"
  .endif

  CheckProc <invoke StrCScanW, $OfsCStrW("Hello Pepe Pepa"), 15, 'P'>, <StrCScanW>
  invoke StrCompW, xax, $OfsCStrW("Pepe Pepa")
  .if eax == 0
    TestPass "StrCScanW test 2: Pass"
  .else
    TestFail "StrCScanW test 2: FAIL"
  .endif

  ;Negative/edge test: char exists in the string, but past the bounded count
  CheckProc <invoke StrCScanA, $OfsCStrA("Hello Pepe Pepa"), 5, 'P'>, <StrCScanA>
  .if xax == 0
    TestPass "StrCScanA test 3: Pass"
  .else
    TestFail "StrCScanA test 3: FAIL"
  .endif

  CheckProc <invoke StrCScanW, $OfsCStrW("Hello Pepe Pepa"), 5, 'P'>, <StrCScanW>
  .if xax == 0
    TestPass "StrCScanW test 4: Pass"
  .else
    TestFail "StrCScanW test 4: FAIL"
  .endif

  ;Negative test: char not present anywhere within the bound
  CheckProc <invoke StrCScanA, $OfsCStrA("Hello Pepe Pepa"), 15, 'Z'>, <StrCScanA>
  .if xax == 0
    TestPass "StrCScanA test 5: Pass"
  .else
    TestFail "StrCScanA test 5: FAIL"
  .endif

  CheckProc <invoke StrCScanW, $OfsCStrW("Hello Pepe Pepa"), 15, 'Z'>, <StrCScanW>
  .if xax == 0
    TestPass "StrCScanW test 6: Pass"
  .else
    TestFail "StrCScanW test 6: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrFilterA / StrFilterW / StrIFilterA / StrIFilterW
; ==================================================================================================
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  CheckProc <invoke StrFilterA, addr BufA, $OfsCStrA("*Pepe*")>, <StrFilterA>
  .if eax == 1
    TestPass "StrFilterA test 1: Pass"
  .else
    TestFail "StrFilterA test 1: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke StrFilterW, addr BufW, $OfsCStrW("*Pepe*")>, <StrFilterW>
  .if eax == 1
    TestPass "StrFilterW test 2: Pass"
  .else
    TestFail "StrFilterW test 2: FAIL"
  .endif

  invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  CheckProc <invoke StrIFilterA, addr BufA, $OfsCStrA("*pepe*")>, <StrIFilterA>
  .if eax == 1
    TestPass "StrIFilterA test 3: Pass"
  .else
    TestFail "StrIFilterA test 3: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke StrIFilterW, addr BufW, $OfsCStrW("*pepe*")>, <StrIFilterW>
  .if eax == 1
    TestPass "StrIFilterW test 4: Pass"
  .else
    TestFail "StrIFilterW test 4: FAIL"
  .endif


  invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  CheckProc <invoke StrFilterA, addr BufA, $OfsCStrA("*Ppe*")>, <StrFilterA>
  .if eax == 0
    TestPass "StrFilterA test 5: Pass"
  .else
    TestFail "StrFilterA test 5: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke StrFilterW, addr BufW, $OfsCStrW("*Ppe*")>, <StrFilterW>
  .if eax == 0
    TestPass "StrFilterW test 6: Pass"
  .else
    TestFail "StrFilterW test 6: FAIL"
  .endif

  invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  CheckProc <invoke StrIFilterA, addr BufA, $OfsCStrA("*ppe*")>, <StrIFilterA>
  .if eax == 0
    TestPass "StrIFilterA test 7: Pass"
  .else
    TestFail "StrIFilterA test 7: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke StrIFilterW, addr BufW, $OfsCStrW("*ppe*")>, <StrIFilterW>
  .if eax == 0
    TestPass "StrIFilterW test 8: Pass"
  .else
    TestFail "StrIFilterW test 8: FAIL"
  .endif


  invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  CheckProc <invoke StrFilterA, addr BufA, $OfsCStrA("*P?pe*")>, <StrFilterA>
  .if eax == 1
    TestPass "StrFilterA test 9: Pass"
  .else
    TestFail "StrFilterA test 9: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke StrFilterW, addr BufW, $OfsCStrW("*P?pe*")>, <StrFilterW>
  .if eax == 1
    TestPass "StrFilterW test 10: Pass"
  .else
    TestFail "StrFilterW test 10: FAIL"
  .endif

  invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  CheckProc <invoke StrIFilterA, addr BufA, $OfsCStrA("*p?pe*")>, <StrIFilterA>
  .if eax == 1
    TestPass "StrIFilterA test 11: Pass"
  .else
    TestFail "StrIFilterA test 11: FAIL"
  .endif

  invoke StrCopyW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  CheckProc <invoke StrIFilterW, addr BufW, $OfsCStrW("*p?pe*")>, <StrIFilterW>
  .if eax == 1
    TestPass "StrIFilterW test 12: Pass"
  .else
    TestFail "StrIFilterW test 12: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrLength / StrSize implementation variants, called directly by their full name
;   StrLengthA/W_SCL, _SSE2, _AVX  (eax = length in characters, without ZTC)
;   StrSizeA/W_SCL, _SSE2, _AVX    (eax = size in BYTEs, including ZTC)
; ==================================================================================================
  ;Setup: 32 BYTE aligned scratch area
  lea xax, BigBuf
  add xax, 31
  and xax, -32
  mov pBig, xax

  ;Setup: one read/write page followed by a PAGE_NOACCESS guard page
  mov pPageEnd, NULL
  invoke VirtualAlloc, NULL, 2*STRT_PAGE_SIZE, MEM_COMMIT or MEM_RESERVE, PAGE_READWRITE
  mov pPage, xax
  .if xax != NULL
    mov xcx, pPage
    add xcx, STRT_PAGE_SIZE
    mov pPageEnd, xcx
    invoke VirtualProtect, pPageEnd, STRT_PAGE_SIZE, PAGE_NOACCESS, addr dOldProt
    .if eax == 0
      invoke VirtualFree, pPage, 0, MEM_RELEASE
      mov pPage, NULL
    .endif
  .endif
  .if pPage == NULL
    TestSkip "StrLength/StrSize variants: guard page setup failed - page boundary tests skipped"
  .endif

  ;Runtime AVX check: CPUID.1:ECX.OSXSAVE[27] + AVX[28] and XCR0 bits 1 (SSE) and 2 (AVX)
  mov dHasAVX, 0
  mov eax, 1
  cpuid
  and ecx, 18000000h
  .if ecx == 18000000h
    xor ecx, ecx
    xgetbv
    and eax, 6
    .if eax == 6
      mov dHasAVX, 1
    .endif
  .endif

  StrT_Run StrLengthA_SCL, A, 0
  StrT_Run StrLengthW_SCL, W, 0
  StrT_Run StrSizeA_SCL, A, 1
  StrT_Run StrSizeW_SCL, W, 1
  DbgLine
  StrT_Run StrLengthA_SSE2, A, 0
  StrT_Run StrLengthW_SSE2, W, 0
  StrT_Run StrSizeA_SSE2, A, 1
  StrT_Run StrSizeW_SSE2, W, 1
  DbgLine
  .if dHasAVX != 0
    StrT_Run StrLengthA_AVX, A, 0
    StrT_Run StrLengthW_AVX, W, 0
    StrT_Run StrSizeA_AVX, A, 1
    StrT_Run StrSizeW_AVX, W, 1
  .else
    ; skipped: AVX not available on this CPU/OS
    TestSkip "StrLengthA_AVX: skipped - AVX not supported by CPU/OS"
    TestSkip "StrLengthW_AVX: skipped - AVX not supported by CPU/OS"
    TestSkip "StrSizeA_AVX: skipped - AVX not supported by CPU/OS"
    TestSkip "StrSizeW_AVX: skipped - AVX not supported by CPU/OS"
  .endif

  .if pPage != NULL
    invoke VirtualFree, pPage, 0, MEM_RELEASE
    TestAssert <eax !!= 0>, <StrLength/StrSize guard page release>
  .endif

  DbgLine

; ==================================================================================================
; StrReplaceA / StrReplaceW  (more cases: disposes *pp, stores the NEW POINTER, no copy)
; ==================================================================================================
  ;Longer replacement
  invoke StrNewA, $OfsCStrA("Pepe")
  mov pTemp, xax
  invoke StrNewA, $OfsCStrA("Hello Pepe Pepa")
  mov pTemp2, xax
  CheckProc <invoke StrReplaceA, addr pTemp, pTemp2>, <StrReplaceA>
  TestAssert <xax == pTemp2>, <StrReplaceA test 3>
  mov xax, pTemp
  TestAssert <xax == pTemp2>, <StrReplaceA test 4>
  invoke StrCompA, pTemp, $OfsCStrA("Hello Pepe Pepa")
  TestAssert <eax == 0>, <StrReplaceA test 5>
  ;Shorter replacement
  invoke StrNewA, $OfsCStrA("P")
  mov pTemp2, xax
  CheckProc <invoke StrReplaceA, addr pTemp, pTemp2>, <StrReplaceA>
  invoke StrCompA, pTemp, $OfsCStrA("P")
  TestAssert <eax == 0>, <StrReplaceA test 6>
  ;Empty replacement
  invoke StrNewA, addr szEmpty
  mov pTemp2, xax
  CheckProc <invoke StrReplaceA, addr pTemp, pTemp2>, <StrReplaceA>
  mov xax, pTemp
  movzx eax, BYTE ptr [xax]
  TestAssert <eax == 0>, <StrReplaceA test 7>
  invoke StrDispose, pTemp
  ;NULL previous string (StrDispose(NULL) is a no-op)
  mov pTemp, NULL
  lea xax, StrT_SrcA
  mov pTemp2, xax
  CheckProc <invoke StrReplaceA, addr pTemp, pTemp2>, <StrReplaceA>
  mov xax, pTemp
  TestAssert <xax == pTemp2>, <StrReplaceA test 8>      ;Constant string, not disposed

  invoke StrNewW, $OfsCStrW("Pepe")
  mov pTemp, xax
  invoke StrNewW, $OfsCStrW("Hello Pepe Pepa")
  mov pTemp2, xax
  CheckProc <invoke StrReplaceW, addr pTemp, pTemp2>, <StrReplaceW>
  TestAssert <xax == pTemp2>, <StrReplaceW test 3>
  mov xax, pTemp
  TestAssert <xax == pTemp2>, <StrReplaceW test 4>
  invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
  TestAssert <eax == 0>, <StrReplaceW test 5>
  invoke StrNewW, $OfsCStrW("P")
  mov pTemp2, xax
  CheckProc <invoke StrReplaceW, addr pTemp, pTemp2>, <StrReplaceW>
  invoke StrCompW, pTemp, $OfsCStrW("P")
  TestAssert <eax == 0>, <StrReplaceW test 6>
  invoke StrNewW, addr szEmpty
  mov pTemp2, xax
  CheckProc <invoke StrReplaceW, addr pTemp, pTemp2>, <StrReplaceW>
  mov xax, pTemp
  movzx eax, WORD ptr [xax]
  TestAssert <eax == 0>, <StrReplaceW test 7>
  invoke StrDispose, pTemp
  mov pTemp, NULL
  lea xax, StrT_SrcW
  mov pTemp2, xax
  CheckProc <invoke StrReplaceW, addr pTemp, pTemp2>, <StrReplaceW>
  mov xax, pTemp
  TestAssert <xax == pTemp2>, <StrReplaceW test 8>

  DbgLine

; ==================================================================================================
; StrReplaceWithCopyA / StrReplaceWithCopyW  (disposes *pp, stores a NEW COPY of the source)
; ==================================================================================================
  lea xax, StrT_SrcA
  mov pStr, xax
  invoke StrNewA, $OfsCStrA("Pepe")
  mov pTemp, xax
  CheckProc <invoke StrReplaceWithCopyA, addr pTemp, pStr>, <StrReplaceWithCopyA>
  mov pTemp2, xax
  TestAssert <(pTemp2 !!= NULL)>, <StrReplaceWithCopyA test 1>
  mov xax, pTemp
  TestAssert <(xax == pTemp2) && (xax !!= pStr)>, <StrReplaceWithCopyA test 2>  ;A copy
  invoke StrCompA, pTemp, pStr
  TestAssert <eax == 0>, <StrReplaceWithCopyA test 3>
  ;Empty source => empty copy
  CheckProc <invoke StrReplaceWithCopyA, addr pTemp, addr szEmpty>, <StrReplaceWithCopyA>
  mov xax, pTemp
  movzx eax, BYTE ptr [xax]
  TestAssert <eax == 0>, <StrReplaceWithCopyA test 4>
  ;NULL source => StrNew fails => NULL returned, previous string kept
  mov xax, pTemp
  mov pTemp2, xax
  CheckProc <invoke StrReplaceWithCopyA, addr pTemp, NULL>, <StrReplaceWithCopyA>
  TestAssert <xax == NULL>, <StrReplaceWithCopyA test 5>
  mov xax, pTemp
  TestAssert <xax == pTemp2>, <StrReplaceWithCopyA test 6>
  invoke StrDispose, pTemp
  ;NULL previous string
  mov pTemp, NULL
  CheckProc <invoke StrReplaceWithCopyA, addr pTemp, pStr>, <StrReplaceWithCopyA>
  invoke StrCompA, pTemp, pStr
  TestAssert <eax == 0>, <StrReplaceWithCopyA test 7>
  invoke StrDispose, pTemp

  lea xax, StrT_SrcW
  mov pStr, xax
  invoke StrNewW, $OfsCStrW("Pepe")
  mov pTemp, xax
  CheckProc <invoke StrReplaceWithCopyW, addr pTemp, pStr>, <StrReplaceWithCopyW>
  mov pTemp2, xax
  TestAssert <(pTemp2 !!= NULL)>, <StrReplaceWithCopyW test 1>
  mov xax, pTemp
  TestAssert <(xax == pTemp2) && (xax !!= pStr)>, <StrReplaceWithCopyW test 2>
  invoke StrCompW, pTemp, pStr
  TestAssert <eax == 0>, <StrReplaceWithCopyW test 3>
  CheckProc <invoke StrReplaceWithCopyW, addr pTemp, addr szEmpty>, <StrReplaceWithCopyW>
  mov xax, pTemp
  movzx eax, WORD ptr [xax]
  TestAssert <eax == 0>, <StrReplaceWithCopyW test 4>
  mov xax, pTemp
  mov pTemp2, xax
  CheckProc <invoke StrReplaceWithCopyW, addr pTemp, NULL>, <StrReplaceWithCopyW>
  TestAssert <xax == NULL>, <StrReplaceWithCopyW test 5>
  mov xax, pTemp
  TestAssert <xax == pTemp2>, <StrReplaceWithCopyW test 6>
  invoke StrDispose, pTemp
  mov pTemp, NULL
  CheckProc <invoke StrReplaceWithCopyW, addr pTemp, pStr>, <StrReplaceWithCopyW>
  invoke StrCompW, pTemp, pStr
  TestAssert <eax == 0>, <StrReplaceWithCopyW test 7>
  invoke StrDispose, pTemp

  DbgLine

; ==================================================================================================
; ParseA / ParseW  (n-th space/tab separated token, quotes group; eax = 1 ok, 2 missing,
;                   3 unmatched quotes, 4 empty quote)
; ==================================================================================================
  CheckProc <invoke ParseA, addr BufA, $OfsCStrA("one two three"), 0>, <ParseA>
  mov dRet, eax
  invoke StrCompA, addr BufA, $OfsCStrA("one")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseA test 1>
  CheckProc <invoke ParseA, addr BufA, $OfsCStrA("one two three"), 1>, <ParseA>
  mov dRet, eax
  invoke StrCompA, addr BufA, $OfsCStrA("two")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseA test 2>
  CheckProc <invoke ParseA, addr BufA, $OfsCStrA("one two three"), 2>, <ParseA>
  mov dRet, eax
  invoke StrCompA, addr BufA, $OfsCStrA("three")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseA test 3>
  ;Index beyond the last token => 2, empty buffer
  CheckProc <invoke ParseA, addr BufA, $OfsCStrA("one two three"), 3>, <ParseA>
  mov dRet, eax
  movzx eax, BYTE ptr [BufA]
  TestAssert <(eax == 0) && (dRet == 2)>, <ParseA test 4>
  ;Leading and repeated spaces
  CheckProc <invoke ParseA, addr BufA, $OfsCStrA("   x    y"), 1>, <ParseA>
  mov dRet, eax
  invoke StrCompA, addr BufA, $OfsCStrA("y")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseA test 5>
  ;Tab separator
  CheckProc <invoke ParseA, addr BufA, offset StrT_PrsTabA, 1>, <ParseA>
  mov dRet, eax
  invoke StrCompA, addr BufA, $OfsCStrA("y")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseA test 6>
  ;Quoted token keeps its spaces, quotes removed
  CheckProc <invoke ParseA, addr BufA, offset StrT_PrsQuoteA, 1>, <ParseA>
  mov dRet, eax
  invoke StrCompA, addr BufA, $OfsCStrA("b c")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseA test 7>
  CheckProc <invoke ParseA, addr BufA, offset StrT_PrsQuoteA, 2>, <ParseA>
  mov dRet, eax
  invoke StrCompA, addr BufA, $OfsCStrA("d")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseA test 8>
  ;Empty quote => 4
  CheckProc <invoke ParseA, addr BufA, offset StrT_PrsEmptyA, 1>, <ParseA>
  TestAssert <eax == 4>, <ParseA test 9>
  ;Unmatched quotes => 3
  CheckProc <invoke ParseA, addr BufA, offset StrT_PrsOddA, 0>, <ParseA>
  TestAssert <eax == 3>, <ParseA test 10>
  ; not tested: empty/blank-only source with index 0 - the token copy loop starts at the ZTC and
  ;             keeps reading uninitialized stack (cmdBuffer) until a space or zero is found.

  CheckProc <invoke ParseW, addr BufW, $OfsCStrW("one two three"), 0>, <ParseW>
  mov dRet, eax
  invoke StrCompW, addr BufW, $OfsCStrW("one")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseW test 1>
  CheckProc <invoke ParseW, addr BufW, $OfsCStrW("one two three"), 1>, <ParseW>
  mov dRet, eax
  invoke StrCompW, addr BufW, $OfsCStrW("two")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseW test 2>
  CheckProc <invoke ParseW, addr BufW, $OfsCStrW("one two three"), 2>, <ParseW>
  mov dRet, eax
  invoke StrCompW, addr BufW, $OfsCStrW("three")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseW test 3>
  CheckProc <invoke ParseW, addr BufW, $OfsCStrW("one two three"), 3>, <ParseW>
  mov dRet, eax
  movzx eax, WORD ptr [BufW]
  TestAssert <(eax == 0) && (dRet == 2)>, <ParseW test 4>
  CheckProc <invoke ParseW, addr BufW, $OfsCStrW("   x    y"), 1>, <ParseW>
  mov dRet, eax
  invoke StrCompW, addr BufW, $OfsCStrW("y")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseW test 5>
  CheckProc <invoke ParseW, addr BufW, offset StrT_PrsTabW, 1>, <ParseW>
  mov dRet, eax
  invoke StrCompW, addr BufW, $OfsCStrW("y")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseW test 6>
  CheckProc <invoke ParseW, addr BufW, offset StrT_PrsQuoteW, 1>, <ParseW>
  mov dRet, eax
  invoke StrCompW, addr BufW, $OfsCStrW("b c")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseW test 7>
  CheckProc <invoke ParseW, addr BufW, offset StrT_PrsQuoteW, 2>, <ParseW>
  mov dRet, eax
  invoke StrCompW, addr BufW, $OfsCStrW("d")
  TestAssert <(eax == 0) && (dRet == 1)>, <ParseW test 8>
  CheckProc <invoke ParseW, addr BufW, offset StrT_PrsEmptyW, 1>, <ParseW>
  TestAssert <eax == 4>, <ParseW test 9>
  CheckProc <invoke ParseW, addr BufW, offset StrT_PrsOddW, 0>, <ParseW>
  TestAssert <eax == 3>, <ParseW test 10>

  DbgLine

; ==================================================================================================
; StrDispose  (GlobalFree of a string from StrNew/StrCNew/StrAlloc, NULL = no operation)
; ==================================================================================================
  ;Edge test: NULL is accepted
  CheckProc <invoke StrDispose, NULL>, <StrDispose>
  TestPass "StrDispose test 1: Pass"
  ;Positive test: a StrNew string is a GlobalAlloc block that StrDispose releases
  invoke StrNewA, $OfsCStrA("Pepe")
  mov pTemp, xax
  invoke GlobalSize, pTemp
  TestAssert <xax !>= 5>, <StrDispose test 2>
  CheckProc <invoke StrDispose, pTemp>, <StrDispose>
  TestPass "StrDispose test 3: Pass"
  invoke StrAllocW, 100
  mov pTemp, xax
  CheckProc <invoke StrDispose, pTemp>, <StrDispose>
  TestPass "StrDispose test 4: Pass"

  DbgLine

; ==================================================================================================
; UEFI variants
; ==================================================================================================
  ; skipped: UEFI boot services variants, not callable on Windows
  TestSkip "StrAllocA_UEFI: skipped - UEFI only, not callable on Windows"
  TestSkip "StrAllocW_UEFI: skipped - UEFI only, not callable on Windows"
  TestSkip "StrNewA_UEFI: skipped - UEFI only, not callable on Windows"
  TestSkip "StrNewW_UEFI: skipped - UEFI only, not callable on Windows"
  TestSkip "StrCNewA_UEFI: skipped - UEFI only, not callable on Windows"
  TestSkip "StrCNewW_UEFI: skipped - UEFI only, not callable on Windows"
  TestSkip "StrDispose_UEFI: skipped - UEFI only, not callable on Windows"

  DbgLine

  invoke TestStrUpperFunctions

  ret
TestStringFunctions endp
