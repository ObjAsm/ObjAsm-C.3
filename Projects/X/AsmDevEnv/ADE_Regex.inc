; ==================================================================================================
; Title:      ADE_Regex.inc
; Author:     G. Friedrich
; Version:    See ADE.asm
; Purpose:    ObjAsm Assembler Development Environment - regular expressions for Find/Replace.
; Notes:      - PCRE2 10.49, 16 bit library (PCRE2_1049SW.lib): the Editor lines are UTF-16.
;               Lines and patterns must be 2-byte aligned (heap and .data? buffers are).
;             - Options: PCRE2_UTF + PCRE2_UCP (Unicode \w, \d, \b and case folding),
;               PCRE2_MATCH_INVALID_UTF (unpaired surrogates in a line are no error),
;               PCRE2_CASELESS without "Match case", "\b(?:...)\b" around the pattern for
;               "Whole word". The pattern is JIT compiled when possible.
;             - A match never spans lines. Empty matches are skipped.
;             - The compiled pattern is cached (RxCompile). An invalid pattern is reported once.
;             - Replacement: $0..$9 or \0..\9 = captured groups of the match, $$ = "$",
;               \t = TAB, \\ = "\".
; ==================================================================================================


RX_GROUP_COUNT      equ   10                            ;$0..$9
RX_PATTERN_CHARS    equ   2048 + 16

.data
pRxCode             POINTER   NULL                      ;Compiled pattern (pcre2_compile_16)
pRxMatch            POINTER   NULL                      ;Match data (pcre2_match_data_create_16)
dRxOptions          DWORD     0                         ;Its compile options
dRxBadOptions       DWORD     0                         ;Options of the last invalid pattern
dRxMatchCount       DWORD     0                         ;Result of the last successful match

.data?
align 8
RxOVector           DWORD     2*RX_GROUP_COUNT dup(?)   ;Start/end pairs of the last match (in its line)
cRxPattern          CHR       RX_PATTERN_CHARS dup(?)   ;Pattern of pRxCode (with the word wrap)
cRxBadPattern       CHR       RX_PATTERN_CHARS dup(?)   ;Last invalid pattern
cRxWork             CHR       RX_PATTERN_CHARS dup(?)   ;Pattern being compiled
cRxRepl             CHR       4096 dup(?)               ;Expanded replacement (RxExpand)

.code

; --------------------------------------------------------------------------------------------------
; Procedure:  RxCompile
; Purpose:    Compile a search pattern with the options of the Find dialog (cached).
; Arguments:  Arg1: -> Pattern.
;             Arg2: Find options (FDO_xxx).
; Return:     xax -> Compiled pattern or NULL if invalid (the error is shown once).

