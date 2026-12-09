; ==================================================================================================
; Title:      StringF.inc
; Author:     G. Friedrich
; Purpose:    Formatted string macros WriteF, WriteFN, $LengthF and $SizeF.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Macro:      WriteF / WriteFN / $LengthF / $SizeF
; Purpose:    Write a formated string to memory. If format includes format specifiers (subsequences
;             beginning with a trigger character), the additional arguments following format are
;             formatted & inserted in the resulting string replacing their respective specifiers.
;             Escape sequences are supported to overcome MASM limitations. Escape sequences begin
;             with a '\' character.
;             WriteF writes without any length limitation.
;             WriteFN writes at most the given number of characters, including the ZTC.
;             $LengthF and $SizeF only compute the number of characters / BYTEs WriteF would
;             write (see below).
; Arguments:  WriteF  DstReg, Format, Args
;             WriteFN DstReg, Length, Format, Args
;             DstReg: Non-volatile register pointing to the beginning of the output buffer.
;             Length: (WriteFN only) Buffer length in characters, counted from the position DstReg
;                   points to when the macro is called. It includes the ZTC.
;                   Constant (e.g. lengthof cBuffer), register or memory variable.
;             Format: Single or double Quoted format string. Only ANSI characters are allowed.
;                   format specifiers start with the "¦" character, followed by 2 characters
;                   specifying the type (and the decimal places for floating-point numbers) of the
;                   subsequent arguments.
;             Args: Additional arguments. Must be non-volatile registers, FPU registers, memory
;                   symbols or constants. String, GUID and IP arguments are pointers
;                   (non-volatile register or "addr Symbol").
; Return:     DstReg points to the ZTC, which helps appending other strings or calculate the number
;             of written bytes. A ZTC is always written.
;             WriteFN only: CF = 0 if everything was written, CF = 1 if the output was truncated.
;             Truncation happens at segment boundaries: a text and the following value that do not
;             fit together are both omitted. Strings (SA, SU, ST, CE, UE) are cut exactly.
; Notes:      - Format specifiers:
;                 SB signed BYTE as decimal
;                 SW signed WORD as decimal
;                 SD signed DWORD as decimal
;                 SQ signed QWORD as decimal
;                 SX signed DWORD/QWORD as decimal
;                 UB unsigned BYTE as decimal
;                 UW unsigned WORD as decimal
;                 UD unsigned DWORD as decimal
;                 UQ unsigned QWORD as decimal
;                 UX unsigned DWORD/QWORD as decimal
;                 Fn Floating Point with n decimals, regular notation. n ranges from 0 to F
;                 En Floating Point with n decimals, scientific notation. n ranges from 0 to F
;                 HB BYTE as hexadecimal
;                 HW WORD as hexadecimal
;                 HD DWORD as hexadecimal
;                 HQ QWORD as hexadecimal
;                 HX DWORD/QWORD as hexadecimal
;                 SA ANSI string
;                 SU WIDE string (Unicode)
;                 ST ANSI/WIDE string, according to the TARGET_STR_TYPE of the project
;                 GD GUID
;                 WE Windows API Error as description string
;                 CE COM Error as description string
;                 UE UEFI Error as description string
;                 MT Move to character position (counted from the beginning of this output)
;                 AT fill with spaces up to character position (counted from the beginning of this
;                    output)
;                 V4 IPv4 address in the format xxx.xxx.xxx.xxx, input must be in NBO
;                 V6 IPv6 address in the format xxxx:xxxx:... , input must be in NBO
;                 CA ANSI Character (BYTE register, BYTE memory or constant)
;                 CW WIDE Character (WORD register, WORD memory or constant)
;                 CT ANSI/WIDE Character, according to the TARGET_STR_TYPE of the project
;                 BI Build in a macro. Use <<<...>>> to define the included code. Arg1 -> dest. buffer
;                 BN Build in a macro that returns in eax the nr of bytes written, excluding the ZTC
;                 BZ Build in a macro that returns in eax the nr of bytes written, including the ZTC
;               Characters and strings are converted to the output type. WIDE characters > 0FFh
;               are written as "?" in ANSI output.
;               BI, BN and BZ may contain nested WriteF/WriteFN calls. WriteFN can not limit what
;               the included code writes; it detects an overrun afterwards, truncates at the limit
;               and sets CF.
;               The included code must be enclosed in triple brackets <<<...>>> when it contains
;               commas or a nested WriteF/WriteFN call, otherwise the arguments are split and the
;               assembler reports "Missing macro argument", e.g.
;                 WriteF xdi, "[¦BI]", <<<WriteF xdi, "¦UD", ecx>>>
;
;             - Escape sequences:
;                 n  Carriage Return and Line Feed
;                 r  Carriage Return
;                 l  Line Feed
;                 t  Horizontal Tab
;                 0  ZTC
;                 [  "<" character
;                 ]  ">" character
;                 :  "!" character
;                 {  "(" character
;                 }  ")" character
;                 ,  ";" character
;                 -  "'" character
;                 =  """ character
;                 ´  "'" character    (Legacy)
;                 `  """ character    (Legacy)
;                 \  "\" character
;
;             - Format specifiers and escape sequences are case sensitive.
;             - The escape sequences are the same as those of $Esc (Strings.inc).
;             - A "\" directly followed by a format specifier is emitted as a "\" character,
;               e.g. "Software\Classes\¦ST" (paths).
;             - BYTE/WORD specifiers (SB, SW, UB, UW, CA, CW) accept registers of any size; the
;               low BYTE/WORD is used. Lengths and positions (WriteFN, AT, MT) accept constants,
;               registers of any size and BYTE/WORD/DWORD/QWORD memory.
;             - The number of arguments must match the number of format specifiers.
;             - To use V4/V6 add the following lines in the asm file:
;                 % includelib &LibPath&Windows\Ntdll.lib
;                 % include &IncPath&Windows\ip2string.inc
;             - This file must be saved with Windows-1252 encoding ("¦" = A6h, "´" = B4h).
;             - WriteFT keeps its original signature (DstReg, Format, Args). WriteF and WriteFN
;               call it at the same macro depth, so <<...>> arguments need no extra brackets.
;             - pBegin (AT, MT) and pEnd (WriteFN) are static variables in the bss segment
;               (GetMemBSS). The current segment is not changed. The macros are not thread safe
;               when these features are used.
;
; Example:    WriteF xdi, "Memory at ¦HXh: ¦F3", xsi, REAL4 ptr [xsi]
;             WriteF xdi, "The value is: ¦BZ ¦SU", <<<invoke udword2dec, xdi, 15>>>, addr cUnit
;             WriteFN xdi, lengthof cBuffer, "Memory at ¦HXh: ¦F3", xsi, REAL4 ptr [xsi]
;             .if CARRY?
;               ;; Output truncated
;             .endif

