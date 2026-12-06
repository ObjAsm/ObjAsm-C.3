; ==================================================================================================
; Title:      Test_Memory.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Memory.
; Version:    See ObjMemTest.asm
; ==================================================================================================


;MemBlock definitions (MemBlockHeader, MBF_xxx, MEMBLOCK_xxx)
ifndef MEMBLOCK_HEADER_SIZE
% include &MacPath&MemBlock.inc
endif

MemT_FLAGS equ (MBF_DYNAMIC or MBF_WRITABLE)            ;Flags set by MemBlockAlloc/MemBlockClone

.const
MemT_Text db "Hello Pepe Pepa", 0                       ;16 BYTEs including the ZTC

.code
TestMemoryFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local pBlk:POINTER                                    ;MemBlock payload #1
  local pBlk2:POINTER                                   ;MemBlock payload #2
  local dSize1:DWORD                                    ;Saved MemBlockHeader.dSize

  DbgText "Test group: Memory"
  DbgLine

; ==================================================================================================
; MemZero  (zeroes COUNT bytes starting at the given pointer)
; ==================================================================================================
  ;Positive test
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe Pepa")
  CheckProc <invoke MemZero, addr BufA, 10>, <MemZero>
  movzx eax, BYTE ptr [BufA]
  .if eax == 0
    TestPass "MemZero test 1: Pass"
  .else
    TestFail "MemZero test 1: FAIL"
  .endif
  movzx eax, BYTE ptr [BufA + 9]
  .if eax == 0
    TestPass "MemZero test 2: Pass"
  .else
    TestFail "MemZero test 2: FAIL"
  .endif

  ;Edge test: zero-length request is a no-op
  invoke StrCopyA, addr BufA, $OfsCStrA("Untouched")
  CheckProc <invoke MemZero, addr BufA, 0>, <MemZero>
  invoke StrCompA, addr BufA, $OfsCStrA("Untouched")
  .if eax == 0
    TestPass "MemZero test 3: Pass"
  .else
    TestFail "MemZero test 3: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; MemClone
; ==================================================================================================
  ;Positive test
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe Pepa")
  invoke MemZero, addr BufA2, BUF_CHARS
  CheckProc <invoke MemClone, addr BufA2, addr BufA, 10>, <MemClone>
  invoke StrCompA, addr BufA2, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "MemClone test 1: Pass"
  .else
    TestFail "MemClone test 1: FAIL"
  .endif

  ;Edge test: zero-length clone is a no-op
  invoke StrCopyA, addr BufA2, $OfsCStrA("Untouched")
  CheckProc <invoke MemClone, addr BufA2, addr BufA, 0>, <MemClone>
  invoke StrCompA, addr BufA2, $OfsCStrA("Untouched")
  .if eax == 0
    TestPass "MemClone test 2: Pass"
  .else
    TestFail "MemClone test 2: FAIL"
  .endif

  ;Edge test: single-byte clone
  invoke MemZero, addr BufA2, BUF_CHARS
  CheckProc <invoke MemClone, addr BufA2, addr BufA, 1>, <MemClone>
  movzx eax, BYTE ptr [BufA2]
  .if eax == 80
    TestPass "MemClone test 3: Pass"
  .else
    TestFail "MemClone test 3: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; MemComp
; ==================================================================================================
  ;Positive test: identical blocks
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe")
  invoke StrCopyA, addr BufA2, $OfsCStrA("Pepe")
  CheckProc <invoke MemComp, addr BufA, addr BufA2, 5>, <MemComp>
  .if eax == 0
    TestPass "MemComp test 1: Pass"
  .else
    TestFail "MemComp test 1: FAIL"
  .endif

  ;Negative test: differing blocks
  invoke StrCopyA, addr BufA2, $OfsCStrA("Pepa")
  CheckProc <invoke MemComp, addr BufA, addr BufA2, 5>, <MemComp>
  .if eax != 0
    TestPass "MemComp test 2: Pass"
  .else
    TestFail "MemComp test 2: FAIL"
  .endif

  ;Edge test: zero-length compare (trivially equal, even though the blocks differ)
  CheckProc <invoke MemComp, addr BufA, addr BufA2, 0>, <MemComp>
  .if eax == 0
    TestPass "MemComp test 3: Pass"
  .else
    TestFail "MemComp test 3: FAIL"
  .endif

  ;Edge test: blocks that differ only in the LAST byte of the compared range
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe")
  invoke StrCopyA, addr BufA2, $OfsCStrA("Pepf")
  CheckProc <invoke MemComp, addr BufA, addr BufA2, 4>, <MemComp>
  .if eax != 0
    TestPass "MemComp test 4: Pass"
  .else
    TestFail "MemComp test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; MemShift