RxCompile proc uses xbx pPattern:PSTRING, dFindOptions:DWORD
  local dOpts:DWORD, sdErrCode:SDWORD, xErrOfs:XWORD, cErr[256]:CHR, cOfs[16]:CHR

  ;Pattern: "Whole word" => \b(?:pattern)\b
  .ifBitSet dFindOptions, FDO_WHOLE_WORD
    invoke StrCopy, offset cRxWork, $OfsCStr("\b(?:")
    invoke StrCCat, offset cRxWork, pPattern, RX_PATTERN_CHARS - 8
    invoke StrCat, offset cRxWork, $OfsCStr(")\b")
  .else
    invoke StrCCopy, offset cRxWork, pPattern, RX_PATTERN_CHARS - 1
  .endif
  mov dOpts, PCRE2_UTF or PCRE2_UCP or PCRE2_MATCH_INVALID_UTF
  .ifBitClr dFindOptions, FDO_MATCH_CASE
    or dOpts, PCRE2_CASELESS
  .endif

  ;Same as the cached one?
  .if pRxCode != NULL
    mov eax, dOpts
    .if eax == dRxOptions
      invoke StrComp, offset cRxWork, offset cRxPattern
      .if eax == 0
        mov xax, pRxCode
        ret
      .endif
    .endif
  .endif
  ;Same as the last invalid one? => no new message
  mov eax, dOpts
  .if eax == dRxBadOptions
    invoke StrComp, offset cRxWork, offset cRxBadPattern
    .if eax == 0
      xor eax, eax
      ret
    .endif
  .endif

  .if pRxMatch == NULL
    invoke pcre2_match_data_create_16, RX_GROUP_COUNT, NULL
    .if xax == NULL
      ret                                               ;Out of memory
    .endif
    mov pRxMatch, xax
  .endif
  .if pRxCode != NULL
    invoke pcre2_code_free_16, pRxCode
    mov pRxCode, NULL
  .endif
  invoke pcre2_compile_16, offset cRxWork, PCRE2_ZERO_TERMINATED, dOpts, \
                           addr sdErrCode, addr xErrOfs, NULL
  .if xax != NULL
    mov pRxCode, xax
    invoke pcre2_jit_compile_16, xax, PCRE2_JIT_COMPLETE  ;Failure => interpreter is used
    m2m dRxOptions, dOpts, eax
    invoke StrCopy, offset cRxPattern, offset cRxWork
    mov xax, pRxCode
  .else
    m2m dRxBadOptions, dOpts, eax
    invoke StrCopy, offset cRxBadPattern, offset cRxWork
    invoke pcre2_get_error_message_16, sdErrCode, addr cErr, lengthof cErr
    .if SDWORD ptr eax < 0
      mov cErr, 0
    .endif
    mov xax, xErrOfs
    invoke wsprintf, addr cOfs, $OfsCStr("%u"), xax
    mov xbx, $ObjTmpl(Application).FindDlg.hWnd
    invoke AppMsgBoxF, xbx, MB_OK or MB_ICONERROR, MSG_REGEX_ERROR, addr cErr, addr cOfs, NULL
    xor eax, eax
  .endif
  ret
RxCompile endp

; --------------------------------------------------------------------------------------------------
; Procedure:  RxMatchAt
; Purpose:    Run one match and copy the offsets into RxOVector (unset groups = -1).
; Arguments:  Arg1: -> Compiled pattern.
;             Arg2: -> Line buffer.
;             Arg3: Subject length in chars.
;             Arg4: Start char index.
;             Arg5: Match options (0 or PCRE2_ANCHORED).
; Return:     eax = Number of groups set (> 0) or <= 0 if no match or error.

RxMatchAt proc uses xbx pCode:POINTER, pBuffer:PSTRING, dLength:DWORD, dStart:DWORD, dOptions:DWORD
  local xLength:XWORD, xStart:XWORD

  mov eax, dLength                                      ;Zero extended to PCRE2_SIZE
  mov xLength, xax
  mov eax, dStart
  mov xStart, xax
  invoke pcre2_match_16, pCode, pBuffer, xLength, xStart, dOptions, pRxMatch, NULL
  .if SDWORD ptr eax >= 0
    .if eax == 0 || eax > RX_GROUP_COUNT                ;More groups than the ovector holds
      mov eax, RX_GROUP_COUNT
    .endif
    mov dRxMatchCount, eax
    invoke pcre2_get_ovector_pointer_16, pRxMatch       ;PCRE2_SIZE pairs
    xor ecx, ecx
    lea xdx, RxOVector
    .while ecx < 2*RX_GROUP_COUNT
      mov xbx, [xax + sizeof(XWORD)*xcx]                ;PCRE2_UNSET = -1 => -1 as DWORD
      mov [xdx + sizeof(DWORD)*xcx], ebx
      inc ecx
    .endw
    mov eax, dRxMatchCount
  .else
    xor eax, eax                                        ;No match (or error)
  .endif
  ret
RxMatchAt endp

; --------------------------------------------------------------------------------------------------
; Procedure:  RxFindInLine
; Purpose:    Search a match inside [dFrom, dTo) of a line. RxOVector holds the found match.
; Arguments:  Arg1: -> Compiled pattern.
;             Arg2: -> Line buffer.
;             Arg3: First char index.
;             Arg4: End char index (the match must end before or at it).
;             Arg5: FALSE = first match, TRUE = last match (search upwards).
; Return:     eax = Char index of the match or -1, ecx = match length.

