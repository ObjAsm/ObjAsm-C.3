; ==================================================================================================
; Title:      ParseCmdLineArgs_X.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Notes:      Version C.1.0, July 2024
;               - Initial release.
;               - Bitness neutral code.
;             Version C.1.1, December 2026
;               - 64-bit: stack aligned for the memory allocation call.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  ParseCmdLineArgs
; Purpose:    Parse a WIDE command line string and return an array of PSTRINGW to the arguments,
;             along with a count of these arguments. Delimiters are white chars and CRLF.
; Arguments:  Arg1: -> Input WIDE string.
; Return:     xax -> List of PSTRINGWs. If the memory allocation for the list failed, xax is NULL.
;             ecx = Argument count.
; Note:       1. Memory allocated to hold the PSTRINGWs must be freed using MemFree.
;             2. The PSTRINGW list is always terminated with a NULL POINTER. 
;             3. Quoted arguments are retuned without quotation marks.
;             4. The input string is modified with ZTCs at the end of each argument.

.code
align ALIGN_CODE
ParseCmdLineArgs proc uses xbx xsi, pCmdLineStrW:PSTRINGW
  mov xsi, pCmdLineStrW
  xor ebx, ebx                                          ;Argument Counter
  lea xdx, @@1                                          ;Statemachine first step

  .while TRUE
    mov cx, CHRW ptr [xsi]                              ;Read WIDE character
    .break .if cx == 0                                  ;ZTC?
    jmp xdx

  @@1:
    .if cx == SPC || cx == TAB || cx == LF || cx == CR  ;Start search
      add xsi, sizeof(CHRW)
      .continue
    .endif
    lea xdx, @@2
    .continue

  @@2:
    .if cx == '"'                                       ;Opening quote
      add xsi, sizeof(CHRW)                             ;Skip the quote
      lea xdx, @@4                                      ;Search the ending quote
    .else
      lea xdx, @@3
    .endif
    push xsi                                            ;Save start address on the stack
    inc ebx
    .continue

  @@3:
    .if cx == SPC || cx == TAB || cx == LF || cx == CR
      lea xdx, @@5
      .continue
    .endif
    add xsi, sizeof(CHRW)                               ;Goto next char
    .continue

  @@4:
    .if cx == '"'                                       ;Search closing quote
      lea xdx, @@5
      .continue
    .endif
    add xsi, sizeof(CHRW)                               ;Goto next char
    .continue

  @@5:
    mov CHRW ptr [xsi], 0                               ;Set ZTC
    add xsi, sizeof(CHRW)                               ;Goto next char
    lea xdx, @@1                                        ;Start again
    .continue

  .endw

  lea eax, [sizeof(POINTER)*ebx + sizeof(POINTER)]      ;Add room for the ending NULL pointer
  mov xsi, xsp                                          ;xsi = stack pointer; xsi is free here
  if TARGET_BITNESS eq 64
    and rsp, -16                                        ;An odd number of pushes misaligns it
    sub rsp, 20h
  endif
  MemAlloc eax                                          ;Allocate return buffer
  mov xsp, xsi
  mov ecx, ebx
  .if xax != NULL
    mov PSTRINGW ptr [xax + xcx*sizeof(PSTRINGW)], NULL
    test ecx, ecx
    .while !ZERO?
      pop PSTRINGW ptr [xax + xcx*sizeof(PSTRINGW) - sizeof(PSTRINGW)]
      dec ecx
    .endw
  .else
    shl xcx, $Log2(sizeof(POINTER))                     ;xcx = used stack space
    add xsp, xcx                                        ;Restore the stack
  .endif
  mov ecx, ebx                                          ;Return argument count in ecx
  ret
ParseCmdLineArgs endp
