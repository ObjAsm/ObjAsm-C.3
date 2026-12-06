; ==================================================================================================
; Title:      Test_Encode.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Encoding, hashing and compression.
; Version:    See ObjMemTest.asm
; ==================================================================================================


% include &IncPath&Windows\compressapi.inc
% includelib &LibPath&Windows\Cabinet.lib

;The URL escape procedures are defined in 64\URL.asm but have no prototypes in ObjMem.inc
UrlEscDecode      proto :PSTRINGW, :PSTRINGW, :DWORD
UrlEscEncode      proto :PSTRINGW, :PSTRINGW, :DWORD
UrlEscEncodeSize  proto :PSTRINGW

.const
;RFC 4648 known answers (MD5 / SHA-1 of "abc")
Enc_MD5_abc     db 090h, 001h, 050h, 098h, 03Ch, 0D2h, 04Fh, 0B0h
                db 0D6h, 096h, 03Fh, 07Dh, 028h, 0E1h, 07Fh, 072h
Enc_SHA1_abc    db 0A9h, 099h, 03Eh, 036h, 047h, 006h, 081h, 06Ah, 0BAh, 03Eh
                db 025h, 071h, 078h, 050h, 0C2h, 06Ch, 09Ch, 0D0h, 0D8h, 09Dh
Enc_WideBad     dw 'Z', 'm', '9', 'v', 20ACh, 'A', '=', '=', 0   ;Contains a char > 255
Enc_FBFF        db 0FBh, 0FFh                           ;"+/8=" (default), "-_8=" (URL alphabet)

;Binary round trip data: all 256 BYTE values
Enc_AllBytes    label BYTE
  ??EncVal = 0
  repeat 256
    db ??EncVal
    ??EncVal = ??EncVal + 1
  endm

;Compression round trip data
Enc_CompData    label BYTE
  db 6 dup ("The quick brown fox jumps over the lazy dog. 0123456789 ")
Enc_CompDataSize equ $ - Enc_CompData

