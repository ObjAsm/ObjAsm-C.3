; ==================================================================================================
; Title:      MemBlockAlloc_X.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Notes:      Version C.1.0, January 2023
;               - Initial release.
;               - Bitness neutral code.
;             Version C.1.1, November 2026
;               - Allocation size rounded up, padding 0..ALIGNMENT-1, size limit.
;                 The free payload space is now really >= MEMBLOCK_PAYLOAD_GRANULARITY.
;               - Split from MemBlock.inc.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  MemBlockAlloc
; Purpose:    Allocate a MemBlock with a given payload size.
; Arguments:  Arg1: Minimum payload size in bytes (<= MEMBLOCK_MAX_PAYLOAD_SIZE).
; Return:     xax -> MemBlock.bPayload or NULL if allocation failed.
; Note:       The allocated memory size is a multiple of HEAP_ALLOC_GRANULARITY, the payload is
;             aligned to MEMBLOCK_PAYLOAD_ALIGNMENT and the free space in the payload is at least
;             MEMBLOCK_PAYLOAD_GRANULARITY bytes beyond the requested size.
;             wFlags = MBF_DYNAMIC or MBF_WRITABLE, dUsed = 0.

.code
align ALIGN_CODE
ProcName proc uses xbx dMinPayloadSize:DWORD
  _ProcName_ textequ <%ProcName>

  ?mov ecx, dMinPayloadSize
  cmp ecx, MEMBLOCK_MAX_PAYLOAD_SIZE
  ja @@Fail
  lea ebx, [ecx + MEMBLOCK_HEADER_SIZE + (MEMBLOCK_PAYLOAD_ALIGNMENT - 1) + \
            MEMBLOCK_PAYLOAD_GRANULARITY + (HEAP_ALLOC_GRANULARITY - 1)]
  and ebx, -HEAP_ALLOC_GRANULARITY                      ;Round up to the heap granularity
  MemAlloc xbx
  test xax, xax
  jz @@Exit
  lea xcx, [xax + MEMBLOCK_HEADER_SIZE + MEMBLOCK_PAYLOAD_ALIGNMENT - 1]
  and xcx, -MEMBLOCK_PAYLOAD_ALIGNMENT                  ;xcx -> aligned payload
  sub xcx, xax
  sub xcx, MEMBLOCK_HEADER_SIZE                         ;ecx = padding (0..ALIGNMENT-1)
  add xax, xcx                                          ;xax -> MemBlockHeader
  mov [xax].MemBlockHeader.wFlags, MBF_DYNAMIC or MBF_WRITABLE
  mov [xax].MemBlockHeader.wOffset, cx
  sub ebx, MEMBLOCK_HEADER_SIZE
  sub ebx, ecx
  mov [xax].MemBlockHeader.dSize, ebx
  mov [xax].MemBlockHeader.dUsed, 0
  add xax, MEMBLOCK_HEADER_SIZE                         ;xax -> payload
@@Exit:
  ret
@@Fail:
  xor eax, eax
  ret
ProcName endp
