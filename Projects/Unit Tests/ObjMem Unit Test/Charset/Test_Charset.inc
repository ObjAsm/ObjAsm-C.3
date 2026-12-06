; ==================================================================================================
; Title:      Test_Charset.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Charset conversion.
; Version:    See ObjMemTest.asm
; ==================================================================================================


.const
;UTF-8 / UTF-16 test vectors (byte/word tables, independent of the source file encoding)
Chs_U8Gruesse   db 47h, 72h, 0C3h, 0BCh, 0C3h, 9Fh, 65h, 0          ;"Gruesse" with u-umlaut and sharp s
Chs_WGruesse    dw 0047h, 0072h, 00FCh, 00DFh, 0065h, 0
Chs_U8Euro      db 0E2h, 82h, 0ACh, 0                                ;U+20AC
Chs_WEuro       dw 20ACh, 0
Chs_U8Smile     db 0F0h, 9Fh, 98h, 80h, 0                            ;U+1F600
Chs_WSmile      dw 0D83Dh, 0DE00h, 0
Chs_U8Max       db 0F4h, 8Fh, 0BFh, 0BFh, 0                          ;U+10FFFF
Chs_WMax        dw 0DBFFh, 0DFFFh, 0
Chs_U8Bound     db 0C2h, 80h, 0DFh, 0BFh, 0E0h, 0A0h, 80h, 0EFh, 0BFh, 0BFh, 0
Chs_WBound      dw 0080h, 07FFh, 0800h, 0FFFFh, 0                    ;2/3 byte boundaries
Chs_U8Mixed     db 41h, 0C3h, 0BCh, 0E2h, 82h, 0ACh, 0F0h, 9Fh, 98h, 80h, 7Ah, 0
Chs_WMixed      dw 0041h, 00FCh, 20ACh, 0D83Dh, 0DE00h, 007Ah, 0     ;A, U+00FC, U+20AC, U+1F600, z
Chs_U8Bad       db 41h, 80h, 42h, 0                                  ;Lone continuation byte
Chs_U8Trunc     db 41h, 0E2h, 82h, 0                                 ;Truncated 3 byte sequence
Chs_WLoneLow    dw 0DC00h, 0                                         ;Isolated low surrogate
Chs_WHighA      dw 0D800h, 0041h, 0                                  ;High surrogate + 'A'
Chs_U8Repl      db 0EFh, 0BFh, 0BDh, 0                               ;U+FFFD
Chs_U8ReplA     db 0EFh, 0BFh, 0BDh, 41h, 0

; --------------------------------------------------------------------------------------------------
; Macro:      ChsT_U2W / ChsT_W2U
; Purpose:    Convert a vector into BufW / BufA (pre-filled with garbage), check the returned
;             BYTE count (eax, including the ZTC), the status (ecx = 0) and the content.
;             Only usable inside TestCharsetFunctions (uses its locals).

ChsT_U2W macro pSrc:req, pExp:req, dExpBytes:req, Num:req
  invoke MemFillB, addr BufW, sizeof BufW, 0FFh
  CheckProc <invoke UTF8ToWide, addr BufW, pSrc, sizeof BufW>, <UTF8ToWide>
  mov dRet, eax
  mov dRet2, ecx
  TestAssert <(dRet == dExpBytes) && (dRet2 == 0)>, <UTF8ToWide test Num>
  invoke MemComp, addr BufW, pExp, dExpBytes
  TestAssert <eax == 0>, <UTF8ToWide content test Num>
endm

ChsT_W2U macro pSrc:req, pExp:req, dExpBytes:req, Num:req
  invoke MemFillB, addr BufA, sizeof BufA, 0FFh
  CheckProc <invoke WideToUTF8, addr BufA, pSrc, sizeof BufA>, <WideToUTF8>
  mov dRet, eax
  mov dRet2, ecx
  TestAssert <(dRet == dExpBytes) && (dRet2 == 0)>, <WideToUTF8 test Num>
  invoke MemComp, addr BufA, pExp, dExpBytes
  TestAssert <eax == 0>, <WideToUTF8 content test Num>
endm

.code
TestCharsetFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local pTemp2:POINTER                                  ;Second dynamically allocated result
  local dRet:DWORD                                      ;Saved eax after a checked call
  local dRet2:DWORD                                     ;Saved ecx after a checked call

  DbgText "Test group: Charset conversion"
  DbgLine

