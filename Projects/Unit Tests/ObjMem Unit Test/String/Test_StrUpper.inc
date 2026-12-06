; ==================================================================================================
; Title:      Test_StrUpper.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - StrUpper, StrLower and StrSize/StrLength SIMD variants.
; Version:    See ObjMemTest_xxx.asm
; Notes:      Character and bitness neutral code.
; ==================================================================================================


STRU_PAGE_SIZE  equ 4096
STRU_MAX_LEN    equ 100                                 ;All string lengths from 0 to this value
STRU_MAX_OFS    equ 34                                  ;All offsets from 0 to this value - 1

ifndef PF_AVX_INSTRUCTIONS_AVAILABLE
  PF_AVX_INSTRUCTIONS_AVAILABLE  equ 39
endif
ifndef PF_AVX2_INSTRUCTIONS_AVAILABLE
  PF_AVX2_INSTRUCTIONS_AVAILABLE equ 40
endif

STRU_PROTO  typedef proto :POINTER                      ;StrUpper, StrSize and StrLength prototype
PSTRU_PROC  typedef ptr STRU_PROTO

.data?
align 16
StrU_Ref    BYTE STRU_PAGE_SIZE dup(?)                  ;Expected page content
StrU_Buf    BYTE 65536*2 dup(?)                         ;Buffer for the all characters test

.data
StrU_First  DWORD "a"                                   ;First character to convert: "a" = StrUpper,
                                                        ;"A" = StrLower
.code
; --------------------------------------------------------------------------------------------------
; Procedure:  StrU_Expected
; Purpose:    Reference implementation of the conversion selected by StrU_First.
; Arguments:  Arg1: Character.
; Return:     eax = Expected result.

StrU_Expected proc dChar:DWORD
  mov eax, dChar
  mov edx, eax
  sub edx, StrU_First
  .if edx < 26
    xor eax, 20h
  .endif
  ret
StrU_Expected endp

; --------------------------------------------------------------------------------------------------
; Procedure:  StrU_MakeChar
; Purpose:    Create a test character and its expected result.
; Arguments:  Arg1: Seed.
;             Arg2: Character size in BYTEs.
; Return:     eax = Character, ecx = expected result.

StrU_MakeChar proc dSeed:DWORD, dCharSize:DWORD
  local dChar:DWORD

  mov eax, dSeed
  xor edx, edx
  mov ecx, 28
  div ecx
  add edx, StrU_First
  lea eax, [edx - 1]                                    ;"`", "a".."z", "{" or "@", "A".."Z", "["
  mov dChar, eax
  mov eax, dSeed
  and eax, 3
  .if eax == 3                                          ;Every 4th character must not be changed
    .if dCharSize == sizeof(CHRA)
      or dChar, 80h
    .else
      or dChar, 100h
    .endif
  .endif
  invoke StrU_Expected, dChar
  mov ecx, eax
  mov eax, dChar
  ret
StrU_MakeChar endp

; --------------------------------------------------------------------------------------------------
; Procedure:  StrU_CheckUpper
; Purpose:    Check a StrUpper/StrLower variant with all combinations of length and offset. The string is
;             surrounded by convertible characters, which must not be changed.
; Arguments:  Arg1: -> Procedure.
;             Arg2: Character size in BYTEs.
;             Arg3: -> Page. The following page is not accessible.
;             Arg4: FALSE = the offset is relative to the page start, TRUE = to the page end.
; Return:     eax = Number of errors.