??WF_TriggerChar    textequ   <¦>
??WF_Specs          textequ   <|SB|SW|SD|SQ|SX|UB|UW|UD|UQ|UX|HB|HW|HD|HQ|HX|SA|SU|ST|GD|WE|CE|UE|MT|AT|V4|V6|CA|CW|CT|BI|BN|BZ|>
??WF_Level = 0                                          ;;Nesting level
??WF_Length         textequ   <>                        ;;Set by WriteFNA/WriteFNW, consumed by WriteFT
??WF_LenReq = 0                                         ;;Set by $LengthFA/$LengthFW, consumed by WriteFT
??WF_FixedChars = 0                                     ;;Published: max. chars of all bounded parts
??WF_OpenSegments = 0                                   ;;Published: number of unbounded parts
??WF_SCRATCH_BYTES  equ   1024                          ;;$LengthF scratch buffer size
$$TARGET_STR_TYPE = TARGET_STR_TYPE                     ;;Project string type, also for direct WriteFT

??WF_FLT_MAX_CHARS  equ   40                            ;;Verify against St0ToStr's max. output
??WF_IPV4_MAX_CHARS equ   15
??WF_IPV6_MAX_CHARS equ   45
if @WordSize eq 8
  ??WF_SX_MAX_CHARS equ   20
  ??WF_UX_MAX_CHARS equ   20
else
  ??WF_SX_MAX_CHARS equ   11
  ??WF_UX_MAX_CHARS equ   10
endif

;; Set the character type symbols according to TARGET_STR_TYPE
$$WF_SetType macro
  if TARGET_STR_TYPE eq STR_TYPE_ANSI
    $$CHR       textequ <CHRA>
    $$DCHR      textequ <DCHRA>
    $$FillText  textequ <FillTextA>
    $$FillString textequ <FillStringA>
  else
    $$CHR       textequ <CHRW>
    $$DCHR      textequ <DCHRW>
    $$FillText  textequ <FillTextW>
    $$FillString textequ <FillStringW>
  endif
endm

;; Invoke the ANSI or WIDE variant of a procedure according to the current string type.
;; Func is the procedure name without the A/W suffix.
$$WF_Invoke macro Func:req, Args:vararg
  if TARGET_STR_TYPE eq STR_TYPE_ANSI
    ifnb <Args>
      invoke Func&A, Args
    else
      invoke Func&A
    endif
  else
    ifnb <Args>
      invoke Func&W, Args
    else
      invoke Func&W
    endif
  endif
endm

;; Jump to lTrunc if Chars characters don't fit in front of the ZTC position pEnd
$$WF_Need macro DstReg:req, pEnd:req, lTrunc:req, Chars:req
  lea xax, [DstReg + (Chars)*sizeof($$CHR)]
  cmp xax, pEnd
  ja lTrunc
endm

;; Write the pending text. If Cap is non zero, check first that the pending text and the
;; following MaxChars characters fit
$$WF_Begin macro DstReg:req, Cap:req, pEnd, lTrunc, MaxChars
  ??WF_FixedChars = ??WF_FixedChars + $$WF_TextLen     ;;Assembly-time maximum
  ifnb <MaxChars>
    ??WF_FixedChars = ??WF_FixedChars + (MaxChars)
  endif
  if $$WF_LenMode                                       ;;$LengthF: only count the text
    $$WF_Const = $$WF_Const + $$WF_TextLen
  else
    if Cap
      ifnb <MaxChars>
        $$WF_Need DstReg, pEnd, lTrunc, %($$WF_TextLen + (MaxChars))
      elseif $$WF_TextLen gt 0
        $$WF_Need DstReg, pEnd, lTrunc, %$$WF_TextLen
      endif
    endif
    if $$WF_TextLen gt 0
      $$FillText [DstReg], <%$$WF_Text>
      if ??StrLen ne 0
        add DstReg, ??StrLen*sizeof($$CHR)
      endif
    endif
  endif
  $$WF_Text textequ <>
  $$WF_TextLen = 0
endm

;; Advance after a conversion that returned in eax the number of BYTEs written, including the ZTC.
;; $LengthF: add the number of characters to the counter.
$$WF_AdvSize macro DstReg:req
  if $$WF_LenMode
    if sizeof($$CHR) eq 2
      shr eax, 1
    endif
    dec eax
    add DstReg, xax
  else
    lea DstReg, [DstReg + xax - sizeof($$CHR)]
  endif
endm

;; Advance by a fixed number of characters. $LengthF: add them to the assembly-time constant.
$$WF_AdvFix macro DstReg:req, Chars:req
  if $$WF_LenMode
    $$WF_Const = $$WF_Const + (Chars)
  else
    add DstReg, (Chars)*sizeof($$CHR)
  endif
endm

;; Advance after a conversion that returned in xax a pointer to the ZTC.
;; $LengthF: the conversion was done into the scratch buffer.
$$WF_AdvEnd macro DstReg:req
  if $$WF_LenMode
    lea xcx, ??WF_Scratch
    sub xax, xcx
    if sizeof($$CHR) eq 2
      shr xax, 1
    endif
    add DstReg, xax
  else
    mov DstReg, xax
  endif
endm

;; $LengthF: add the assembly-time constant to the counter register
$$WF_Flush macro DstReg:req
  if $$WF_Const ne 0
    add DstReg, $$WF_Const
    $$WF_Const = 0
  endif
endm

;; Write a single character (escape sequences)
$$WF_PutChr macro DstReg:req, Cap:req, pEnd, lTrunc, Value:req
  $$WF_Begin DstReg, Cap, pEnd, lTrunc, 1
  if $$WF_LenMode
    $$WF_Const = $$WF_Const + 1
  else
    mov $$CHR ptr [DstReg], Value
    add DstReg, sizeof($$CHR)
  endif
endm