.data
align 16
Enc_CrcBuf      db 64 dup (0)                           ;16-byte aligned CRC buffer

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  Enc_CheckBuf
; Purpose:    Check a returned (buffer, size) pair against expected content and free the buffer.
; Arguments:  Arg1: -> Returned buffer (MemAlloc'ed) or NULL.
;             Arg2: Returned size in BYTEs.
;             Arg3: -> Expected content.
;             Arg4: Expected size in BYTEs. If 0, a NULL buffer and a zero size are expected.
; Return:     eax = TRUE if matching, otherwise FALSE.

Enc_CheckBuf proc pBuf:POINTER, dSize:DWORD, pExp:POINTER, dExpSize:DWORD
  local dResult:DWORD

  mov dResult, FALSE
  .if dExpSize == 0
    .if pBuf == NULL && dSize == 0
      mov dResult, TRUE
    .endif
  .else
    mov eax, dSize
    .if pBuf != NULL && eax == dExpSize
      invoke MemComp, pBuf, pExp, dSize
      .if eax == 0
        mov dResult, TRUE
      .endif
    .endif
  .endif
  .if pBuf != NULL
    MemFree pBuf
  .endif
  mov eax, dResult
  ret
Enc_CheckBuf endp

;Store the (xax, ecx) result of the previous call and check it with Enc_CheckBuf
Enc_Check macro TestName:req, pExp:req, dExpSize:req
  mov pTemp, xax
  mov dSize, ecx
  invoke Enc_CheckBuf, pTemp, dSize, pExp, dExpSize
  TestAssert <eax == TRUE>, <TestName>
endm

TestEncodeFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local dSize:DWORD, pTemp2:POINTER, dSize2:DWORD, dRes:DWORD, hFile:HANDLE, dBytes:DWORD
  local cDirW[MAX_PATH]:CHRW, cFileW[MAX_PATH]:CHRW, cFileA[MAX_PATH]:CHRA
  local bHash[64]:BYTE

  DbgText "Test group: Encoding, hashing and compression"
  DbgLine

; ==================================================================================================
; Base64EncodeA  (RFC 4648 section 10 vectors; returns xax -> buffer (no ZTC), ecx = size)
; ==================================================================================================
  CheckProc <invoke Base64EncodeA, offset szEmpty, 0, NULL>, <Base64EncodeA>
  Enc_Check <Base64EncodeA test 1>, NULL, 0             ;"" => NULL, 0
  CheckProc <invoke Base64EncodeA, $OfsCStrA("f"), 1, NULL>, <Base64EncodeA>
  Enc_Check <Base64EncodeA test 2>, $OfsCStrA("Zg=="), 4
  CheckProc <invoke Base64EncodeA, $OfsCStrA("fo"), 2, NULL>, <Base64EncodeA>
  Enc_Check <Base64EncodeA test 3>, $OfsCStrA("Zm8="), 4
  CheckProc <invoke Base64EncodeA, $OfsCStrA("foo"), 3, NULL>, <Base64EncodeA>
  Enc_Check <Base64EncodeA test 4>, $OfsCStrA("Zm9v"), 4
  CheckProc <invoke Base64EncodeA, $OfsCStrA("foob"), 4, NULL>, <Base64EncodeA>
  Enc_Check <Base64EncodeA test 5>, $OfsCStrA("Zm9vYg=="), 8
  CheckProc <invoke Base64EncodeA, $OfsCStrA("fooba"), 5, NULL>, <Base64EncodeA>
  Enc_Check <Base64EncodeA test 6>, $OfsCStrA("Zm9vYmE="), 8
  CheckProc <invoke Base64EncodeA, $OfsCStrA("foobar"), 6, NULL>, <Base64EncodeA>
  Enc_Check <Base64EncodeA test 7>, $OfsCStrA("Zm9vYmFy"), 8

  ;Alphabets: 0xFB 0xFF => "+/8=" (default), "-_8=" (URL)
  CheckProc <invoke Base64EncodeA, offset Enc_FBFF, 2, offset BASE64_DEFAULT_ALPHABET>, <Base64EncodeA>
  Enc_Check <Base64EncodeA test 8>, $OfsCStrA("+/8="), 4
  CheckProc <invoke Base64EncodeA, offset Enc_FBFF, 2, offset BASE64_URL_ALPHABET>, <Base64EncodeA>
  Enc_Check <Base64EncodeA test 9>, $OfsCStrA("-_8="), 4

  DbgLine

; ==================================================================================================
; Base64DecodeA  (returns xax -> decoded data, ecx = size; on error NULL, 0)
; ==================================================================================================
  CheckProc <invoke Base64DecodeA, $OfsCStrA("Zg=="), 4, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 1>, $OfsCStrA("f"), 1
  CheckProc <invoke Base64DecodeA, $OfsCStrA("Zm8="), 4, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 2>, $OfsCStrA("fo"), 2
  CheckProc <invoke Base64DecodeA, $OfsCStrA("Zm9v"), 4, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 3>, $OfsCStrA("foo"), 3
  CheckProc <invoke Base64DecodeA, $OfsCStrA("Zm9vYg=="), 8, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 4>, $OfsCStrA("foob"), 4
  CheckProc <invoke Base64DecodeA, $OfsCStrA("Zm9vYmE="), 8, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 5>, $OfsCStrA("fooba"), 5
  CheckProc <invoke Base64DecodeA, $OfsCStrA("Zm9vYmFy"), 8, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 6>, $OfsCStrA("foobar"), 6

  ;Edge tests: empty input => NULL, 0; invalid character => NULL, 0
  ; Was LIBRARY BUG (fixed): for empty input Base64Decode_TX.inc returns ecx = dDecodedDataSize - dCount
  ;   with dCount never initialized (only set when the size is != 0) => garbage size (test 7).
  CheckProc <invoke Base64DecodeA, offset szEmpty, 0, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 7>, NULL, 0
  CheckProc <invoke Base64DecodeA, $OfsCStrA("Zm9v!A=="), 8, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 8>, NULL, 0

  ;Decode tables: "-_8=" is valid only with the URL table
  CheckProc <invoke Base64DecodeA, $OfsCStrA("-_8="), 4, offset BASE64_URL_DECODE_TABLE>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 9>, offset Enc_FBFF, 2
  CheckProc <invoke Base64DecodeA, $OfsCStrA("-_8="), 4, offset BASE64_DEFAULT_DECODE_TABLE>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 10>, NULL, 0
  CheckProc <invoke Base64DecodeA, $OfsCStrA("+/8="), 4, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 11>, offset Enc_FBFF, 2

  ;Round trip of all 256 BYTE values
  invoke Base64EncodeA, offset Enc_AllBytes, 256, NULL
  mov pTemp2, xax
  mov dSize2, ecx
  CheckProc <invoke Base64DecodeA, pTemp2, dSize2, NULL>, <Base64DecodeA>
  Enc_Check <Base64DecodeA test 12>, offset Enc_AllBytes, 256
  MemFree pTemp2

  DbgLine

; ==================================================================================================
; Base64EncodeW / Base64DecodeW
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): Base64Encode_TX.inc allocates dEncodedDataSize BYTEs, but that value is the
  ;   number of encoded CHARs; the WIDE version writes 2 BYTEs per char => heap buffer overflow.
  ;   It also returns ecx = number of chars, while the header documents a size in BYTEs.
  ;   Only a 1-byte input is used here (4 chars = 8 BYTEs written into a 4-byte block, which stays
  ;   within the 16-byte heap granule), so the test itself does not corrupt the heap.
  CheckProc <invoke Base64EncodeW, offset szEmpty, 0, NULL>, <Base64EncodeW>
  Enc_Check <Base64EncodeW test 1>, NULL, 0
  CheckProc <invoke Base64EncodeW, $OfsCStrA("f"), 1, NULL>, <Base64EncodeW>
  mov pTemp, xax
  mov dSize, ecx
  invoke MemComp, pTemp, $OfsCStrW("Zg=="), 4*sizeof(CHRW)
  TestAssert <eax == 0>, <Base64EncodeW test 2>         ;Content
  TestAssert <dSize == 4*sizeof(CHRW)>, <Base64EncodeW test 3>  ;Documented size in BYTEs
  invoke HeapSize, hProcessHeap, 0, pTemp
  TestAssert <xax !>= 4*sizeof(CHRW)>, <Base64EncodeW test 4>   ;Allocation large enough?
  MemFree pTemp

  ;Decode: the size is passed in BYTEs, as documented and as returned by Base64EncodeW.
  ;(Test arguments changed from char counts to BYTE counts after the library fix below.)
  CheckProc <invoke Base64DecodeW, $OfsCStrW("Zm9vYmFy"), 8*sizeof(CHRW), NULL>, <Base64DecodeW>
  Enc_Check <Base64DecodeW test 1>, $OfsCStrA("foobar"), 6
  CheckProc <invoke Base64DecodeW, $OfsCStrW("Zm9vYg=="), 8*sizeof(CHRW), NULL>, <Base64DecodeW>
  Enc_Check <Base64DecodeW test 2>, $OfsCStrA("foob"), 4
  CheckProc <invoke Base64DecodeW, $OfsCStrW("-_8="), 4*sizeof(CHRW), offset BASE64_URL_DECODE_TABLE>, <Base64DecodeW>
  Enc_Check <Base64DecodeW test 3>, offset Enc_FBFF, 2
  ;Invalid: char > 255 and invalid ASCII char
  CheckProc <invoke Base64DecodeW, offset Enc_WideBad, 8*sizeof(CHRW), NULL>, <Base64DecodeW>
  Enc_Check <Base64DecodeW test 4>, NULL, 0
  CheckProc <invoke Base64DecodeW, $OfsCStrW("Zm9v*A=="), 8*sizeof(CHRW), NULL>, <Base64DecodeW>
  Enc_Check <Base64DecodeW test 5>, NULL, 0
  ; Was LIBRARY BUG (fixed): the header documents the encoded size in BYTEs (here 16), but the
  ;   proc treated it as a char count.
  CheckProc <invoke Base64DecodeW, $OfsCStrW("Zm9vYmFy"), 8*sizeof(CHRW), NULL>, <Base64DecodeW>
  Enc_Check <Base64DecodeW test 6>, $OfsCStrA("foobar"), 6

  DbgLine