; ==================================================================================================
  ;Positive test: non-overlapping move
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe Pepa")
  invoke MemZero, addr BufA2, BUF_CHARS
  CheckProc <invoke MemShift, addr BufA2, addr BufA, 10>, <MemShift>
  invoke StrCompA, addr BufA2, $OfsCStrA("Pepe Pepa")
  .if eax == 0
    TestPass "MemShift test 1: Pass"
  .else
    TestFail "MemShift test 1: FAIL"
  .endif

  ;Edge test: overlapping move within the SAME buffer, shifting left by 2
  invoke StrCopyA, addr BufA, $OfsCStrA("Hello Pepe Pepa")
  CheckProc <invoke MemShift, addr BufA, addr [BufA + 2], 14>, <MemShift>
  invoke StrCompA, addr BufA, $OfsCStrA("llo Pepe Pepa")
  .if eax == 0
    TestPass "MemShift test 2: Pass"
  .else
    TestFail "MemShift test 2: FAIL"
  .endif

  ;Edge test: overlapping move within the SAME buffer, shifting RIGHT by 2
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe Pepa")
  CheckProc <invoke MemShift, addr [BufA + 2], addr BufA, 10>, <MemShift>
  invoke StrCompA, addr BufA, $OfsCStrA("PePepe Pepa")
  .if eax == 0
    TestPass "MemShift test 3: Pass"
  .else
    TestFail "MemShift test 3: FAIL"
  .endif

  ;Edge test: zero-length shift is a no-op
  invoke StrCopyA, addr BufA, $OfsCStrA("Untouched")
  CheckProc <invoke MemShift, addr BufA, addr BufA, 0>, <MemShift>
  invoke StrCompA, addr BufA, $OfsCStrA("Untouched")
  .if eax == 0
    TestPass "MemShift test 4: Pass"
  .else
    TestFail "MemShift test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; MemSwap
; ==================================================================================================
  ;Positive test
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe")
  invoke StrCopyA, addr BufA2, $OfsCStrA("Pepa")
  CheckProc <invoke MemSwap, addr BufA, addr BufA2, 5>, <MemSwap>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepa")
  .if eax == 0
    TestPass "MemSwap test 1: Pass"
  .else
    TestFail "MemSwap test 1: FAIL"
  .endif
  invoke StrCompA, addr BufA2, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "MemSwap test 2: Pass"
  .else
    TestFail "MemSwap test 2: FAIL"
  .endif

  ;Edge test: zero-length swap is a no-op
  invoke StrCopyA, addr BufA, $OfsCStrA("Unchanged1")
  invoke StrCopyA, addr BufA2, $OfsCStrA("Unchanged2")
  CheckProc <invoke MemSwap, addr BufA, addr BufA2, 0>, <MemSwap>
  invoke StrCompA, addr BufA, $OfsCStrA("Unchanged1")
  .if eax == 0
    TestPass "MemSwap test 3: Pass"
  .else
    TestFail "MemSwap test 3: FAIL"
  .endif
  invoke StrCompA, addr BufA2, $OfsCStrA("Unchanged2")
  .if eax == 0
    TestPass "MemSwap test 4: Pass"
  .else
    TestFail "MemSwap test 4: FAIL"
  .endif

  ;Edge test: swapping a buffer with itself (aliasing) must not corrupt the contents
  invoke StrCopyA, addr BufA, $OfsCStrA("Pepe")
  CheckProc <invoke MemSwap, addr BufA, addr BufA, 5>, <MemSwap>
  invoke StrCompA, addr BufA, $OfsCStrA("Pepe")
  .if eax == 0
    TestPass "MemSwap test 5: Pass"
  .else
    TestFail "MemSwap test 5: FAIL"
  .endif