;; Load a BYTE or WORD argument (Size = 1 or 2) into eax with sign (Signed = 1) or zero extension.
;; Registers of any size and constants are accepted; their low BYTE/WORD is used.
$$WF_LoadExt macro Arg:req, Size:req, Signed:req
  if (opattr(Arg)) and OAT_IMMEDIATE
    if Size eq 1                                        ;;Use the low BYTE/WORD, like for registers
      $$WF_Imm = (Arg) and 0FFh
      if Signed and ($$WF_Imm ge 80h)
        $$WF_Imm = $$WF_Imm - 100h
      endif
    else
      $$WF_Imm = (Arg) and 0FFFFh
      if Signed and ($$WF_Imm ge 8000h)
        $$WF_Imm = $$WF_Imm - 10000h
      endif
    endif
    mov eax, $$WF_Imm
  else
    if (opattr(Arg)) and OAT_REGISTER
      $$WF_Src textequ $SubReg(Arg, Size)
    else
      $$WF_Src textequ <Arg>
    endif
    if Signed
      movsx eax, $$WF_Src
    else
      movzx eax, $$WF_Src
    endif
  endif
endm

;; Load an unsigned DWORD argument (length, character position) into a 32 bit register.
;; Constants, registers of any size and BYTE/WORD/DWORD/QWORD memory are accepted.
$$WF_LoadU32 macro Reg32:req, Arg:req
  if (opattr(Arg)) and OAT_IMMEDIATE
    mov Reg32, Arg
  elseif (type(Arg) eq 1) or (type(Arg) eq 2)
    movzx Reg32, Arg
  elseif (opattr(Arg)) and OAT_REGISTER
    mov Reg32, $SubReg(Arg, 4)
  elseif type(Arg) eq 4
    mov Reg32, Arg
  else
    mov Reg32, DWORD ptr Arg                            ;;QWORD or untyped memory: low DWORD
  endif
endm

;; Write a character argument of size SrcSize (1 or 2), converting it to the output type
$$WF_PutArgChr macro DstReg:req, Arg:req, SrcSize:req
  local lStore
  $$WF_LoadExt Arg, SrcSize, 0
  if (sizeof($$CHR) eq 1) and (SrcSize ne 1)
    cmp eax, 0FFh
    jbe lStore
    mov eax, '?'
  endif
lStore:
  mov $$CHR ptr [DstReg], $ChrReg(eax)
  add DstReg, sizeof($$CHR)
endm

;; Load a pointer argument ("addr Symbol" or register/memory) into Reg
$$WF_LoadPtr macro Reg:req, Arg:req
  $$WF_IsAddr = 0
  if @SizeStr(<Arg>) gt 5
    ifidni @SubStr(<Arg>, 1, 5), <addr >
      $$WF_IsAddr = 1
    endif
  endif
  if $$WF_IsAddr
    lea Reg, @SubStr(<Arg>, 6)
  else
    mov Reg, Arg
  endif
endm

;; Copy a string with SrcSize (1 or 2) bytes per character into an output buffer of the other
;; character type, converting each character. ObjMem has no counted conversion functions.
;; If Bnd is non zero, jumps to lTrunc if the string does not fit.
$$WF_CnvCopy macro DstReg:req, Bnd:req, pEnd, lTrunc, Src:req, SrcSize:req
  local lLoop, lStore, lEnd
  $$WF_LoadPtr xdx, Src
lLoop:
  if SrcSize eq 1
    movzx eax, BYTE ptr [xdx]
  else
    movzx eax, WORD ptr [xdx]
  endif
  test eax, eax
  jz lEnd
  if Bnd
    cmp DstReg, pEnd
    jae lTrunc
  endif
  if (sizeof($$CHR) eq 1) and (SrcSize ne 1)
    cmp eax, 0FFh
    jbe lStore
    mov eax, '?'
  endif
lStore:
  mov $$CHR ptr [DstReg], $ChrReg(eax)
  add xdx, SrcSize
  add DstReg, sizeof($$CHR)
  jmp lLoop
lEnd:
  m2z $$CHR ptr [DstReg]                                ;;ZTC
endm

;; Copy a string of the output character type using ObjMem (StrECopy / StrCECopy).
;; Src is a pointer argument or, if GetFn (name without A/W suffix) is given, the argument of GetFn, which returns the
;; string pointer in xax (NULL = nothing to copy).
;; If Bnd is non zero, jumps to lTrunc if the string does not fit.
$$WF_StrCopy macro DstReg:req, Bnd:req, pEnd, lTrunc, Src:req, GetFn
  local lFits, lDone
  ifnb <GetFn>
    $$WF_Invoke GetFn, Src
    test xax, xax
    jz lDone
    mov xdx, xax
    $$WF_SrcPtr textequ <xdx>
  else
    $$WF_SrcPtr textequ <Src>
  endif
  if Bnd
    mov xax, pEnd                                       ;;Remaining chars, excluding the ZTC
    sub xax, DstReg
    if sizeof($$CHR) eq 2
      shr xax, 1
    endif
    $$WF_Invoke StrCECopy, DstReg, $$WF_SrcPtr, eax
    cmp xax, pEnd
    jb lFits
    ;; Buffer full: the output is truncated if the source has more characters
    ifnb <GetFn>
      $$WF_Invoke GetFn, Src
      mov xdx, xax
    else
      $$WF_LoadPtr xdx, Src
    endif
    mov xcx, pEnd
    sub xcx, DstReg                                     ;;Offset of the first character not copied
    mov DstReg, pEnd
    cmp $$CHR ptr [xdx + xcx], 0
    jne lTrunc
    jmp lDone
lFits:
  else
    $$WF_Invoke StrECopy, DstReg, $$WF_SrcPtr
  endif
  mov DstReg, xax
lDone:
endm

;; Remove trailing CR/LF characters. eax = number of characters written in front of DstReg
$$WF_TrimCrLf macro DstReg:req
  local lLoop, lCut, lDone
lLoop:
  test eax, eax
  jz lDone
  if sizeof($$CHR) eq 1
    movzx ecx, BYTE ptr [DstReg - 1]
  else
    movzx ecx, WORD ptr [DstReg - 2]
  endif
  cmp ecx, 13
  je lCut
  cmp ecx, 10
  jne lDone
lCut:
  sub DstReg, sizeof($$CHR)
  dec eax
  jmp lLoop
lDone:
endm

;; WriteFN: detect an overrun of included code (BI, BN, BZ)
$$WF_Check macro DstReg:req, Cap:req, pEnd, lTrunc
  local lOk
  if Cap
    cmp DstReg, pEnd
    jbe lOk
    mov DstReg, pEnd
    jmp lTrunc