StrU_CheckUpper proc uses xbx xdi xsi pProc:PSTRU_PROC, dCharSize:DWORD, pPage:POINTER, dAtEnd:DWORD
  local dLen:DWORD, dOfs:DWORD, dErrors:DWORD, dStrOfs:DWORD

  mov dErrors, 0
  mov dLen, 0
  .while dLen <= STRU_MAX_LEN
    mov dOfs, 0
    .while dOfs < STRU_MAX_OFS
      ;Fill both pages
      mov eax, StrU_First
      mov xdi, pPage
      mov ecx, STRU_PAGE_SIZE
      rep stosb
      mov eax, StrU_First
      lea xdi, StrU_Ref
      mov ecx, STRU_PAGE_SIZE
      rep stosb

      ;Calculate the position of the string
      mov eax, dOfs
      .if dAtEnd != FALSE
        mov eax, dLen
        inc eax
        mul dCharSize
        add eax, dOfs
        neg eax
        add eax, STRU_PAGE_SIZE
      .endif
      mov dStrOfs, eax
      mov xdi, pPage
      add xdi, xax                                      ;xdi -> test string
      lea xsi, StrU_Ref
      add xsi, xax                                      ;xsi -> expected string

      ;Build both strings
      xor ebx, ebx
      .while ebx < dLen
        mov eax, dLen
        add eax, ebx
        add eax, dOfs
        invoke StrU_MakeChar, eax, dCharSize
        .if dCharSize == sizeof(CHRA)
          mov [xdi], al
          mov [xsi], cl
        .else
          mov [xdi], ax
          mov [xsi], cx
        .endif
        mov eax, dCharSize
        add xdi, xax
        add xsi, xax
        inc ebx
      .endw
      xor eax, eax
      .if dCharSize == sizeof(CHRA)
        mov [xdi], al
        mov [xsi], al
      .else
        mov [xdi], ax
        mov [xsi], ax
      .endif

      ;Call the procedure and check the return value and the content of the whole page
      mov ebx, dStrOfs
      add xbx, pPage
      invoke pProc, xbx
      .if xax != xbx
        inc dErrors
      .endif
      mov xsi, pPage
      lea xdi, StrU_Ref
      mov ecx, STRU_PAGE_SIZE
      repe cmpsb
      .if !ZERO?
        inc dErrors
      .endif
      inc dOfs
    .endw
    inc dLen
  .endw
  mov eax, dErrors
  ret
StrU_CheckUpper endp

; --------------------------------------------------------------------------------------------------
; Procedure:  StrU_CheckAllChars
; Purpose:    Convert a string that contains all existing characters.
; Arguments:  Arg1: -> Procedure.
;             Arg2: Character size in BYTEs.
; Return:     eax = Number of errors.

StrU_CheckAllChars proc uses xbx xdi xsi pProc:PSTRU_PROC, dCharSize:DWORD
  local dCount:DWORD, dResult:DWORD

  mov dCount, 256
  .if dCharSize == sizeof(CHRW)
    mov dCount, 65536
  .endif
  lea xdi, StrU_Buf
  mov ebx, 1
  .while ebx < dCount
    .if dCharSize == sizeof(CHRA)
      mov [xdi + xbx - 1], bl
    .else
      mov [xdi + 2*xbx - 2], bx
    .endif
    inc ebx
  .endw
  .if dCharSize == sizeof(CHRA)
    mov BYTE ptr [xdi + xbx - 1], 0
  .else
    mov WORD ptr [xdi + 2*xbx - 2], 0
  .endif

  invoke pProc, addr StrU_Buf

  xor esi, esi                                          ;esi = number of errors
  lea xdi, StrU_Buf
  mov ebx, 1
  .while ebx < dCount
    .if dCharSize == sizeof(CHRA)
      movzx eax, BYTE ptr [xdi + xbx - 1]
    .else
      movzx eax, WORD ptr [xdi + 2*xbx - 2]
    .endif
    mov dResult, eax
    invoke StrU_Expected, ebx
    .if eax != dResult
      inc esi
    .endif
    inc ebx
  .endw
  mov eax, esi
  ret
StrU_CheckAllChars endp

; --------------------------------------------------------------------------------------------------
; Procedure:  StrU_CheckSize
; Purpose:    Check a StrSize or StrLength variant. The string ends dOfs BYTEs before a page that is
;             not accessible and it is preceded by zero BYTEs.
; Arguments:  Arg1: -> Procedure.
;             Arg2: Character size in BYTEs.
;             Arg3: -> Page. The following page is not accessible.
;             Arg4: Offset increment. 2 = WIDE strings on even addresses only.
;             Arg5: TRUE = StrSize, FALSE = StrLength.
; Return:     eax = Number of errors.