; ==================================================================================================
; Base32EncodeA  (RFC 4648 section 10 vectors)
; ==================================================================================================
  CheckProc <invoke Base32EncodeA, offset szEmpty, 0, NULL>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 1>, NULL, 0
  CheckProc <invoke Base32EncodeA, $OfsCStrA("f"), 1, NULL>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 2>, $OfsCStrA("MY======"), 8
  CheckProc <invoke Base32EncodeA, $OfsCStrA("fo"), 2, NULL>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 3>, $OfsCStrA("MZXQ===="), 8
  CheckProc <invoke Base32EncodeA, $OfsCStrA("foo"), 3, NULL>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 4>, $OfsCStrA("MZXW6==="), 8
  CheckProc <invoke Base32EncodeA, $OfsCStrA("foob"), 4, NULL>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 5>, $OfsCStrA("MZXW6YQ="), 8
  CheckProc <invoke Base32EncodeA, $OfsCStrA("fooba"), 5, NULL>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 6>, $OfsCStrA("MZXW6YTB"), 8
  CheckProc <invoke Base32EncodeA, $OfsCStrA("foobar"), 6, NULL>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 7>, $OfsCStrA("MZXW6YTBOI======"), 16
  ;Extended hex alphabet (RFC 4648 section 10: BASE32-HEX)
  CheckProc <invoke Base32EncodeA, $OfsCStrA("f"), 1, offset BASE32_HEX_ALPHABET>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 8>, $OfsCStrA("CO======"), 8
  CheckProc <invoke Base32EncodeA, $OfsCStrA("foobar"), 6, offset BASE32_HEX_ALPHABET>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 9>, $OfsCStrA("CPNMUOJ1E8======"), 16
  CheckProc <invoke Base32EncodeA, $OfsCStrA("foobar"), 6, offset BASE32_DEFAULT_ALPHABET>, <Base32EncodeA>
  Enc_Check <Base32EncodeA test 10>, $OfsCStrA("MZXW6YTBOI======"), 16

  DbgLine