lOk:
  endif
endm

;; Save/restore the state of the current level around included code (nested WriteF calls)
$$WF_Push macro
  @CatStr(<$$WF_SvAC>, %??WF_Level) = $$WF_ArgCount
  @CatStr(<$$WF_SvAT>, %??WF_Level) = $$WF_ArgTotal
  @CatStr(<$$WF_SvCC>, %??WF_Level) = $$WF_CharCount
  @CatStr(<$$WF_SvTT>, %??WF_Level) = TARGET_STR_TYPE
  @CatStr(<$$WF_SvLM>, %??WF_Level) = $$WF_LenMode
  @CatStr(<$$WF_SvKC>, %??WF_Level) = $$WF_Const
  @CatStr(<$$WF_SvFC>, %??WF_Level) = ??WF_FixedChars
  @CatStr(<$$WF_SvOS>, %??WF_Level) = ??WF_OpenSegments
endm

$$WF_Pop macro
  $$WF_ArgCount  = @CatStr(<$$WF_SvAC>, %??WF_Level)
  $$WF_ArgTotal  = @CatStr(<$$WF_SvAT>, %??WF_Level)
  $$WF_CharCount = @CatStr(<$$WF_SvCC>, %??WF_Level)
  TARGET_STR_TYPE = @CatStr(<$$WF_SvTT>, %??WF_Level)
  $$WF_LenMode   = @CatStr(<$$WF_SvLM>, %??WF_Level)
  $$WF_Const     = @CatStr(<$$WF_SvKC>, %??WF_Level)
  ??WF_FixedChars = @CatStr(<$$WF_SvFC>, %??WF_Level)
  ??WF_OpenSegments = @CatStr(<$$WF_SvOS>, %??WF_Level)
  $$WF_SetType
endm