StrU_CheckSize proc uses xbx xdi xsi pProc:PSTRU_PROC, dCharSize:DWORD, pPage:POINTER, \
                                     dOfsStep:DWORD, dIsSize:DWORD
  local dLen:DWORD, dOfs:DWORD, dErrors:DWORD

  mov dErrors, 0
  mov dLen, 0
  .while dLen <= STRU_MAX_LEN
    mov dOfs, 0
    .while dOfs < STRU_MAX_OFS
      xor eax, eax
      mov xdi, pPage
      mov ecx, STRU_PAGE_SIZE
      rep stosb
      mov eax, dLen
      inc eax
      mul dCharSize
      mov ebx, eax                                      ;ebx = size
      add eax, dOfs
      mov xdi, pPage
      add xdi, STRU_PAGE_SIZE
      sub xdi, xax                                      ;xdi -> string
      mov xsi, xdi
      xor ecx, ecx
      .while ecx < dLen
        .if dCharSize == sizeof(CHRA)
          lea eax, [ecx + 1]
          mov [xdi], al                                 ;01h, 02h, ...
          inc xdi
        .else
          mov eax, 0100h                                ;Either the low or the high BYTE is zero
          .if ecx & 1
            mov eax, 0001h
          .endif
          mov [xdi], ax
          add xdi, 2
        .endif
        inc ecx
      .endw
      invoke pProc, xsi
      mov ecx, ebx
      .if dIsSize == FALSE
        mov ecx, dLen
      .endif
      .if eax != ecx
        inc dErrors
      .endif
      mov eax, dOfsStep
      add dOfs, eax
    .endw
    inc dLen
  .endw
  mov eax, dErrors
  ret
StrU_CheckSize endp

; --------------------------------------------------------------------------------------------------
; Macro:      StrU_TestUpper / StrU_TestLower / StrU_TestSize
; Purpose:    Run all tests of a variant.

StrU_TestUpper macro ProcName:req, Type:req, pPage:req
  mov StrU_First, "a"
  invoke StrU_CheckUpper, offset ProcName, sizeof(CHR&Type), pPage, FALSE
  TestAssert <eax == 0>, <ProcName lengths and offsets at page start>
  invoke StrU_CheckUpper, offset ProcName, sizeof(CHR&Type), pPage, TRUE
  TestAssert <eax == 0>, <ProcName lengths and offsets at guard page>
  invoke StrU_CheckAllChars, offset ProcName, sizeof(CHR&Type)
  TestAssert <eax == 0>, <ProcName all characters>
  invoke StrCopy&Type, addr StrU_Buf, $OfsCStr&Type("The quick brown fox jumps over the lazy dog, 42 times")
  CheckProc <invoke ProcName, addr StrU_Buf>, <ProcName>
  invoke StrComp&Type, xax, $OfsCStr&Type("THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG, 42 TIMES")
  TestAssert <eax == 0>, <ProcName sentence>
endm

StrU_TestLower macro ProcName:req, Type:req, pPage:req
  mov StrU_First, "A"
  invoke StrU_CheckUpper, offset ProcName, sizeof(CHR&Type), pPage, FALSE
  TestAssert <eax == 0>, <ProcName lengths and offsets at page start>
  invoke StrU_CheckUpper, offset ProcName, sizeof(CHR&Type), pPage, TRUE
  TestAssert <eax == 0>, <ProcName lengths and offsets at guard page>
  invoke StrU_CheckAllChars, offset ProcName, sizeof(CHR&Type)
  TestAssert <eax == 0>, <ProcName all characters>
  invoke StrCopy&Type, addr StrU_Buf, $OfsCStr&Type("The QUICK Brown Fox JUMPS over the Lazy DOG, 42 Times")
  CheckProc <invoke ProcName, addr StrU_Buf>, <ProcName>
  invoke StrComp&Type, xax, $OfsCStr&Type("the quick brown fox jumps over the lazy dog, 42 times")
  TestAssert <eax == 0>, <ProcName sentence>
endm

StrU_TestSize macro Variant:req, Type:req, pPage:req, OfsStep:req
  invoke StrU_CheckSize, offset StrSize&Type&_&Variant, sizeof(CHR&Type), pPage, OfsStep, TRUE
  TestAssert <eax == 0>, <StrSize&Type&_&Variant lengths and offsets at guard page>
  invoke StrU_CheckSize, offset StrLength&Type&_&Variant, sizeof(CHR&Type), pPage, OfsStep, FALSE
  TestAssert <eax == 0>, <StrLength&Type&_&Variant lengths and offsets at guard page>
  CheckProc <invoke StrSize&Type&_&Variant, $OfsCStr&Type("The quick brown fox jumps")>, <StrSize&Type&_&Variant>
  TestAssert <eax == 26*sizeof(CHR&Type)>, <StrSize&Type&_&Variant sentence>
endm

; --------------------------------------------------------------------------------------------------
; Macro:      StrU_TestSelection
; Purpose:    Check that the base name selects the expected variant.

StrU_TestSelection macro BaseName:req, Expected:req
  % ifidn <BaseName>, <Expected>
    TestPass @CatStr(<!">, <Expected selected: Pass>, <!">)
  else
    TestFail @CatStr(<!">, <Expected selected: FAIL!!>, <!">)
  endif