; ==================================================================================================
; Base32DecodeA
; ==================================================================================================
  CheckProc <invoke Base32DecodeA, $OfsCStrA("MY======"), 8, NULL>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 1>, $OfsCStrA("f"), 1
  CheckProc <invoke Base32DecodeA, $OfsCStrA("MZXQ===="), 8, NULL>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 2>, $OfsCStrA("fo"), 2
  CheckProc <invoke Base32DecodeA, $OfsCStrA("MZXW6==="), 8, NULL>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 3>, $OfsCStrA("foo"), 3
  CheckProc <invoke Base32DecodeA, $OfsCStrA("MZXW6YQ="), 8, NULL>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 4>, $OfsCStrA("foob"), 4
  CheckProc <invoke Base32DecodeA, $OfsCStrA("MZXW6YTB"), 8, NULL>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 5>, $OfsCStrA("fooba"), 5
  CheckProc <invoke Base32DecodeA, $OfsCStrA("MZXW6YTBOI======"), 16, NULL>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 6>, $OfsCStrA("foobar"), 6
  ;Hex decode table
  CheckProc <invoke Base32DecodeA, $OfsCStrA("CPNMUOJ1E8======"), 16, offset BASE32_HEX_DECODE_TABLE>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 7>, $OfsCStrA("foobar"), 6
  CheckProc <invoke Base32DecodeA, $OfsCStrA("MZXW6YTBOI======"), 16, offset BASE32_DEFAULT_DECODE_TABLE>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 8>, $OfsCStrA("foobar"), 6
  ;Edge tests: empty input, invalid char ('1' is not in the default alphabet)
  ; Was LIBRARY BUG (fixed): same uninitialized dCount as Base64Decode for empty input => garbage ecx (test 9).
  CheckProc <invoke Base32DecodeA, offset szEmpty, 0, NULL>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 9>, NULL, 0
  CheckProc <invoke Base32DecodeA, $OfsCStrA("MZXW6YT1"), 8, NULL>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 10>, NULL, 0
  ;Round trip of all 256 BYTE values
  invoke Base32EncodeA, offset Enc_AllBytes, 256, NULL
  mov pTemp2, xax
  mov dSize2, ecx
  CheckProc <invoke Base32DecodeA, pTemp2, dSize2, NULL>, <Base32DecodeA>
  Enc_Check <Base32DecodeA test 11>, offset Enc_AllBytes, 256
  MemFree pTemp2

  DbgLine