; ==================================================================================================
; StrW2StrA / StrA2StrW
; ==================================================================================================
  CheckProc <invoke StrW2StrA, addr BufA, $OfsCStrW("Hello Pepe Pepa")>, <StrW2StrA>
  invoke StrCompA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  .if eax == 0
    TestPass "StrW2StrA test 1: Pass"
  .else
    TestFail "StrW2StrA test 1: FAIL"
  .endif

  CheckProc <invoke StrA2StrW, addr BufW, $OfsCStrA("Hello Pepe Pepa")>, <StrA2StrW>
  invoke StrCompW, addr BufW, $OfsCStrW("Hello Pepe Pepa")
  .if eax == 0
    TestPass "StrA2StrW test 2: Pass"
  .else
    TestFail "StrA2StrW test 2: FAIL"
  .endif

  ;Edge test: empty string
  CheckProc <invoke StrW2StrA, addr BufA, addr szEmpty>, <StrW2StrA>
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "StrW2StrA test 3: Pass"
  .else
    TestFail "StrW2StrA test 3: FAIL"
  .endif

  CheckProc <invoke StrA2StrW, addr BufW, addr szEmpty>, <StrA2StrW>
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "StrA2StrW test 4: Pass"
  .else
    TestFail "StrA2StrW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; StrA2NewStrW / StrW2NewStrA  (new string in the other charset, CP_ACP, freed with StrDispose)
; ==================================================================================================
  ;Positive test (ASCII only, independent of the ANSI code page)
  CheckProc <invoke StrA2NewStrW, $OfsCStrA("Hello Pepe Pepa")>, <StrA2NewStrW>
  mov pTemp, xax
  TestAssert <pTemp !!= NULL>, <StrA2NewStrW test 1>
  .if pTemp != NULL
    invoke StrCompW, pTemp, $OfsCStrW("Hello Pepe Pepa")
    TestAssert <eax == 0>, <StrA2NewStrW test 2>
    invoke StrDispose, pTemp
  .endif

  CheckProc <invoke StrW2NewStrA, $OfsCStrW("Hello Pepe Pepa")>, <StrW2NewStrA>
  mov pTemp, xax
  TestAssert <pTemp !!= NULL>, <StrW2NewStrA test 1>
  .if pTemp != NULL
    invoke StrCompA, pTemp, $OfsCStrA("Hello Pepe Pepa")
    TestAssert <eax == 0>, <StrW2NewStrA test 2>
    invoke StrDispose, pTemp
  .endif

  ;Edge test: empty strings give a valid, empty new string
  CheckProc <invoke StrA2NewStrW, addr szEmpty>, <StrA2NewStrW>
  mov pTemp, xax
  TestAssert <pTemp !!= NULL>, <StrA2NewStrW test 3>
  .if pTemp != NULL
    mov xax, pTemp
    movzx eax, WORD ptr [xax]
    TestAssert <eax == 0>, <StrA2NewStrW test 4>
    invoke StrDispose, pTemp
  .endif

  CheckProc <invoke StrW2NewStrA, addr szEmpty>, <StrW2NewStrA>
  mov pTemp, xax
  TestAssert <pTemp !!= NULL>, <StrW2NewStrA test 3>
  .if pTemp != NULL
    mov xax, pTemp
    movzx eax, BYTE ptr [xax]
    TestAssert <eax == 0>, <StrW2NewStrA test 4>
    invoke StrDispose, pTemp
  .endif

  ;Round trip A -> W -> A, including ASCII digits and punctuation
  invoke StrA2NewStrW, $OfsCStrA("0123456789 .,-+/=?@_~ AZaz")
  mov pTemp, xax
  invoke StrW2NewStrA, pTemp
  mov pTemp2, xax
  invoke StrCompA, pTemp2, $OfsCStrA("0123456789 .,-+/=?@_~ AZaz")
  TestAssert <eax == 0>, <StrA2NewStrW/StrW2NewStrA round trip test 5>
  invoke StrDispose, pTemp
  invoke StrDispose, pTemp2

  DbgLine