; ==================================================================================================
; MemFillB / MemFillW  (buffer must be pre-allocated by the caller)
; ==================================================================================================
  ;Positive test
  CheckProc <invoke MemFillB, addr BufA, 8, 'x'>, <MemFillB>
  mov BYTE ptr [BufA + 8], 0
  invoke StrCompA, addr BufA, $OfsCStrA("xxxxxxxx")
  .if eax == 0
    TestPass "MemFillB test 1: Pass"
  .else
    TestFail "MemFillB test 1: FAIL"
  .endif

  CheckProc <invoke MemFillW, addr BufW, 8, 'x'>, <MemFillW>
  mov WORD ptr [BufW + 8*sizeof(WORD)], 0
  invoke StrCompW, addr BufW, $OfsCStrW("xxxxxxxx")
  .if eax == 0
    TestPass "MemFillW test 2: Pass"
  .else
    TestFail "MemFillW test 2: FAIL"
  .endif

  ;Edge test: zero count
  CheckProc <invoke MemFillB, addr BufA, 0, 'x'>, <MemFillB>
  mov BYTE ptr [BufA], 0
  invoke StrCompA, addr BufA, addr szEmpty
  .if eax == 0
    TestPass "MemFillB test 3: Pass"
  .else
    TestFail "MemFillB test 3: FAIL"
  .endif

  CheckProc <invoke MemFillW, addr BufW, 0, 'x'>, <MemFillW>
  mov WORD ptr [BufW], 0
  invoke StrCompW, addr BufW, addr szEmpty
  .if eax == 0
    TestPass "MemFillW test 4: Pass"
  .else
    TestFail "MemFillW test 4: FAIL"
  .endif

  DbgLine