; ==================================================================================================
; Base32EncodeW / Base32DecodeW
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): same allocation issue as Base64EncodeW (char count used as BYTE size, ecx =
  ;   chars instead of BYTEs). A 1-byte input writes 16 BYTEs into an 8-byte block (same 16-byte
  ;   heap granule), so the test does not corrupt the heap.
  CheckProc <invoke Base32EncodeW, offset szEmpty, 0, NULL>, <Base32EncodeW>
  Enc_Check <Base32EncodeW test 1>, NULL, 0
  CheckProc <invoke Base32EncodeW, $OfsCStrA("f"), 1, NULL>, <Base32EncodeW>
  mov pTemp, xax
  mov dSize, ecx
  invoke MemComp, pTemp, $OfsCStrW("MY======"), 8*sizeof(CHRW)
  TestAssert <eax == 0>, <Base32EncodeW test 2>
  TestAssert <dSize == 8*sizeof(CHRW)>, <Base32EncodeW test 3>
  invoke HeapSize, hProcessHeap, 0, pTemp
  TestAssert <xax !>= 8*sizeof(CHRW)>, <Base32EncodeW test 4>
  MemFree pTemp

  ; Was LIBRARY BUG (fixed): in Base32Decode_TX.inc the WIDE range check is "cmp Reg32, 255 / jbe @@Error"
  ;   (inverted; Base64Decode_TX.inc uses "ja"), so every valid char is rejected.
  ;(Sizes passed in BYTEs as documented; changed from char counts after the library fix.)
  CheckProc <invoke Base32DecodeW, $OfsCStrW("MZXW6YTBOI======"), 16*sizeof(CHRW), NULL>, <Base32DecodeW>
  Enc_Check <Base32DecodeW test 1>, $OfsCStrA("foobar"), 6
  CheckProc <invoke Base32DecodeW, $OfsCStrW("MY======"), 8*sizeof(CHRW), NULL>, <Base32DecodeW>
  Enc_Check <Base32DecodeW test 2>, $OfsCStrA("f"), 1
  CheckProc <invoke Base32DecodeW, $OfsCStrW("MZXW6YT1"), 8*sizeof(CHRW), NULL>, <Base32DecodeW>
  Enc_Check <Base32DecodeW test 3>, NULL, 0

  DbgLine

; ==================================================================================================
; UrlEscEncodeSize / UrlEscEncode / UrlEscDecode  (WIDE strings, sizes in BYTEs)
; ==================================================================================================
  ;"a b?" => "a%20b%3F" => 9 chars incl. ZTC = 18 BYTEs
  CheckProc <invoke UrlEscEncodeSize, $OfsCStrW("a b?")>, <UrlEscEncodeSize>
  TestAssert <eax == 18>, <UrlEscEncodeSize test 1>
  CheckProc <invoke UrlEscEncodeSize, offset szEmpty>, <UrlEscEncodeSize>
  TestAssert <eax == 2>, <UrlEscEncodeSize test 2>        ;Only the ZTC
  CheckProc <invoke UrlEscEncodeSize, $OfsCStrW("abc~")>, <UrlEscEncodeSize>
  TestAssert <eax == 10>, <UrlEscEncodeSize test 3>       ;Unreserved chars are not escaped

  CheckProc <invoke UrlEscEncode, $OfsCStrW("a b?"), addr BufW, sizeof(BufW)>, <UrlEscEncode>
  TestAssert <eax == 9>, <UrlEscEncode test 1>            ;Chars written incl. ZTC
  invoke StrCompW, addr BufW, $OfsCStrW("a%20b%3F")
  TestAssert <eax == 0>, <UrlEscEncode test 2>
  CheckProc <invoke UrlEscEncode, $OfsCStrW("abc~"), addr BufW, sizeof(BufW)>, <UrlEscEncode>
  TestAssert <eax == 5>, <UrlEscEncode test 3>
  invoke StrCompW, addr BufW, $OfsCStrW("abc~")
  TestAssert <eax == 0>, <UrlEscEncode test 4>

  CheckProc <invoke UrlEscDecode, $OfsCStrW("a%20b%3f"), addr BufW2, sizeof(BufW2)>, <UrlEscDecode>
  TestAssert <eax == 5>, <UrlEscDecode test 1>            ;Chars written incl. ZTC
  invoke StrCompW, addr BufW2, $OfsCStrW("a b?")
  TestAssert <eax == 0>, <UrlEscDecode test 2>
  ;Invalid hex digit => 0
  CheckProc <invoke UrlEscDecode, $OfsCStrW("x%G1"), addr BufW2, sizeof(BufW2)>, <UrlEscDecode>
  TestAssert <eax == 0>, <UrlEscDecode test 3>
  ;Round trip
  invoke UrlEscEncode, $OfsCStrW("Key=Value&x=[1, 2]"), addr BufW, sizeof(BufW)
  CheckProc <invoke UrlEscDecode, addr BufW, addr BufW2, sizeof(BufW2)>, <UrlEscDecode>
  invoke StrCompW, addr BufW2, $OfsCStrW("Key=Value&x=[1, 2]")
  TestAssert <eax == 0>, <UrlEscDecode test 4>

  DbgLine