RxFindInLine proc uses xbx pCode:POINTER, pBuffer:PSTRING, dFrom:DWORD, dTo:DWORD, dLast:DWORD
  local dOfs:DWORD, dBest:DWORD, dBestLen:DWORD

  mov dBest, -1
  mov dBestLen, 0
  m2m dOfs, dFrom, eax
  .while TRUE
    mov eax, dOfs
    .break .if eax > dTo
    invoke RxMatchAt, pCode, pBuffer, dTo, dOfs, 0
    .break .if SDWORD ptr eax <= 0                      ;No (further) match or error
    mov eax, RxOVector[0]                               ;Start
    mov ecx, RxOVector[sizeof(DWORD)]                   ;End
    .if ecx == eax                                      ;Empty match => one char later
      inc eax
      mov dOfs, eax
      .continue
    .endif
    mov dBest, eax
    sub ecx, eax
    mov dBestLen, ecx
    .break .if dLast == FALSE
    mov eax, dBest
    inc eax                                             ;A later start?
    mov dOfs, eax
  .endw
  .if dBest != -1 && dLast != FALSE
    ;RxOVector must hold the chosen match: run it again, anchored at its start
    invoke RxMatchAt, pCode, pBuffer, dTo, dBest, PCRE2_ANCHORED
  .endif
  mov eax, dBest
  mov ecx, dBestLen
  ret
RxFindInLine endp

; --------------------------------------------------------------------------------------------------
; Procedure:  RxExpand
; Purpose:    Build the replacement text of the last match: $0..$9 or \0..\9 = groups, $$ = "$",
;             \t = TAB, \\ = "\".
; Arguments:  Arg1: -> Destination.
;             Arg2: Destination size in characters.
;             Arg3: -> Replacement template.
;             Arg4: -> Buffer of the line that contains the match.
; Return:     Nothing.

RxExpand proc uses xbx xdi xsi pDest:PSTRING, dChars:DWORD, pRepl:PSTRING, pLine:PSTRING
  local pEnd:POINTER, dGrpBeg:DWORD, dGrpEnd:DWORD

  mov xsi, pRepl
  mov xdi, pDest
  mov eax, dChars
  dec eax
  lea xax, [xdi + sizeof(CHR)*xax]
  mov pEnd, xax
  .while TRUE
    movzx eax, CHR ptr [xsi]
    .break .if eax == 0
    add xsi, sizeof(CHR)
    .if eax == "$" || eax == "\"
      movzx ecx, CHR ptr [xsi]
      .if ecx >= "0" && ecx <= "9"
        add xsi, sizeof(CHR)
        sub ecx, "0"
        .continue .if ecx >= dRxMatchCount              ;Group not captured => nothing
        lea xbx, RxOVector
        mov edx, [xbx + 2*sizeof(DWORD)*xcx]
        mov dGrpBeg, edx
        mov edx, [xbx + 2*sizeof(DWORD)*xcx + sizeof(DWORD)]
        mov dGrpEnd, edx
        .continue .if SDWORD ptr dGrpBeg < 0
        mov xbx, pLine
        mov ecx, dGrpBeg
        .while ecx < dGrpEnd
          .break .if xdi >= pEnd
          mov ax, [xbx + sizeof(CHR)*xcx]
          mov CHR ptr [xdi], ax
          add xdi, sizeof(CHR)
          inc ecx
        .endw
        .continue
      .elseif eax == "$" && ecx == "$"
        add xsi, sizeof(CHR)                            ;"$$" => "$"
      .elseif eax == "\" && ecx == "t"
        add xsi, sizeof(CHR)
        mov eax, 9                                      ;TAB
      .elseif eax == "\" && ecx == "\"
        add xsi, sizeof(CHR)                            ;"\\" => "\"
      .endif
    .endif
    .break .if xdi >= pEnd
    mov CHR ptr [xdi], $SubReg(xax, sizeof(CHR))
    add xdi, sizeof(CHR)
  .endw
  mov CHR ptr [xdi], 0
  ret
RxExpand endp