; ==================================================================================================
; UTF8ToWide  (eax = BYTEs written incl. ZTC, ecx = 0 ok / 1 buffer full / 2 conversion error)
; ==================================================================================================
  ;Known-answer tests: 1, 2, 3 and 4 BYTE sequences
  ChsT_U2W offset Chs_U8Gruesse, offset Chs_WGruesse, 12, 1
  ChsT_U2W offset Chs_U8Euro, offset Chs_WEuro, 4, 2
  ChsT_U2W offset Chs_U8Smile, offset Chs_WSmile, 6, 3     ;Surrogate pair
  ChsT_U2W offset Chs_U8Max, offset Chs_WMax, 6, 4         ;U+10FFFF
  ChsT_U2W offset Chs_U8Bound, offset Chs_WBound, 10, 5    ;U+0080, U+07FF, U+0800, U+FFFF
  ChsT_U2W offset Chs_U8Mixed, offset Chs_WMixed, 14, 6
  ChsT_U2W $OfsCStrA("Hello"), $OfsCStrW("Hello"), 12, 7
  ChsT_U2W addr szEmpty, addr szEmpty, 2, 8                 ;Empty input => ZTC only

  ;Negative test: lone continuation BYTE => conversion error, valid prefix + ZTC written
  invoke MemFillB, addr BufW, sizeof BufW, 0FFh
  CheckProc <invoke UTF8ToWide, addr BufW, offset Chs_U8Bad, sizeof BufW>, <UTF8ToWide>
  mov dRet, eax
  mov dRet2, ecx
  TestAssert <(dRet == 4) && (dRet2 == 2)>, <UTF8ToWide test 9>
  invoke StrCompW, addr BufW, $OfsCStrW("A")
  TestAssert <eax == 0>, <UTF8ToWide test 10>

  ;Negative test: truncated 3 BYTE sequence (ZTC inside the sequence)
  invoke MemFillB, addr BufW, sizeof BufW, 0FFh
  CheckProc <invoke UTF8ToWide, addr BufW, offset Chs_U8Trunc, sizeof BufW>, <UTF8ToWide>
  mov dRet, eax
  mov dRet2, ecx
  TestAssert <(dRet == 4) && (dRet2 == 2)>, <UTF8ToWide test 11>
  invoke StrCompW, addr BufW, $OfsCStrW("A")
  TestAssert <eax == 0>, <UTF8ToWide test 12>

  ;Edge test: buffer full (6 BYTEs = 2 chars + ZTC)
  invoke MemFillB, addr BufW, sizeof BufW, 0FFh
  CheckProc <invoke UTF8ToWide, addr BufW, offset Chs_U8Gruesse, 6>, <UTF8ToWide>
  mov dRet, eax
  mov dRet2, ecx
  TestAssert <(dRet == 6) && (dRet2 == 1)>, <UTF8ToWide test 13>
  invoke StrCompW, addr BufW, $OfsCStrW("Gr")
  TestAssert <eax == 0>, <UTF8ToWide test 14>
  movzx eax, WORD ptr [BufW + 6]
  TestAssert <eax == 0FFFFh>, <UTF8ToWide test 15>        ;Nothing written beyond the buffer

  ;Edge test: odd buffer size is rounded down to an even size
  invoke MemFillB, addr BufW, sizeof BufW, 0FFh
  CheckProc <invoke UTF8ToWide, addr BufW, offset Chs_U8Gruesse, 7>, <UTF8ToWide>
  mov dRet, eax
  mov dRet2, ecx
  TestAssert <(dRet == 6) && (dRet2 == 1)>, <UTF8ToWide test 16>
  movzx eax, BYTE ptr [BufW + 6]
  TestAssert <eax == 0FFh>, <UTF8ToWide test 17>

  ;Edge test: a surrogate pair needs 2 WORDs + ZTC; 4 BYTEs are not enough
  invoke MemFillB, addr BufW, sizeof BufW, 0FFh
  CheckProc <invoke UTF8ToWide, addr BufW, offset Chs_U8Smile, 4>, <UTF8ToWide>
  mov dRet, eax
  mov dRet2, ecx
  TestAssert <(dRet == 2) && (dRet2 == 1)>, <UTF8ToWide test 18>
  movzx eax, WORD ptr [BufW]
  movzx ecx, WORD ptr [BufW + 2]
  TestAssert <(eax == 0) && (ecx == 0FFFFh)>, <UTF8ToWide test 19>

  ;Edge test: buffer size 0 => nothing written, 0 BYTEs written
  invoke MemFillB, addr BufW, sizeof BufW, 0FFh
  mov eax, 0DEADh                                       ;Detect an unset return value
  CheckProc <invoke UTF8ToWide, addr BufW, offset Chs_U8Gruesse, 0>, <UTF8ToWide>
  mov dRet, eax
  movzx eax, WORD ptr [BufW]
  TestAssert <eax == 0FFFFh>, <UTF8ToWide test 20>
  ; Was LIBRARY BUG (fixed): with dBufferSize < 2 UTF8ToWide jumps to @@End without setting eax, so the
  ;               documented "number of BYTEs written" (0) is not returned (eax is undefined).
  TestAssert <dRet == 0>, <UTF8ToWide test 21>

  DbgLine