; ==================================================================================================
; aCRC32C / uCRC32C  (CRC-32C Castagnoli; check value of "123456789" = E3069283h)
; ==================================================================================================
  invoke MemClone, offset Enc_CrcBuf, $OfsCStrA("123456789"), 9
  CheckProc <invoke aCRC32C, offset Enc_CrcBuf, 9>, <aCRC32C>
  TestAssert <eax == 0E3069283h>, <aCRC32C test 1>
  CheckProc <invoke aCRC32C, offset Enc_CrcBuf, 0>, <aCRC32C>
  TestAssert <eax == 0>, <aCRC32C test 2>                 ;Empty input => 0
  CheckProc <invoke uCRC32C, offset Enc_CrcBuf, 9>, <uCRC32C>
  TestAssert <eax == 0E3069283h>, <uCRC32C test 1>        ;Aligned start

  ;Unaligned starts: offset + count < 8 (short path) and >= 8 (pre-bytes path)
  ; Was LIBRARY BUG (fixed): uCRC32C_XP.inc dispatches the pre-bytes handler with the misalignment offset
  ;   (xbx = pMem and 7) instead of the number of leading bytes (8 - offset), and subtracts the
  ;   offset from the count. E.g. offset 1 runs @@Digest1PreBytes, which digests only byte 7 of the
  ;   aligned QWORD instead of bytes 1..7. Tests 2, 3, 4 and 7 (offset + count >= 8) fail; the
  ;   short path (test 5) and aligned starts are correct.
  invoke MemZero, offset Enc_CrcBuf, sizeof(Enc_CrcBuf)
  invoke MemClone, offset Enc_CrcBuf + 1, $OfsCStrA("123456789"), 9
  CheckProc <invoke uCRC32C, offset Enc_CrcBuf + 1, 9>, <uCRC32C>
  TestAssert <eax == 0E3069283h>, <uCRC32C test 2>
  invoke MemZero, offset Enc_CrcBuf, sizeof(Enc_CrcBuf)
  invoke MemClone, offset Enc_CrcBuf + 3, $OfsCStrA("123456789"), 9
  CheckProc <invoke uCRC32C, offset Enc_CrcBuf + 3, 9>, <uCRC32C>
  TestAssert <eax == 0E3069283h>, <uCRC32C test 3>
  invoke MemZero, offset Enc_CrcBuf, sizeof(Enc_CrcBuf)
  invoke MemClone, offset Enc_CrcBuf + 7, $OfsCStrA("123456789"), 9
  CheckProc <invoke uCRC32C, offset Enc_CrcBuf + 7, 9>, <uCRC32C>
  TestAssert <eax == 0E3069283h>, <uCRC32C test 4>
  invoke MemZero, offset Enc_CrcBuf, sizeof(Enc_CrcBuf)
  invoke MemClone, offset Enc_CrcBuf + 2, $OfsCStrA("1234"), 4
  CheckProc <invoke uCRC32C, offset Enc_CrcBuf + 2, 4>, <uCRC32C>
  mov dRes, eax
  invoke MemClone, offset Enc_CrcBuf + 32, $OfsCStrA("1234"), 4
  invoke aCRC32C, offset Enc_CrcBuf + 32, 4
  TestAssert <eax == dRes>, <uCRC32C test 5>              ;Short unaligned == aligned
  CheckProc <invoke uCRC32C, offset Enc_CrcBuf + 5, 0>, <uCRC32C>
  TestAssert <eax == 0>, <uCRC32C test 6>                 ;Empty input => 0
  ;Longer buffer: unaligned result must equal the aligned one
  invoke MemClone, offset Enc_CrcBuf, $OfsCStrA("The quick brown fox jumps over"), 30
  invoke aCRC32C, offset Enc_CrcBuf, 30
  mov dRes, eax
  invoke MemZero, offset Enc_CrcBuf, sizeof(Enc_CrcBuf)
  invoke MemClone, offset Enc_CrcBuf + 5, $OfsCStrA("The quick brown fox jumps over"), 30
  CheckProc <invoke uCRC32C, offset Enc_CrcBuf + 5, 30>, <uCRC32C>
  TestAssert <eax == dRes>, <uCRC32C test 7>

  DbgLine