endm

; --------------------------------------------------------------------------------------------------
; Procedure:  TestStrUpperFunctions
; Purpose:    Run all tests of this file.

TestStrUpperFunctions proc TEST_PROC_USES
  local pPage:POINTER, dOldProtect:DWORD, dHasAVX:DWORD, dHasAVX2:DWORD

  DbgLine2
  DbgText "StrUpper, StrLower, StrSize and StrLength"
  invoke VirtualAlloc, NULL, 2*STRU_PAGE_SIZE, MEM_COMMIT or MEM_RESERVE, PAGE_READWRITE
  mov pPage, xax
  mov xbx, xax
  add xbx, STRU_PAGE_SIZE
  invoke VirtualProtect, xbx, STRU_PAGE_SIZE, PAGE_NOACCESS, addr dOldProtect
  mov dHasAVX, $32($invoke(IsProcessorFeaturePresent, PF_AVX_INSTRUCTIONS_AVAILABLE))
  mov dHasAVX2, $32($invoke(IsProcessorFeaturePresent, PF_AVX2_INSTRUCTIONS_AVAILABLE))

  StrU_TestUpper StrUpperA_SCL, A, pPage
  StrU_TestUpper StrUpperW_SCL, W, pPage
  StrU_TestLower StrLowerA_SCL, A, pPage
  StrU_TestLower StrLowerW_SCL, W, pPage
  StrU_TestUpper StrUpperA_SSE2, A, pPage
  StrU_TestUpper StrUpperW_SSE2, W, pPage
  StrU_TestLower StrLowerA_SSE2, A, pPage
  StrU_TestLower StrLowerW_SSE2, W, pPage
  .if dHasAVX2 != FALSE
    StrU_TestUpper StrUpperA_AVX2, A, pPage
    StrU_TestUpper StrUpperW_AVX2, W, pPage
    StrU_TestLower StrLowerA_AVX2, A, pPage
    StrU_TestLower StrLowerW_AVX2, W, pPage
  .else
    TestSkip "StrUpper?_AVX2, StrLower?_AVX2: skipped - CPU without AVX2"
  .endif

  StrU_TestSize SSE2, A, pPage, 1
  StrU_TestSize SSE2, W, pPage, 1
  .if dHasAVX != FALSE
    StrU_TestSize AVX, A, pPage, 1
    StrU_TestSize AVX, W, pPage, 1
  .else
    TestSkip "StrSize?_AVX: skipped - CPU without AVX"
  .endif

  ;Variant selection in ObjMem.inc
  if TARGET_CPU_SIMD_FEATURES ge CPU_FEATURE_SIMD_AVX2
    StrU_TestSelection StrUpperA, StrUpperA_AVX2
    StrU_TestSelection StrUpperW, StrUpperW_AVX2
    StrU_TestSelection StrLowerA, StrLowerA_AVX2
    StrU_TestSelection StrLowerW, StrLowerW_AVX2
  elseif TARGET_CPU_SIMD_FEATURES ge CPU_FEATURE_SIMD_SSE2
    StrU_TestSelection StrUpperA, StrUpperA_SSE2
    StrU_TestSelection StrUpperW, StrUpperW_SSE2
    StrU_TestSelection StrLowerA, StrLowerA_SSE2
    StrU_TestSelection StrLowerW, StrLowerW_SSE2
  else
    StrU_TestSelection StrUpperA, StrUpperA_SCL
    StrU_TestSelection StrUpperW, StrUpperW_SCL
    StrU_TestSelection StrLowerA, StrLowerA_SCL
    StrU_TestSelection StrLowerW, StrLowerW_SCL
  endif

  ;Base name
  invoke StrCopy, addr StrU_Buf, $OfsCStr("Hello Pepe Pepa")
  CheckProc <invoke StrUpper, addr StrU_Buf>, <StrUpper>
  invoke StrComp, xax, $OfsCStr("HELLO PEPE PEPA")
  TestAssert <eax == 0>, <StrUpper base name>
  invoke StrCopy, addr StrU_Buf, $OfsCStr("Hello Pepe Pepa")
  CheckProc <invoke StrLower, addr StrU_Buf>, <StrLower>
  invoke StrComp, xax, $OfsCStr("hello pepe pepa")
  TestAssert <eax == 0>, <StrLower base name>

  invoke VirtualFree, pPage, 0, MEM_RELEASE
  ret
TestStrUpperFunctions endp
