; ==================================================================================================
; Title:      MemBlockFree_X.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Notes:      Version C.1.0, January 2023
;               - Initial release.
;               - Bitness neutral code.
;             Version C.1.1, November 2026
;               - NULL is accepted (no operation).
;               - Split from MemBlock.inc.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  MemBlockFree
; Purpose:    Deallocate a MemBlock.
; Arguments:  Arg1: -> MemBlock.bPayload or NULL (no operation).
; Return:     Nothing.

.code
align ALIGN_CODE
ProcName proc pMemBlockPayload:POINTER
  _ProcName_ textequ <%ProcName>

  ?mov xcx, pMemBlockPayload
  test xcx, xcx
  jz @@Exit
  lea xax, [xcx - MEMBLOCK_HEADER_SIZE]
  .ifBitSet [xax].MemBlockHeader.wFlags, MBF_DYNAMIC
    movzx xcx, [xax].MemBlockHeader.wOffset
    sub xax, xcx                                        ;xax -> start of the heap allocation
    MemFree xax
  .else
    DbgWarning "MemBlockFree: MemBlock is not DYNAMIC"
  .endif
@@Exit:
  ret
ProcName endp