; ==================================================================================================
; GetFileHashA / GetFileHashW  (raw hash BYTEs of a file; eax = 0 on success, -1 on error)
; ==================================================================================================
  ;Create %TEMP%\ObjMemTest_Enc\hash.txt containing "abc"
  invoke GetTempPathW, MAX_PATH, addr cDirW
  invoke StrCatW, addr cDirW, $OfsCStrW("ObjMemTest_Enc")
  invoke CreateDirectoryW, addr cDirW, NULL
  invoke StrCopyW, addr cFileW, addr cDirW
  invoke StrCatW, addr cFileW, $OfsCStrW("\hash.txt")
  invoke GetTempPathA, MAX_PATH, addr cFileA
  invoke StrCatA, addr cFileA, $OfsCStrA("ObjMemTest_Enc\hash.txt")
  invoke CreateFileW, addr cFileW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL
  mov hFile, xax
  .if xax != INVALID_HANDLE_VALUE
    invoke WriteFile, hFile, $OfsCStrA("abc"), 3, addr dBytes, NULL
    invoke CloseHandle, hFile

    invoke MemZero, addr bHash, sizeof(bHash)
    CheckProc <invoke GetFileHashW, addr bHash, addr cFileW, GFH_MD5>, <GetFileHashW>
    TestAssert <eax == 0>, <GetFileHashW test 1>
    invoke MemComp, addr bHash, offset Enc_MD5_abc, 16
    TestAssert <eax == 0>, <GetFileHashW test 2>
    invoke MemZero, addr bHash, sizeof(bHash)
    CheckProc <invoke GetFileHashW, addr bHash, addr cFileW, GFH_SHA1>, <GetFileHashW>
    TestAssert <eax == 0>, <GetFileHashW test 3>
    invoke MemComp, addr bHash, offset Enc_SHA1_abc, 20
    TestAssert <eax == 0>, <GetFileHashW test 4>

    invoke MemZero, addr bHash, sizeof(bHash)
    CheckProc <invoke GetFileHashA, addr bHash, addr cFileA, GFH_MD5>, <GetFileHashA>
    TestAssert <eax == 0>, <GetFileHashA test 1>
    invoke MemComp, addr bHash, offset Enc_MD5_abc, 16
    TestAssert <eax == 0>, <GetFileHashA test 2>
    invoke MemZero, addr bHash, sizeof(bHash)
    CheckProc <invoke GetFileHashA, addr bHash, addr cFileA, GFH_SHA1>, <GetFileHashA>
    TestAssert <eax == 0>, <GetFileHashA test 3>
    invoke MemComp, addr bHash, offset Enc_SHA1_abc, 20
    TestAssert <eax == 0>, <GetFileHashA test 4>

    invoke DeleteFileW, addr cFileW
  .else
    TestFail "GetFileHash: cannot create the temp file"
  .endif

  ;Missing file => -1
  CheckProc <invoke GetFileHashW, addr bHash, addr cFileW, GFH_MD5>, <GetFileHashW>
  TestAssert <eax == -1>, <GetFileHashW test 5>
  CheckProc <invoke GetFileHashA, addr bHash, addr cFileA, GFH_MD5>, <GetFileHashA>
  TestAssert <eax == -1>, <GetFileHashA test 5>

  DbgLine

; ==================================================================================================
; CompressMem / DecompressMem  (Cabinet API round trips)
; ==================================================================================================
Enc_CompRoundTrip macro Alg:req, N1:req, N2:req
  CheckProc <invoke CompressMem, offset Enc_CompData, Enc_CompDataSize, Alg>, <CompressMem>
  mov pTemp2, xax
  mov dSize2, ecx
  mov dRes, FALSE
  .if xax && ecx
    mov dRes, TRUE
  .endif
  TestAssert <dRes == TRUE>, <CompressMem test N1>
  CheckProc <invoke DecompressMem, pTemp2, dSize2, Alg>, <DecompressMem>
  Enc_Check <DecompressMem test N2>, offset Enc_CompData, Enc_CompDataSize
  MemFree pTemp2
endm

  Enc_CompRoundTrip COMPRESS_ALGORITHM_MSZIP, 1, 1
  Enc_CompRoundTrip COMPRESS_ALGORITHM_XPRESS, 2, 2
  Enc_CompRoundTrip COMPRESS_ALGORITHM_XPRESS_HUFF, 3, 3
  Enc_CompRoundTrip COMPRESS_ALGORITHM_LZMS, 4, 4

  ;Compression must actually shrink this redundant data
  invoke CompressMem, offset Enc_CompData, Enc_CompDataSize, COMPRESS_ALGORITHM_XPRESS_HUFF
  mov pTemp2, xax
  mov dSize2, ecx
  TestAssert <dSize2 !< Enc_CompDataSize>, <CompressMem test 5>

  ;Wrong algorithm on decompression => NULL, 0
  CheckProc <invoke DecompressMem, pTemp2, dSize2, COMPRESS_ALGORITHM_MSZIP>, <DecompressMem>
  Enc_Check <DecompressMem test 5>, NULL, 0
  MemFree pTemp2

  ;Invalid algorithm and NULL input
  CheckProc <invoke CompressMem, offset Enc_CompData, Enc_CompDataSize, COMPRESS_ALGORITHM_INVALID>, <CompressMem>
  Enc_Check <CompressMem test 6>, NULL, 0
  CheckProc <invoke DecompressMem, NULL, 10, COMPRESS_ALGORITHM_MSZIP>, <DecompressMem>
  Enc_Check <DecompressMem test 6>, NULL, 0

  DbgLine