;; Common implementation, original signature. The buffer length is taken from ??WF_Length
;; (set by WriteFNA/WriteFNW). If ??WF_Length is blank, the output is not limited (WriteF).
;; If ??WF_LenReq is set ($LengthFA/$LengthFW), nothing is written and DstReg is a memory variable
;; used as character counter ($LengthF, $SizeF).
WriteFT macro DstReg:req, Format:req, Args:vararg
  local pBegin, pEnd, lTrunc, lNoRoom, lDone, $$Bnd, $$Out

  ??WF_Level = ??WF_Level + 1

  ;; Consume the buffer length immediately, so that nested or direct calls are not affected
  if @SizeStr(%??WF_Length) eq 0
    $$Bnd = 0
  else
    $$Bnd = 1
    $$WF_Len textequ ??WF_Length
  endif
  ??WF_Length textequ <>

  ;; Consume the $LengthF request and reset the published values
  $$WF_LenMode = ??WF_LenReq
  ??WF_LenReq = 0
  ??WF_FixedChars = 0
  ??WF_OpenSegments = 0
  $$WF_Const = 0
  if $$WF_LenMode
    if $$Bnd
      @Err <$LengthF - a buffer length can not be used>
    endif
    ifndef ??WF_Scratch                                 ;;Shared conversion buffer
      ??WF_Scratch textequ GetMemBSS(??WF_SCRATCH_BYTES)
    endif
    $$Out textequ <addr ??WF_Scratch>                   ;;Conversions go to the scratch buffer
    mov DstReg, 0                                       ;;Character counter (memory)
  else
    $$Out textequ <DstReg>                              ;;Conversions go to the output
  endif

  ;; Scan for ¦AT or ¦MT. They require pBegin
  $$WF_Replace = 0
  $$WF_CharCount = 0
  $$WF_ReplType textequ <>
  $$WF_BeginRequired = 0
  forc $$WF_Character, <Format>
    if $$WF_BeginRequired eq 0
      $$WF_CharCount = $$WF_CharCount + 1
      if $$WF_CharCount eq 1                            ;;Ignore first character = "
      elseif $$WF_CharCount ne @SizeStr(Format)         ;;Ignore last character = "
        if $$WF_Replace
          if @SizeStr(%$$WF_ReplType) eq 0
            $$WF_ReplType CatStr <$$WF_Character>       ;;Get first char
          else
            $$WF_ReplType CatStr $$WF_ReplType, <$$WF_Character>   ;;Append second char
            ifidn $$WF_ReplType, <AT>
              $$WF_BeginRequired = 1
            elseifidn $$WF_ReplType, <MT>
              $$WF_BeginRequired = 1
            endif
            $$WF_ReplType textequ <>
            $$WF_Replace = 0
          endif
        else
          ifidn <&$$WF_Character>, ??WF_TriggerChar
            $$WF_Replace = 1
          endif
        endif
      endif
    endif
  endm

  ;; Static variables are reserved in the bss segment. The current segment is not changed.
  if $$WF_BeginRequired and ($$WF_LenMode eq 0)
    pBegin textequ GetMemBSS(@WordSize)
    mov pBegin, DstReg
  endif

  ;; WriteFN: compute pEnd = position of the last possible ZTC
  if $$Bnd
    pEnd textequ GetMemBSS(@WordSize)
    if (opattr($$WF_Len)) and OAT_IMMEDIATE
      if ($$WF_Len) le 0
        @Err <WriteFN - buffer length must be greater than 0>
      endif
      lea xax, [DstReg + (($$WF_Len) - 1)*sizeof($$CHR)]
    else
      $$WF_LoadU32 eax, %$$WF_Len
      test eax, eax
      jz lNoRoom                                        ;;No room for the ZTC: write nothing
      lea xax, [DstReg + xax*sizeof($$CHR) - sizeof($$CHR)]
    endif
    mov pEnd, xax
  endif

  ;; Store the arguments of this level
  $$WF_ArgTotal = 0
  ifnb <Args>
    for Arg, <Args>
      @CatStr(<$$WF_Arg>, %??WF_Level, <_>, %$$WF_ArgTotal) textequ <Arg>
      $$WF_ArgTotal = $$WF_ArgTotal + 1
    endm
  endif

  ;; Start doing the job
  $$WF_ArgCount = 0
  $$WF_Text textequ <>
  $$WF_TextLen = 0
  $$WF_Replace = 0                                      ;;Replace flag
  $$WF_Escape = 0                                       ;;Escape flag
  $$WF_CharCount = 0
  $$WF_ReplType textequ <>

  forc $$WF_Character, <Format>
    $$WF_CharCount = $$WF_CharCount + 1
    if $$WF_CharCount eq 1                              ;;Ignore first character = "
    elseif $$WF_CharCount ne @SizeStr(Format)           ;;Ignore last character = "
      if $$WF_Replace
        if @SizeStr(%$$WF_ReplType) eq 0
          $$WF_ReplType CatStr <$$WF_Character>         ;;Get first char
        else
          $$WF_ReplType CatStr $$WF_ReplType, <$$WF_Character>   ;;Append second char
          $$WF_Replace = 0                              ;;Reset replace flag

          ;;Classify the format specifier
          $$WF_IsFlt = 0
          $$WF_Probe CatStr <|>, $$WF_ReplType, <|>
          if @InStr(1, %??WF_Specs, %$$WF_Probe) ne 0
            $$WF_Known = 1
          else
            $$WF_Known = 0
            $$WF_C1 SubStr $$WF_ReplType, 1, 1
            $$WF_C2 SubStr $$WF_ReplType, 2, 1
            ifidn $$WF_C1, <F>
              $$WF_IsFlt = 1
            elseifidn $$WF_C1, <E>
              $$WF_IsFlt = 1
            endif
            if $$WF_IsFlt
              if @InStr(1, <0123456789ABCDEF>, %$$WF_C2) ne 0
                $$WF_Known = 1
              else
                $$WF_IsFlt = 0
              endif
            endif
          endif

          ;;Fetch the argument of a known format specifier
          if $$WF_Known
            if $$WF_ArgCount ge $$WF_ArgTotal
              @Err <WriteF - too few arguments for the format string>
            else
              $$WF_CurArg textequ @CatStr(<$$WF_Arg>, %??WF_Level, <_>, %$$WF_ArgCount)
            endif
            $$WF_ArgCount = $$WF_ArgCount + 1

            ;;ST and CT refer to the string type of the project
            ifidn $$WF_ReplType, <ST>
              if $$TARGET_STR_TYPE eq STR_TYPE_ANSI
                $$WF_ReplType textequ <SA>
              else
                $$WF_ReplType textequ <SU>
              endif
            elseifidn $$WF_ReplType, <CT>
              if $$TARGET_STR_TYPE eq STR_TYPE_ANSI
                $$WF_ReplType textequ <CA>
              else
                $$WF_ReplType textequ <CW>
              endif
            endif
          endif

          if $$WF_Known eq 0                            ;;No matching format specifier found
            $$WF_Text CatStr $$WF_Text, ??WF_TriggerChar, $$WF_ReplType  ;;Emit it as text
            $$WF_TextLen = $$WF_TextLen + 3

          elseifidn $$WF_ReplType, <SB>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 4
            $$WF_LoadExt %$$WF_CurArg, 1, 1
            $$WF_Invoke sdword2dec, $$Out, eax
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <SW>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 6
            $$WF_LoadExt %$$WF_CurArg, 2, 1
            $$WF_Invoke sdword2dec, $$Out, eax
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <SD>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 11
            $$WF_Invoke sdword2dec, $$Out, $$WF_CurArg
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <SQ>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 20
            $$WF_Invoke sqword2dec, $$Out, $$WF_CurArg
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <SX>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, ??WF_SX_MAX_CHARS
            $$WF_Invoke sxword2dec, $$Out, $$WF_CurArg
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <UB>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 3
            $$WF_LoadExt %$$WF_CurArg, 1, 0
            $$WF_Invoke udword2dec, $$Out, eax
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <UW>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 5
            $$WF_LoadExt %$$WF_CurArg, 2, 0
            $$WF_Invoke udword2dec, $$Out, eax
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <UD>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 10
            $$WF_Invoke udword2dec, $$Out, $$WF_CurArg
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <UQ>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 20
            $$WF_Invoke uqword2dec, $$Out, $$WF_CurArg
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <UX>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, ??WF_UX_MAX_CHARS
            $$WF_Invoke uxword2dec, $$Out, $$WF_CurArg
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <HB>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, <BYTE2HEX_MAX_CHARS - 1>
            if $$WF_LenMode eq 0
              $$WF_Invoke byte2hex, DstReg, $$WF_CurArg
            endif
            $$WF_AdvFix DstReg, BYTE2HEX_MAX_CHARS - 1

          elseifidn $$WF_ReplType, <HW>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, <WORD2HEX_MAX_CHARS - 1>
            if $$WF_LenMode eq 0
              $$WF_Invoke word2hex, DstReg, $$WF_CurArg
            endif
            $$WF_AdvFix DstReg, WORD2HEX_MAX_CHARS - 1

          elseifidn $$WF_ReplType, <HD>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, <DWORD2HEX_MAX_CHARS - 1>
            if $$WF_LenMode eq 0
              $$WF_Invoke dword2hex, DstReg, $$WF_CurArg
            endif
            $$WF_AdvFix DstReg, DWORD2HEX_MAX_CHARS - 1

          elseifidn $$WF_ReplType, <HQ>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, <QWORD2HEX_MAX_CHARS - 1>
            if $$WF_LenMode eq 0
              $$WF_Invoke qword2hex, DstReg, $$WF_CurArg
            endif
            $$WF_AdvFix DstReg, QWORD2HEX_MAX_CHARS - 1

          elseifidn $$WF_ReplType, <HX>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, <2*@WordSize>
            if $$WF_LenMode eq 0
              $$WF_Invoke xword2hex, DstReg, $$WF_CurArg
            endif
            $$WF_AdvFix DstReg, 2*@WordSize

          elseif $$WF_IsFlt                             ;;Fn or En
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, ??WF_FLT_MAX_CHARS
            $$WF_Decimals CatStr <0>, $$WF_C2, <h>
            fld $$WF_CurArg
            ifidn $$WF_C1, <F>
              $$WF_Invoke St0ToStr, $$Out, 0, $$WF_Decimals, f_NOR
            else
              $$WF_Invoke St0ToStr, $$Out, 0, $$WF_Decimals, f_SCI
            endif
            fUnload
            $$WF_Invoke StrSize, $$Out
            $$WF_AdvSize DstReg

          elseifidn $$WF_ReplType, <SA>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            if $$WF_LenMode
              invoke StrLengthA, $$WF_CurArg
              add DstReg, xax
            elseif sizeof($$CHR) eq 1
              $$WF_StrCopy DstReg, $$Bnd, pEnd, lTrunc, %$$WF_CurArg
            else
              $$WF_CnvCopy DstReg, $$Bnd, pEnd, lTrunc, %$$WF_CurArg, 1
            endif

          elseifidn $$WF_ReplType, <SU>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            if $$WF_LenMode
              invoke StrLengthW, $$WF_CurArg
              add DstReg, xax
            elseif sizeof($$CHR) eq 2
              $$WF_StrCopy DstReg, $$Bnd, pEnd, lTrunc, %$$WF_CurArg
            else
              $$WF_CnvCopy DstReg, $$Bnd, pEnd, lTrunc, %$$WF_CurArg, 2
            endif

          elseifidn $$WF_ReplType, <CA>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 1
            if $$WF_LenMode
              $$WF_Const = $$WF_Const + 1
            else
              $$WF_PutArgChr DstReg, %$$WF_CurArg, 1
            endif

          elseifidn $$WF_ReplType, <CW>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 1
            if $$WF_LenMode
              $$WF_Const = $$WF_Const + 1
            else
              $$WF_PutArgChr DstReg, %$$WF_CurArg, 2
            endif

          elseifidn $$WF_ReplType, <GD>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, <GUID2STR_MAX_CHARS - 1>
            if $$WF_LenMode eq 0
              $$WF_Invoke GUID2Str, DstReg, $$WF_CurArg
            endif
            $$WF_AdvFix DstReg, GUID2STR_MAX_CHARS - 1

          elseifidn $$WF_ReplType, <WE>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            if TARGET_PLATFORM ne PLATFORM_WINDOWS
              @Err <WriteF - format specifier not available on this platform>
            elseif $$WF_LenMode
              $$WF_Invoke FormatMessage, \
                     FORMAT_MESSAGE_FROM_SYSTEM or FORMAT_MESSAGE_IGNORE_INSERTS, \
                     0, $$WF_CurArg, 0, $$Out, ??WF_SCRATCH_BYTES/sizeof($$CHR), 0
              .if eax != 0
                lea xdx, ??WF_Scratch
                lea xdx, [xdx + xax*sizeof($$CHR)]
                $$WF_TrimCrLf xdx
                add DstReg, xax
              .endif
            else
              if $$Bnd
                mov xax, pEnd                           ;;Remaining chars, including the ZTC
                sub xax, DstReg
                if sizeof($$CHR) eq 2
                  shr xax, 1
                endif
                inc eax
              else
                mov eax, 256
              endif
              $$WF_Invoke FormatMessage, \
                     FORMAT_MESSAGE_FROM_SYSTEM or FORMAT_MESSAGE_IGNORE_INSERTS, \
                     0, $$WF_CurArg, 0, DstReg, eax, 0
              .if eax != 0
                lea DstReg, [DstReg + xax*sizeof($$CHR)]
                $$WF_TrimCrLf DstReg
              if $$Bnd
              .else
                invoke GetLastError
                cmp eax, ERROR_INSUFFICIENT_BUFFER      ;;Message does not fit
                je lTrunc
              endif
              .endif
            endif

          elseifidn $$WF_ReplType, <CE>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            if TARGET_PLATFORM ne PLATFORM_WINDOWS
              @Err <WriteF - format specifier not available on this platform>
            elseif $$WF_LenMode
              $$WF_Invoke ComGetErrStr, $$WF_CurArg
              .if xax != NULL
                $$WF_Invoke StrLength, xax
                add DstReg, xax
              .endif
            else
              $$WF_StrCopy DstReg, $$Bnd, pEnd, lTrunc, %$$WF_CurArg, ComGetErrStr
            endif

          elseifidn $$WF_ReplType, <UE>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            if TARGET_PLATFORM ne PLATFORM_UEFI
              @Err <WriteF - format specifier not available on this platform>
            elseif $$WF_LenMode
              $$WF_Invoke UefiGetErrStr, $$WF_CurArg
              .if xax != NULL
                $$WF_Invoke StrLength, xax
                add DstReg, xax
              .endif
            else
              $$WF_StrCopy DstReg, $$Bnd, pEnd, lTrunc, %$$WF_CurArg, UefiGetErrStr
            endif

          elseifidn $$WF_ReplType, <V4>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, ??WF_IPV4_MAX_CHARS
            $$WF_Invoke RtlIpv4AddressToString, $$WF_CurArg, $$Out
            $$WF_AdvEnd DstReg

          elseifidn $$WF_ReplType, <V6>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, ??WF_IPV6_MAX_CHARS
            $$WF_Invoke RtlIpv6AddressToString, $$WF_CurArg, $$Out
            $$WF_AdvEnd DstReg

          elseifidn $$WF_ReplType, <BI>
            if $$WF_LenMode
              @Err <$LengthF - ¦BI, ¦BN and ¦BZ are not supported>
            endif
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            $$WF_Push
            $$WF_CurArg                                 ;;Included code
            $$WF_Pop
            $$WF_Invoke StrEnd, DstReg
            mov DstReg, xax
            $$WF_Check DstReg, $$Bnd, pEnd, lTrunc

          elseifidn $$WF_ReplType, <BN>
            if $$WF_LenMode
              @Err <$LengthF - ¦BI, ¦BN and ¦BZ are not supported>
            endif
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            $$WF_Push
            $$WF_CurArg                                 ;;Included code
            $$WF_Pop
            add DstReg, xax
            $$WF_Check DstReg, $$Bnd, pEnd, lTrunc

          elseifidn $$WF_ReplType, <BZ>
            if $$WF_LenMode
              @Err <$LengthF - ¦BI, ¦BN and ¦BZ are not supported>
            endif
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            $$WF_Push
            $$WF_CurArg                                 ;;Included code
            $$WF_Pop
            $$WF_AdvSize DstReg
            $$WF_Check DstReg, $$Bnd, pEnd, lTrunc

          elseifidn $$WF_ReplType, <AT>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            if $$WF_LenMode                             ;;Counter = max(counter, position)
              $$WF_Flush DstReg
              $$WF_LoadU32 eax, %$$WF_CurArg
              .if xax > DstReg
                mov DstReg, xax
              .endif
            else
              $$WF_LoadU32 eax, %$$WF_CurArg
              mov xcx, DstReg
              sub xcx, pBegin
              if sizeof($$CHR) eq 2
                shr xcx, 1
              endif
              sub xax, xcx                              ;;xax = number of spaces
              if $$Bnd
                lea xcx, [DstReg + xax*sizeof($$CHR)]
                cmp xcx, pEnd
                ja lTrunc
              endif
              if sizeof($$CHR) eq 2
                .while SDWORD ptr eax > 1               ;;Fill with spaces
                  mov DCHRW ptr [DstReg], SPC shl 16 + SPC
                  add DstReg, sizeof(DCHRW)
                  sub eax, 2
                .endw
              else
                .while SDWORD ptr eax > 3               ;;Fill with spaces
                  mov QCHRA ptr [DstReg], "    "
                  add DstReg, sizeof(QCHRA)
                  sub eax, 4
                .endw
                .if SDWORD ptr eax > 1
                  mov DCHRA ptr [DstReg], "  "
                  add DstReg, sizeof(DCHRA)
                  sub eax, 2
                  cmp eax, 1
                .endif
              endif
              .if ZERO?
                mov $$CHR ptr [DstReg], SPC
                add DstReg, sizeof($$CHR)
              .endif
            endif

          elseifidn $$WF_ReplType, <MT>
            $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc
            ??WF_OpenSegments = ??WF_OpenSegments + 1
            if $$WF_LenMode                             ;;Counter = position
              $$WF_Const = 0                            ;;Everything before is replaced
              $$WF_LoadU32 eax, %$$WF_CurArg
              mov DstReg, xax
            else
              $$WF_LoadU32 eax, %$$WF_CurArg
              mov xcx, DstReg
              sub xcx, pBegin
              if sizeof($$CHR) eq 2
                shr xcx, 1
              endif
              sub xax, xcx
              .if SDWORD ptr eax < 0                    ;;If negative, move pointer back
                mov DstReg, pBegin
                $$WF_LoadU32 ecx, %$$WF_CurArg
                if sizeof($$CHR) eq 2
                  shl xcx, 1
                endif
                add DstReg, xcx
                m2z $$CHR ptr [DstReg]                  ;;Set ZTC
              .else
                if $$Bnd
                  lea xcx, [DstReg + xax*sizeof($$CHR)]
                  cmp xcx, pEnd
                  ja lTrunc
                endif
                if sizeof($$CHR) eq 2
                  .while SDWORD ptr eax > 1             ;;Fill with spaces
                    mov DCHRW ptr [DstReg], SPC shl 16 + SPC
                    add DstReg, sizeof(DCHRW)
                    sub eax, 2
                  .endw
                else
                  .while SDWORD ptr eax > 3             ;;Fill with spaces
                    mov QCHRA ptr [DstReg], "    "
                    add DstReg, sizeof(QCHRA)
                    sub eax, 4
                  .endw
                  .if SDWORD ptr eax > 1
                    mov DCHRA ptr [DstReg], "  "
                    add DstReg, sizeof(DCHRA)
                    sub eax, 2
                    cmp eax, 1
                  .endif
                endif
                .if ZERO?
                  mov $$CHR ptr [DstReg], SPC
                  add DstReg, sizeof($$CHR)
                .endif
              .endif
            endif

          endif
          $$WF_ReplType textequ <>                      ;;Reset replace type
        endif

      elseif $$WF_Escape
        $$WF_Escape = 0                                 ;;Reset escape flag
        ifidn <&$$WF_Character>, ??WF_TriggerChar       ;;"\" followed by a format specifier
          $$WF_Text CatStr $$WF_Text, <\>               ;;Emit "\" and start the specifier
          $$WF_TextLen = $$WF_TextLen + 1
          $$WF_Replace = 1
        elseifidn <$$WF_Character>, <n>
          $$WF_Begin DstReg, $$Bnd, pEnd, lTrunc, 2
          if $$WF_LenMode
            $$WF_Const = $$WF_Const + 2
          else
            mov $$DCHR ptr [DstReg], 10 shl (8*sizeof($$CHR)) + 13
            add DstReg, 2*sizeof($$CHR)
          endif
        elseifidn <$$WF_Character>, <r>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 13
        elseifidn <$$WF_Character>, <l>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 10
        elseifidn <$$WF_Character>, <0>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 0
        elseifidn <$$WF_Character>, <t>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 9
        elseifidn <$$WF_Character>, <[>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 3Ch  ;;"<"
        elseifidn <$$WF_Character>, <]>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 3Eh  ;;">"
        elseifidn <$$WF_Character>, <:>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 21h  ;;"!"
        elseifidn <$$WF_Character>, <{>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 28h  ;;"("
        elseifidn <$$WF_Character>, <}>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 29h  ;;")"
        elseifidn <$$WF_Character>, <,>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 3Bh  ;;";"
        elseifidn <$$WF_Character>, <´>                 ;;Legacy
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 27h  ;;"'"
        elseifidn <$$WF_Character>, <->
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 27h  ;;"'"
        elseifidn <$$WF_Character>, <`>                 ;;Legacy
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 22h  ;;'"'
        elseifidn <$$WF_Character>, <=>
          $$WF_PutChr DstReg, $$Bnd, pEnd, lTrunc, 22h  ;;'"'
        elseifidn <$$WF_Character>, <\>
          $$WF_Text CatStr $$WF_Text, <\>
          $$WF_TextLen = $$WF_TextLen + 1
        else                                            ;;Unknown escape: emit it as text
          $$WF_Text CatStr $$WF_Text, <\>
          $$WF_Text CatStr $$WF_Text, <&$$WF_Character>
          $$WF_TextLen = $$WF_TextLen + 2
        endif

      else
        ifidn <&$$WF_Character>, ??WF_TriggerChar
          $$WF_Replace = 1                              ;;Set replace flag
        elseifidn <&$$WF_Character>, <\>
          $$WF_Escape = 1                               ;;Set escape flag
        else
          $$WF_Text CatStr $$WF_Text, <$$WF_Character>
          $$WF_TextLen = $$WF_TextLen + 1
        endif
      endif
    endif
  endm

  if $$WF_Replace
    @Err <WriteF - incomplete format specifier at the end of the format string>
  endif
  if $$WF_Escape
    @Err <WriteF - incomplete escape sequence at the end of the format string>
  endif
  if $$WF_ArgCount lt $$WF_ArgTotal
    @Err <WriteF - more arguments than format specifiers>
  endif

  if $$WF_LenMode
    ;; $LengthF: count the remaining text, return the number of characters in xax
    $$WF_Begin DstReg, 0
    $$WF_Flush DstReg
    mov xax, DstReg
  else
    ;; Write the remaining text and the ZTC (the ZTC position is already reserved by pEnd)
    ??WF_FixedChars = ??WF_FixedChars + $$WF_TextLen
    if $$Bnd and ($$WF_TextLen gt 0)
      $$WF_Need DstReg, pEnd, lTrunc, %$$WF_TextLen
    endif
    $$FillString [DstReg], <%$$WF_Text>
    if ??StrLen ne 0
      add DstReg, ??StrLen*sizeof($$CHR)
    endif
  endif
  $$WF_Text textequ <>                                  ;;Consumed. A nested call (BI, BN, BZ) must
  $$WF_TextLen = 0                                      ;;   not leave its tail to the outer level
  if $$Bnd
    clc
    jmp lDone
lTrunc:
    m2z $$CHR ptr [DstReg]
lNoRoom:
    stc
lDone:
  endif

  ??WF_Level = ??WF_Level - 1
endm

if TARGET_STR_TYPE eq STR_TYPE_ANSI
  WriteF  textequ <WriteFA>
  WriteFN textequ <WriteFNA>
  $LengthF textequ <$LengthFA>
  $SizeF   textequ <$SizeFA>
else
  WriteF  textequ <WriteFW>
  WriteFN textequ <WriteFNW>
  $LengthF textequ <$LengthFW>
  $SizeF   textequ <$SizeFW>
endif

;; Wrapper prologue/epilogue. They take no arguments, so the macro depth of WriteFT is the same
;; as in the original implementation (no extra <> needed for BI/BN/BZ code).
$$WF_Enter macro StrType:req, Length
  if ??WF_Level eq 0
    $$TARGET_STR_TYPE = TARGET_STR_TYPE                 ;;String type of the project
  endif
  TARGET_STR_TYPE = StrType
  $$WF_SetType
  ??WF_Length textequ <Length>                          ;;Blank = no length limitation
  ??WF_LenReq = 0
endm

$$WF_Leave macro
  TARGET_STR_TYPE = $$TARGET_STR_TYPE
endm

WriteFA macro DstReg:req, Format:req, Args:vararg
  $$WF_Enter STR_TYPE_ANSI
  WriteFT DstReg, Format, Args
  $$WF_Leave
endm

WriteFW macro DstReg:req, Format:req, Args:vararg
  $$WF_Enter STR_TYPE_WIDE
  WriteFT DstReg, Format, Args
  $$WF_Leave
endm

; --------------------------------------------------------------------------------------------------
; Macro:      WriteFN
; Purpose:    Like WriteF, but writes at most Length characters, including the ZTC.
; Arguments:  Arg1: Non-volatile register pointing to the output buffer.
;             Arg2: Buffer length in characters (e.g. lengthof cBuffer), register or memory.
;             Arg3: Format string (see WriteF).
;             Arg4-N: Additional arguments (see WriteF).
; Return:     Arg1 points to the ZTC. CF = 0: complete, CF = 1: output truncated.

WriteFNA macro DstReg:req, Length:req, Format:req, Args:vararg
  $$WF_Enter STR_TYPE_ANSI, <Length>
  WriteFT DstReg, Format, Args
  $$WF_Leave
endm

WriteFNW macro DstReg:req, Length:req, Format:req, Args:vararg
  $$WF_Enter STR_TYPE_WIDE, <Length>
  WriteFT DstReg, Format, Args
  $$WF_Leave
endm

; --------------------------------------------------------------------------------------------------
; Macro:      $LengthF / $SizeF
; Purpose:    Compute the number of characters ($LengthF) or BYTEs ($SizeF) WriteF would write for
;             the same format and arguments, without writing anything.
; Arguments:  Arg1: Format string (see WriteF).
;             Arg2-N: Additional arguments (see WriteF).
; Return:     xax = $LengthF: number of characters, excluding the final ZTC.
;                   $SizeF:   number of BYTEs, including the final ZTC.
;             A \0 escape counts as one character.
;             Assembly-time values, valid after the macro (also after WriteF and WriteFN):
;               ??WF_FixedChars   = Maximum number of characters of all bounded parts.
;               ??WF_OpenSegments = Number of unbounded parts (SA, SU, ST, WE, CE, UE, AT, MT,
;                                   BI, BN, BZ). If 0, ??WF_FixedChars is the maximum output length.
; Notes:      - Text, escape sequences, hexadecimal, GUID and character specifiers are summed up at
;               assembly time and added with a single instruction.
;             - Strings cost one StrLength call. Decimal, floating point, IP addresses and ¦WE are
;               converted into a static scratch buffer (??WF_SCRATCH_BYTES) and counted. ¦WE
;               messages longer than the scratch buffer count as 0.
;             - The counter is a static variable. Like the scratch buffer, it is not thread safe.
;             - ¦BI, ¦BN and ¦BZ are not supported (the included code writes to memory).
;             - The arguments are evaluated again by the following WriteF; they must not change.
; Example:    mov dLength, $LengthF("Name: ¦SU, Age: ¦UD", pName, dAge)
;             mov xbx, $SizeF("Name: ¦SU, Age: ¦UD", pName, dAge)    ;; BYTEs to allocate

$LengthFA macro Format:req, Args:vararg
  local lCounter
  lCounter textequ GetMemBSS(@WordSize)                 ;;Static character counter
  $$WF_Enter STR_TYPE_ANSI
  ??WF_LenReq = 1
  WriteFT lCounter, Format, Args
  $$WF_Leave
  exitm <xax>
endm

$LengthFW macro Format:req, Args:vararg
  local lCounter
  lCounter textequ GetMemBSS(@WordSize)                 ;;Static character counter
  $$WF_Enter STR_TYPE_WIDE
  ??WF_LenReq = 1
  WriteFT lCounter, Format, Args
  $$WF_Leave
  exitm <xax>
endm

$SizeFA macro Format:req, Args:vararg
  $$WF_Result textequ $LengthFA(Format, Args)
  inc xax                                               ;;+ ZTC
  exitm <xax>
endm

$SizeFW macro Format:req, Args:vararg
  $$WF_Result textequ $LengthFW(Format, Args)
  lea xax, [xax*2 + 2]                                  ;;(characters + ZTC) * sizeof(CHRW)
  exitm <xax>
endm