; ==================================================================================================
; MemBlockAlloc / MemBlockFree  (payload pointer, header in front of it, see MemBlock.inc)
; ==================================================================================================
  ;Positive test: header fields, alignment and heap allocation size
  CheckProc <invoke MemBlockAlloc, 100>, <MemBlockAlloc>
  mov pBlk, xax
  TestAssert <pBlk !!= NULL>, <MemBlockAlloc test 1>
  .if pBlk != NULL
    mov xax, pBlk
    and eax, MEMBLOCK_PAYLOAD_ALIGNMENT - 1
    TestAssert <eax == 0>, <MemBlockAlloc test 2>   ;Payload aligned
    mov xax, pBlk
    movzx ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wFlags
    TestAssert <ecx == MemT_FLAGS>, <MemBlockAlloc test 3>
    mov xax, pBlk
    mov ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed
    TestAssert <ecx == 0>, <MemBlockAlloc test 4>
    mov xax, pBlk
    mov ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize
    mov dSize1, ecx
    TestAssert <dSize1 !>= 100 + MEMBLOCK_PAYLOAD_GRANULARITY>, <MemBlockAlloc test 5>
    mov xax, pBlk
    movzx ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wOffset
    TestAssert <ecx !< MEMBLOCK_PAYLOAD_ALIGNMENT>, <MemBlockAlloc test 6>
    ;The heap block starts at payload - header - wOffset and holds exactly wOffset+header+dSize
    mov xax, pBlk
    movzx ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wOffset
    sub xax, xcx
    sub xax, MEMBLOCK_HEADER_SIZE
    mov pTemp, xax
    invoke HeapSize, hProcessHeap, 0, pTemp
    mov xcx, pBlk
    movzx edx, [xcx - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wOffset
    add edx, [xcx - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize
    add edx, MEMBLOCK_HEADER_SIZE
    TestAssert <xax == xdx>, <MemBlockAlloc test 7>
    invoke HeapSize, hProcessHeap, 0, pTemp
    and eax, HEAP_ALLOC_GRANULARITY - 1
    TestAssert <eax == 0>, <MemBlockAlloc test 8>   ;Multiple of the heap granularity
    ;The whole payload must be writable
    invoke MemFillB, pBlk, dSize1, 0A5h
    CheckProc <invoke MemBlockFree, pBlk>, <MemBlockFree>
    invoke HeapValidate, hProcessHeap, 0, NULL
    TestAssert <eax !!= 0>, <MemBlockFree test 1>    ;Heap still consistent
  .endif

  ;Edge test: zero payload size still provides MEMBLOCK_PAYLOAD_GRANULARITY free bytes
  CheckProc <invoke MemBlockAlloc, 0>, <MemBlockAlloc>
  mov pBlk, xax
  TestAssert <pBlk !!= NULL>, <MemBlockAlloc test 9>
  .if pBlk != NULL
    mov xax, pBlk
    mov ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize
    TestAssert <ecx !>= MEMBLOCK_PAYLOAD_GRANULARITY>, <MemBlockAlloc test 10>
    CheckProc <invoke MemBlockFree, pBlk>, <MemBlockFree>
  .endif

  ;Edge test: odd payload sizes keep the alignment
  CheckProc <invoke MemBlockAlloc, 1>, <MemBlockAlloc>
  mov pBlk, xax
  CheckProc <invoke MemBlockAlloc, 33>, <MemBlockAlloc>
  mov pBlk2, xax
  mov xax, pBlk
  or xax, pBlk2
  and eax, MEMBLOCK_PAYLOAD_ALIGNMENT - 1
  TestAssert <(pBlk !!= NULL) && (pBlk2 !!= NULL) && (eax == 0)>, <MemBlockAlloc test 11>
  invoke MemBlockFree, pBlk
  invoke MemBlockFree, pBlk2

  ;Negative test: sizes above MEMBLOCK_MAX_PAYLOAD_SIZE are rejected
  CheckProc <invoke MemBlockAlloc, MEMBLOCK_MAX_PAYLOAD_SIZE + 1>, <MemBlockAlloc>
  TestAssert <xax == NULL>, <MemBlockAlloc test 12>
  CheckProc <invoke MemBlockAlloc, 0FFFFFFFFh>, <MemBlockAlloc>
  TestAssert <xax == NULL>, <MemBlockAlloc test 13>

  ;Edge test: MemBlockFree accepts NULL (no operation)
  CheckProc <invoke MemBlockFree, NULL>, <MemBlockFree>
  TestPass "MemBlockFree test 2: Pass"

  DbgLine

; ==================================================================================================
; MemBlockClone  (new MemBlock with the same usage and content, dynamic + writable)
; ==================================================================================================
  invoke MemBlockAlloc, 40
  mov pBlk, xax
  .if pBlk != NULL
    invoke MemClone, pBlk, offset MemT_Text, 16
    mov xax, pBlk
    mov [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed, 16
    mov [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wFlags, MemT_FLAGS or BIT08  ;App bit
    CheckProc <invoke MemBlockClone, pBlk>, <MemBlockClone>
    mov pBlk2, xax
    TestAssert <(pBlk2 !!= NULL)>, <MemBlockClone test 1>
    .if pBlk2 != NULL
      mov xax, pBlk2
      TestAssert <xax !!= pBlk>, <MemBlockClone test 2>
      mov xax, pBlk2
      and eax, MEMBLOCK_PAYLOAD_ALIGNMENT - 1
      TestAssert <eax == 0>, <MemBlockClone test 3>
      mov xax, pBlk2
      mov ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed
      TestAssert <ecx == 16>, <MemBlockClone test 4>
      mov xax, pBlk
      mov edx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize
      mov xax, pBlk2
      mov ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize
      TestAssert <ecx !>= edx>, <MemBlockClone test 5>
      mov xax, pBlk2
      movzx ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wFlags
      TestAssert <ecx == MemT_FLAGS>, <MemBlockClone test 6>  ;Documented: flags reset
      invoke MemComp, pBlk2, offset MemT_Text, 16
      TestAssert <eax == 0>, <MemBlockClone test 7>
      ;The clone is independent of the source
      mov xax, pBlk
      mov BYTE ptr [xax], 'X'
      mov xax, pBlk2
      movzx ecx, BYTE ptr [xax]
      TestAssert <ecx == 'H'>, <MemBlockClone test 8>
      invoke MemBlockFree, pBlk2
    .endif

    ;Edge test: clone of an empty (dUsed = 0) MemBlock
    mov xax, pBlk
    mov [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed, 0
    CheckProc <invoke MemBlockClone, pBlk>, <MemBlockClone>
    mov pBlk2, xax
    TestAssert <pBlk2 !!= NULL>, <MemBlockClone test 9>
    .if pBlk2 != NULL
      mov xax, pBlk2
      mov ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed
      TestAssert <ecx == 0>, <MemBlockClone test 10>
      invoke MemBlockFree, pBlk2
    .endif
    invoke MemBlockFree, pBlk
    invoke HeapValidate, hProcessHeap, 0, NULL
    TestAssert <eax !!= 0>, <MemBlockClone test 11>
  .else
    TestFail "MemBlockClone: setup allocation failed"
  .endif

  DbgLine

; ==================================================================================================
; MemAlloc_UEFI / MemFree_UEFI / MemReAlloc_UEFI
; ==================================================================================================
  ; skipped: UEFI boot services variants, not callable on Windows
  TestSkip "MemAlloc_UEFI: skipped - UEFI only, not callable on Windows"
  TestSkip "MemFree_UEFI: skipped - UEFI only, not callable on Windows"
  TestSkip "MemReAlloc_UEFI: skipped - UEFI only, not callable on Windows"

  DbgLine

  ret
TestMemoryFunctions endp