; ==================================================================================================
; CompressMemToFile / DecompressFromFile / DecompressFileInMem
; ==================================================================================================
  invoke StrCopyW, addr cFileW, addr cDirW
  invoke StrCatW, addr cFileW, $OfsCStrW("\comp.bin")
  invoke CreateFileW, addr cFileW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL
  mov hFile, xax
  .if xax != INVALID_HANDLE_VALUE
    CheckProc <invoke CompressMemToFile, offset Enc_CompData, Enc_CompDataSize, COMPRESS_ALGORITHM_XPRESS_HUFF, hFile>, <CompressMemToFile>
    TestAssert <eax == TRUE>, <CompressMemToFile test 1>
    invoke CloseHandle, hFile

    ;Read back with DecompressFromFile
    invoke CreateFileW, addr cFileW, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL
    mov hFile, xax
    CheckProc <invoke DecompressFromFile, hFile>, <DecompressFromFile>
    Enc_Check <DecompressFromFile test 1>, offset Enc_CompData, Enc_CompDataSize

    ;Load the whole file into memory for DecompressFileInMem
    invoke SetFilePointer, hFile, 0, NULL, FILE_BEGIN
    invoke GetFileSize, hFile, NULL
    mov dSize2, eax
    MemAlloc dSize2
    mov pTemp2, xax
    invoke ReadFile, hFile, pTemp2, dSize2, addr dBytes, NULL
    invoke CloseHandle, hFile
    invoke MemComp, pTemp2, $OfsCStrA("HUFF"), 4         ;Header signature
    TestAssert <eax == 0>, <CompressMemToFile test 2>

    CheckProc <invoke DecompressFileInMem, pTemp2, dSize2>, <DecompressFileInMem>
    Enc_Check <DecompressFileInMem test 1>, offset Enc_CompData, Enc_CompDataSize

    ;Corrupted signature => NULL, 0
    mov xax, pTemp2
    mov BYTE ptr [xax], 'X'
    CheckProc <invoke DecompressFileInMem, pTemp2, dSize2>, <DecompressFileInMem>
    Enc_Check <DecompressFileInMem test 2>, NULL, 0
    MemFree pTemp2

    invoke DeleteFileW, addr cFileW
  .else
    TestFail "CompressMemToFile: cannot create the temp file"
  .endif

  ;Edge tests: NULL buffer and a buffer containing only a header
  CheckProc <invoke DecompressFileInMem, NULL, 100>, <DecompressFileInMem>
  Enc_Check <DecompressFileInMem test 3>, NULL, 0
  CheckProc <invoke DecompressFileInMem, $OfsCStrA("HUFF"), 4>, <DecompressFileInMem>
  Enc_Check <DecompressFileInMem test 4>, NULL, 0

  invoke RemoveDirectoryW, addr cDirW                   ;Clean up the temp folder
  invoke GetFileAttributesW, addr cDirW
  TestAssert <eax == INVALID_FILE_ATTRIBUTES>, <Encode temp folder cleanup>

  DbgLine

; ==================================================================================================
; DecompressFileFromRes  (needs a compressed RCDATA resource)
; ==================================================================================================
  ;Negative test: a non-existing resource ID => NULL, 0
  invoke GetModuleHandleW, NULL
  mov pTemp2, xax
  CheckProc <invoke DecompressFileFromRes, pTemp2, 0F00Dh>, <DecompressFileFromRes>
  Enc_Check <DecompressFileFromRes test 1>, NULL, 0
  ; skipped: the positive path needs a compressed RCDATA resource in ObjMemTest.rc (not touched)
  TestSkip "DecompressFileFromRes: positive path skipped - needs a compressed RCDATA resource in the exe"

  DbgLine

  ret
TestEncodeFunctions endp