; ==================================================================================================
; UTF8ToWideSize  (BYTEs needed for the WIDE result incl. ZTC, 0 on failure)
; ==================================================================================================
  CheckProc <invoke UTF8ToWideSize, offset Chs_U8Gruesse>, <UTF8ToWideSize>
  TestAssert <eax == 12>, <UTF8ToWideSize test 1>
  CheckProc <invoke UTF8ToWideSize, offset Chs_U8Euro>, <UTF8ToWideSize>
  TestAssert <eax == 4>, <UTF8ToWideSize test 2>
  CheckProc <invoke UTF8ToWideSize, offset Chs_U8Bound>, <UTF8ToWideSize>
  TestAssert <eax == 10>, <UTF8ToWideSize test 3>
  CheckProc <invoke UTF8ToWideSize, addr szEmpty>, <UTF8ToWideSize>
  TestAssert <eax == 2>, <UTF8ToWideSize test 4>
  ;Negative tests: NULL and invalid lead BYTE => 0
  CheckProc <invoke UTF8ToWideSize, NULL>, <UTF8ToWideSize>
  TestAssert <eax == 0>, <UTF8ToWideSize test 5>
  CheckProc <invoke UTF8ToWideSize, offset Chs_U8Bad>, <UTF8ToWideSize>
  TestAssert <eax == 0>, <UTF8ToWideSize test 6>
  ;Supplementary plane: a 4 BYTE sequence becomes a surrogate pair (2 WORDs)
  ; Was LIBRARY BUG (fixed): UTF8ToWideSize counts a 4 BYTE sequence as one WORD (add eax, sizeof(WORD)),
  ;               but UTF8ToWide writes 2 WORDs (surrogate pair) => buffer too small by 2 BYTEs.
  CheckProc <invoke UTF8ToWideSize, offset Chs_U8Smile>, <UTF8ToWideSize>
  TestAssert <eax == 6>, <UTF8ToWideSize test 7>
  ;Consistency: the size must match what UTF8ToWide actually writes
  invoke UTF8ToWide, addr BufW, offset Chs_U8Mixed, sizeof BufW
  mov dRet, eax
  CheckProc <invoke UTF8ToWideSize, offset Chs_U8Mixed>, <UTF8ToWideSize>
  TestAssert <eax == dRet>, <UTF8ToWideSize test 8>      ;Was LIBRARY BUG (fixed) (same cause as test 7)

  DbgLine

; ==================================================================================================
; WideToUTF8  (eax = BYTEs written incl. ZTC, ecx = 0 ok / 1 buffer full)
; ==================================================================================================
  ;Known-answer tests
  ChsT_W2U offset Chs_WGruesse, offset Chs_U8Gruesse, 8, 1
  ChsT_W2U offset Chs_WEuro, offset Chs_U8Euro, 4, 2
  ChsT_W2U offset Chs_WSmile, offset Chs_U8Smile, 5, 3     ;Surrogate pair => 4 BYTEs
  ChsT_W2U offset Chs_WBound, offset Chs_U8Bound, 11, 4
  ChsT_W2U offset Chs_WMixed, offset Chs_U8Mixed, 12, 5
  ChsT_W2U addr szEmpty, addr szEmpty, 1, 6
  ;Isolated surrogates are replaced by U+FFFD
  ChsT_W2U offset Chs_WLoneLow, offset Chs_U8Repl, 4, 7
  ChsT_W2U offset Chs_WHighA, offset Chs_U8ReplA, 5, 8
  ;U+10FFFF (highest code point) must be F4 8F BF BF
  ; Was LIBRARY BUG (fixed): the first BYTE is computed with "shr cx, 18" on a 16-bit register, which always
  ;               gives 0, so code points >= U+40000 get F0 instead of F1..F4 (e.g. F0 8F BF BF).
  ChsT_W2U offset Chs_WMax, offset Chs_U8Max, 5, 9

  ;Edge test: buffer full (4 BYTEs: "Gr" + ZTC, the 2 BYTE u-umlaut does not fit)
  invoke MemFillB, addr BufA, sizeof BufA, 0FFh
  CheckProc <invoke WideToUTF8, addr BufA, offset Chs_WGruesse, 4>, <WideToUTF8>
  mov dRet, eax
  mov dRet2, ecx
  TestAssert <(dRet == 3) && (dRet2 == 1)>, <WideToUTF8 test 10>
  invoke StrCompA, addr BufA, $OfsCStrA("Gr")
  TestAssert <eax == 0>, <WideToUTF8 test 11>
  movzx eax, BYTE ptr [BufA + 3]
  TestAssert <eax == 0FFh>, <WideToUTF8 test 12>

  ;Edge test: buffer size 1 => only the ZTC
  invoke MemFillB, addr BufA, sizeof BufA, 0FFh
  CheckProc <invoke WideToUTF8, addr BufA, offset Chs_WGruesse, 1>, <WideToUTF8>
  mov dRet, eax
  mov dRet2, ecx
  TestAssert <(dRet == 1) && (dRet2 == 1)>, <WideToUTF8 test 13>
  movzx eax, BYTE ptr [BufA]
  movzx ecx, BYTE ptr [BufA + 1]
  TestAssert <(eax == 0) && (ecx == 0FFh)>, <WideToUTF8 test 14>

  ;Edge test: buffer size 0 => nothing may be written
  ; Was LIBRARY BUG (fixed): with dBufferSize = 0 WideToUTF8 jumps to @@End, which still writes the ZTC
  ;               (1 BYTE overflow) and returns eax = 1.
  invoke MemFillB, addr BufA, sizeof BufA, 0FFh
  CheckProc <invoke WideToUTF8, addr BufA, offset Chs_WGruesse, 0>, <WideToUTF8>
  mov dRet, eax
  movzx eax, BYTE ptr [BufA]
  TestAssert <(eax == 0FFh) && (dRet == 0)>, <WideToUTF8 test 15>

  DbgLine

