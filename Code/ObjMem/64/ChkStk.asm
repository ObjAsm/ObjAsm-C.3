;*******************************************************************************
;
;       Copyright (c) Microsoft Corporation. All rights reserved.
;
; Purpose:
;       Provides support for automatic stack checking in C procedures
;       when stack checking is enabled.
;
; __chkstk - check stack upon procedure entry
;
; Purpose:
;       Provide stack checking on procedure entry. Method is to simply probe
;       each page of memory required for the stack in descending order. This
;       causes the necessary pages of memory to be allocated via the guard
;       page scheme, if possible. In the event of failure, the OS raises the
;       _XCPT_UNABLE_TO_GROW_STACK exception.
;
;       NOTE:  Currently, the (EAX < PAGESIZE) code path falls through
;       to the "lastpage" label of the (EAX >= PAGESIZE) code path.  This
;       is small; a minor speed optimization would be to special case
;       this up top.  This would avoid the painful save/restore of
;       ecx and would shorten the code path by 4-6 instructions.
;
; Entry:
;       EAX = size of local frame
;
; Exit:
;       ESP = new stackframe, if successful
;
; Uses:
;       EAX
;
; Exceptions:
;       _XCPT_GUARD_PAGE_VIOLATION - May be raised on a page probe. NEVER TRAP
;                                    THIS!!!! It is used by the OS to grow the
;                                    stack on demand.
;       _XCPT_UNABLE_TO_GROW_STACK - The stack cannot be grown. More precisely,
;                                    the attempt by the OS memory manager to
;                                    allocate another guard page in response
;                                    to a _XCPT_GUARD_PAGE_VIOLATION has
;                                    failed.
;
;*******************************************************************************

% include @Environ(OBJASM_PATH)\\Code\\OA_Setup64.inc
% include &ObjMemPath&ObjMemWin.cop

.code
align ALIGN_CODE
;x64 version: RAX = size of the local frame. Unlike the 32 bit version, RSP is not changed;
;the caller subtracts RAX from RSP itself. Only R10 and R11 are used, all other registers and
;the flags the caller relies on are preserved. Probes each page between the current stack
;limit (TEB.StackLimit = gs:[10h]) and the new TOS, from top to bottom.
option prologue:none
option epilogue:none
_chkstk proc c
  sub rsp, 16
  mov [rsp], r10
  mov [rsp + 8], r11
  xor r11, r11
  lea r10, [rsp + 16 + 8]               ;TOS before the call to __chkstk
  sub r10, rax                          ;New TOS
  cmovb r10, r11                        ;Wraparound => 0, raises a stack overflow
  mov r11, gs:[10h]                     ;Current stack limit
  cmp r10, r11
  jae @@Done                            ;New TOS is in a committed page
  and r10w, 0F000h                      ;Round down to the page boundary
@@Probe:
  lea r11, [r11 - PAGESIZE]
  mov byte ptr [r11], 0                 ;Touch the guard page
  cmp r10, r11
  jne @@Probe
@@Done:
  mov r10, [rsp]
  mov r11, [rsp + 8]
  add rsp, 16
  ret
_chkstk endp
option prologue:PrologueDef
option epilogue:EpilogueDef

end