; ==================================================================================================
; WideToUTF8Size  (BYTEs needed for the UTF-8 result incl. ZTC, 0 on failure)
; ==================================================================================================
  CheckProc <invoke WideToUTF8Size, offset Chs_WGruesse>, <WideToUTF8Size>
  TestAssert <eax == 8>, <WideToUTF8Size test 1>
  CheckProc <invoke WideToUTF8Size, offset Chs_WEuro>, <WideToUTF8Size>
  TestAssert <eax == 4>, <WideToUTF8Size test 2>
  CheckProc <invoke WideToUTF8Size, offset Chs_WBound>, <WideToUTF8Size>
  TestAssert <eax == 11>, <WideToUTF8Size test 3>
  CheckProc <invoke WideToUTF8Size, addr szEmpty>, <WideToUTF8Size>
  TestAssert <eax == 1>, <WideToUTF8Size test 4>
  CheckProc <invoke WideToUTF8Size, NULL>, <WideToUTF8Size>
  TestAssert <eax == 0>, <WideToUTF8Size test 5>
  ;Isolated surrogate => U+FFFD = 3 BYTEs
  CheckProc <invoke WideToUTF8Size, offset Chs_WLoneLow>, <WideToUTF8Size>
  TestAssert <eax == 4>, <WideToUTF8Size test 6>
  ;Surrogate pair => 4 BYTEs
  ; Was LIBRARY BUG (fixed): WideToUTF8Size counts each surrogate as 3 BYTEs (6 instead of 4); the header
  ;               note "maximum of three bytes" ignores surrogate pairs, which WideToUTF8 encodes
  ;               as one 4 BYTE sequence. Over-estimation only (safe, but inexact).
  CheckProc <invoke WideToUTF8Size, offset Chs_WSmile>, <WideToUTF8Size>
  TestAssert <eax == 5>, <WideToUTF8Size test 7>

  DbgLine

; ==================================================================================================
; UTF-8 <-> WIDE round trips
; ==================================================================================================
  invoke UTF8ToWide, addr BufW, offset Chs_U8Mixed, sizeof BufW
  invoke WideToUTF8, addr BufA, addr BufW, sizeof BufA
  mov dRet, eax
  invoke StrCompA, addr BufA, offset Chs_U8Mixed
  TestAssert <(eax == 0) && (dRet == 12)>, <UTF8ToWide/WideToUTF8 round trip test 1>

  invoke WideToUTF8, addr BufA, offset Chs_WBound, sizeof BufA
  invoke UTF8ToWide, addr BufW, addr BufA, sizeof BufW
  invoke StrCompW, addr BufW, offset Chs_WBound
  TestAssert <eax == 0>, <WideToUTF8/UTF8ToWide round trip test 2>

  ;Buffer sized with WideToUTF8Size is large enough
  invoke WideToUTF8Size, offset Chs_WGruesse
  mov dRet, eax
  invoke WideToUTF8, addr BufA, offset Chs_WGruesse, dRet
  mov dRet2, ecx
  TestAssert <(eax == dRet) && (dRet2 == 0)>, <WideToUTF8Size/WideToUTF8 test 3>

  DbgLine

  ret
TestCharsetFunctions endp
