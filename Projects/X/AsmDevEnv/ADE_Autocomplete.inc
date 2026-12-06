; ==================================================================================================
; Title:      ADE_Autocomplete.inc
; Author:     G. Friedrich
; Version:    See ADE.asm
; Purpose:    ObjAsm Assembler Development Environment - code completion (autocomplete rules).
; Notes:      - The rules are read from the "[xxx Autocomplete Rules]" section of the configuration
;               file (EditorResources.ConfigLoad):
;                 ACRn = trigger sequence, before sequence, after sequence
;             - Trigger sequence: a keyword, optionally preceded by {C} (copy the word in front of
;               the keyword, e.g. a procedure name) or {X} (a word must be in front of the keyword,
;               but it is not used).
;             - The rule is applied when <SPACE> is typed directly after the trigger sequence, the
;               trigger sequence is the only content of the line (besides the indentation) and
;               nothing but blanks follows the caret. The keyword is compared case-insensitive.
;             - The before sequence is inserted at the caret (the caret moves behind it), the after
;               sequence behind it (the caret stays). Sequence codes in braces:
;                 {I} = indentation of the trigger line (at the beginning of a new line only)
;                 {N} = line break
;                 {T} = TAB (2 blanks, as the <TAB> key)
;                 {P} = paste the word copied with {C}
;               Other characters are inserted as they are.
;             - The completion is an own Undo group: Undo removes it and keeps the typed text.
; ==================================================================================================


ACR_WORD_NONE       equ   0                             ;Trigger: keyword only
ACR_WORD_COPY       equ   1                             ;Trigger: {C} word + keyword
ACR_WORD_SKIP       equ   2                             ;Trigger: {X} word + keyword
ACR_TAB_SIZE        equ   2                             ;Blanks inserted for {T}

AUTOCOMPLETERULE struct
  dWordMode         DWORD     ?                         ;ACR_WORD_xxx
  dTrigLen          DWORD     ?                         ;Keyword length in characters
  pTrigger          PSTRING   ?                         ;-> Keyword
  pBefore           PSTRING   ?                         ;-> Before sequence
  pAfter            PSTRING   ?                         ;-> After sequence
AUTOCOMPLETERULE ends                                   ;The strings follow the structure
PAUTOCOMPLETERULE typedef ptr AUTOCOMPLETERULE

.code

; --------------------------------------------------------------------------------------------------
; Procedure:  AcTrim
; Purpose:    Remove leading and trailing blanks of a string in place.
; Arguments:  Arg1: -> String.
; Return:     xax -> First non blank character.

AcTrim proc pString:PSTRING
  mov xax, pString
  .while TRUE
    movzx ecx, CHR ptr [xax]
    .break .if !(ecx == SPC || ecx == TAB)
    add xax, sizeof(CHR)
  .endw
  mov xdx, xax
  .while CHR ptr [xdx] != 0
    add xdx, sizeof(CHR)
  .endw
  .while xdx > xax
    movzx ecx, CHR ptr [xdx - sizeof(CHR)]
    .break .if !(ecx == SPC || ecx == TAB)
    sub xdx, sizeof(CHR)
  .endw
  mov CHR ptr [xdx], 0
  ret
AcTrim endp

; --------------------------------------------------------------------------------------------------
; Procedure:  AcRuleNew
; Purpose:    Create an AUTOCOMPLETERULE from an ACRn line.
; Arguments:  Arg1: -> "trigger, before, after".
; Return:     xax -> AUTOCOMPLETERULE (MemAlloc, one block) or NULL if invalid.

AcRuleNew proc uses xbx xdi pText:PSTRING
  invoke StrLength, pText
  add eax, 4
  if sizeof(CHR) eq 2
    add eax, eax
  endif
  add eax, sizeof(AUTOCOMPLETERULE)
  MemAlloc eax
  .if xax == NULL
    ret
  .endif
  mov xbx, xax                                          ;xbx -> AUTOCOMPLETERULE
  lea xdi, [xbx + sizeof(AUTOCOMPLETERULE)]
  invoke StrCopy, xdi, pText

  ;Split at the first 2 commas (the after sequence may contain more)
  mov [xbx].AUTOCOMPLETERULE.pTrigger, xdi
  invoke StrLScan, xdi, ","
  .if xax == NULL
    MemFree xbx
    xor eax, eax
    ret
  .endif
  mov CHR ptr [xax], 0
  add xax, sizeof(CHR)
  mov [xbx].AUTOCOMPLETERULE.pBefore, xax
  mov xdi, xax
  invoke StrLScan, xdi, ","
  .if xax == NULL
    invoke StrLength, xdi                               ;No after sequence => empty string
    lea xax, [xdi + sizeof(CHR)*xax]
  .else
    mov CHR ptr [xax], 0
    add xax, sizeof(CHR)
  .endif
  mov [xbx].AUTOCOMPLETERULE.pAfter, xax

  invoke AcTrim, [xbx].AUTOCOMPLETERULE.pBefore
  mov [xbx].AUTOCOMPLETERULE.pBefore, xax
  invoke AcTrim, [xbx].AUTOCOMPLETERULE.pAfter
  mov [xbx].AUTOCOMPLETERULE.pAfter, xax

  ;Trigger: [{C}|{X}] keyword
  invoke AcTrim, [xbx].AUTOCOMPLETERULE.pTrigger
  mov [xbx].AUTOCOMPLETERULE.dWordMode, ACR_WORD_NONE
  .if CHR ptr [xax] == "{" && CHR ptr [xax + 2*sizeof(CHR)] == "}"
    movzx ecx, CHR ptr [xax + sizeof(CHR)]
    or ecx, 20h                                         ;Lower case
    .if ecx == "c"
      mov [xbx].AUTOCOMPLETERULE.dWordMode, ACR_WORD_COPY
    .elseif ecx == "x"
      mov [xbx].AUTOCOMPLETERULE.dWordMode, ACR_WORD_SKIP
    .endif
    add xax, 3*sizeof(CHR)
    mov xdi, xax
    invoke AcTrim, xdi
  .endif
  mov [xbx].AUTOCOMPLETERULE.pTrigger, xax
  mov xdi, xax
  invoke StrLength, xdi
  mov [xbx].AUTOCOMPLETERULE.dTrigLen, eax
  .if eax == 0
    MemFree xbx
    xor eax, eax
    ret
  .endif
  mov xax, xbx
  ret
AcRuleNew endp

; --------------------------------------------------------------------------------------------------
; Procedure:  AcExpand
; Purpose:    Expand a sequence into a buffer. Line breaks are written as LF.
; Arguments:  Arg1: -> Destination.
;             Arg2: -> Sequence.
;             Arg3: -> Indentation characters of the trigger line.
;             Arg4: Indentation length.
;             Arg5: -> Copied word.
;             Arg6: Word length.
; Return:     xax -> ZTC of the destination.

AcExpand proc uses xbx xdi xsi pDest:POINTER, pSeq:PSTRING, pIndent:POINTER, dIndentLen:DWORD, \
                                pWord:POINTER, dWordLen:DWORD
  local dLineStart:DWORD

  mov xdi, pDest
  mov xsi, pSeq
  mov dLineStart, FALSE                                 ;The caret is never at a line start
  .while TRUE
    movzx eax, CHR ptr [xsi]
    .break .if eax == 0
    add xsi, sizeof(CHR)
    .if eax == "{"
      ;Codes until "}"
      .while TRUE
        movzx eax, CHR ptr [xsi]
        .break .if eax == 0
        add xsi, sizeof(CHR)
        .break .if eax == "}"
        or eax, 20h                                     ;Lower case
        .if eax == "n"
          mov CHR ptr [xdi], LF
          add xdi, sizeof(CHR)
          mov dLineStart, TRUE
        .elseif eax == "i"
          .if dLineStart != FALSE
            mov xcx, pIndent
            mov edx, dIndentLen
            .while edx != 0
              movzx eax, CHR ptr [xcx]
              mov CHR ptr [xdi], $SubReg(xax, sizeof(CHR))
              add xcx, sizeof(CHR)
              add xdi, sizeof(CHR)
              dec edx
            .endw
          .endif
          mov dLineStart, FALSE
        .elseif eax == "t"
          mov ecx, ACR_TAB_SIZE
          .while ecx != 0
            mov CHR ptr [xdi], SPC
            add xdi, sizeof(CHR)
            dec ecx
          .endw
          mov dLineStart, FALSE
        .elseif eax == "p"
          mov xcx, pWord
          mov edx, dWordLen
          .while edx != 0
            movzx eax, CHR ptr [xcx]
            mov CHR ptr [xdi], $SubReg(xax, sizeof(CHR))
            add xcx, sizeof(CHR)
            add xdi, sizeof(CHR)
            dec edx
          .endw
          mov dLineStart, FALSE
        .endif
      .endw
    .else
      mov CHR ptr [xdi], $SubReg(xax, sizeof(CHR))
      add xdi, sizeof(CHR)
      mov dLineStart, FALSE
    .endif
  .endw
  mov CHR ptr [xdi], 0
  mov xax, xdi
  ret
AcExpand endp

; --------------------------------------------------------------------------------------------------
; Procedure:  AcInsertText
; Purpose:    Insert a text with LF line breaks into an Editor. The automatic indentation of the
;             line breaks is removed (the text carries its own).
; Arguments:  Arg1: -> Editor.
;             Arg2: -> Text.
;             Arg3: -> LOCATION: insertion point, returns the end of the inserted text.
;             Arg4: Action group.
; Return:     eax = TRUE if succeeded.

AcInsertText proc uses xbx xdi xsi pEditor:POINTER, pText:PSTRING, pLoc:PLOCATION, dActionGroup:DWORD
  local pEditorLine:POINTER, dCharIndex:DWORD, dLineIndex:DWORD, dCount:DWORD, dRun:DWORD

  mov xsi, pEditor
  mov xcx, pLoc
  m2m dCharIndex, [xcx].LOCATION.dCharIndex, eax
  m2m dLineIndex, [xcx].LOCATION.dLineIndex, eax
  mov eax, dLineIndex
  .if eax >= [xsi].$Obj(Editor).Lines.dCount
    xor eax, eax
    ret
  .endif
  OCall [xsi].$Obj(Editor).Lines::Collection.ItemAt, dLineIndex
  mov pEditorLine, xax

  mov xdi, pText
  xor ebx, ebx                                          ;ebx = run length
  .while TRUE
    movzx edx, CHR ptr [xdi + sizeof(CHR)*xbx]
    .if edx != 0 && edx != LF
      inc ebx
    .else
      mov dRun, ebx
      .if ebx != 0
        OCall pEditorLine::EditorLine.CharInsert, dCharIndex, dRun, xdi, dLineIndex, dActionGroup
        mov eax, dRun
        add dCharIndex, eax
      .endif
      movzx edx, CHR ptr [xdi + sizeof(CHR)*xbx]
      .break .if edx == 0
      ;Line break
      OCall pEditorLine::EditorLine.LineBreak, dCharIndex, dLineIndex, dActionGroup
      .break .if xax == NULL
      mov pEditorLine, xax
      inc dLineIndex
      mov dCount, ecx                                   ;ecx = inserted indentation
      .if ecx != 0
        OCall pEditorLine::EditorLine.CharDelete, 0, dCount, dLineIndex, dActionGroup
      .endif
      mov dCharIndex, 0
      mov eax, dRun
      lea xdi, [xdi + sizeof(CHR)*xax + sizeof(CHR)]    ;Behind the LF
      xor ebx, ebx
    .endif
  .endw

  mov xcx, pLoc
  m2m [xcx].LOCATION.dCharIndex, dCharIndex, eax
  m2m [xcx].LOCATION.dLineIndex, dLineIndex, eax
  mov eax, TRUE
  ret
AcInsertText endp

; --------------------------------------------------------------------------------------------------
; Procedure:  AcCompareKey
; Purpose:    Case-insensitive comparison of a character range with a keyword.
; Arguments:  Arg1: -> Characters.
;             Arg2: -> Keyword.
;             Arg3: Number of characters.
; Return:     eax = TRUE if equal.

AcCompareKey proc uses xbx xsi pChars:POINTER, pKey:POINTER, dCount:DWORD
  mov xcx, pChars
  mov xdx, pKey
  mov ebx, dCount
  .while ebx != 0
    movzx eax, CHR ptr [xcx]
    .if eax >= "A" && eax <= "Z"
      or eax, 20h
    .endif
    movzx esi, CHR ptr [xdx]
    .if esi >= "A" && esi <= "Z"
      or esi, 20h
    .endif
    .if eax != esi
      xor eax, eax
      ret
    .endif
    add xcx, sizeof(CHR)
    add xdx, sizeof(CHR)
    dec ebx
  .endw
  mov eax, TRUE
  ret
AcCompareKey endp

; --------------------------------------------------------------------------------------------------
; Procedure:  AcTry
; Purpose:    Apply an autocomplete rule after <SPACE> was typed. Called by EditorView.OnChar.
; Arguments:  Arg1: -> EditorView.
; Return:     eax = TRUE if a rule was applied.

AcTry proc uses xbx xdi xsi pView:POINTER
  local pEditor:POINTER, pText:POINTER, dLength:DWORD, dCaret:DWORD, dIndentLen:DWORD
  local dWordBeg:DWORD, dWordLen:DWORD, dKeyBeg:DWORD, dKeyLen:DWORD, dTokens:DWORD
  local pRules:POINTER, dIndex:DWORD, pRule:PAUTOCOMPLETERULE, dSize:DWORD, pBuffer:POINTER
  local pIndent:POINTER, pWord:POINTER, pAfter:POINTER, Loc:LOCATION, CaretLoc:LOCATION
  local dActionGroup:DWORD, pKeyText:POINTER, pTrig:PSTRING, pSeqBefore:PSTRING, pSeqAfter:PSTRING

  mov xsi, pView
  mov xbx, [xsi].$Obj(EditorView).pEditor
  mov pEditor, xbx
  .ifBitSet [xbx].$Obj(Editor).dFlags, EDF_BLOCK_MODE
    xor eax, eax
    ret
  .endif
  mov xax, [xsi].$Obj(EditorView).pResources
  .if xax == NULL
    ret
  .endif
  lea xcx, [xax].$Obj(EditorResources).AutocompleteRules
  mov pRules, xcx
  .if [xcx].$Obj(DataCollection).dCount == 0
    xor eax, eax
    ret
  .endif

  ;Line text: [indent] [word blanks] keyword SPC <caret> [blanks]
  mov eax, [xsi].$Obj(EditorView).CaretLocation.dLineIndex
  .if eax >= [xbx].$Obj(Editor).Lines.dCount
    xor eax, eax
    ret
  .endif
  OCall [xbx].$Obj(Editor).Lines::Collection.ItemAt, [xsi].$Obj(EditorView).CaretLocation.dLineIndex
  mov xdi, [xax].$Obj(EditorLine).pBuffer
  m2m dLength, [xax].$Obj(EditorLine).dLength, ecx
  mov pText, xdi
  mov eax, [xsi].$Obj(EditorView).CaretLocation.dCharIndex
  mov dCaret, eax
  .if xdi == NULL || eax < 2 || eax > dLength
    xor eax, eax
    ret
  .endif
  movzx ecx, CHR ptr [xdi + sizeof(CHR)*xax - sizeof(CHR)]
  .if ecx != SPC                                        ;The typed blank
    xor eax, eax
    ret
  .endif
  ;Only blanks after the caret
  mov edx, dCaret
  .while edx < dLength
    movzx ecx, CHR ptr [xdi + sizeof(CHR)*xdx]
    .if !(ecx == SPC || ecx == TAB)
      xor eax, eax
      ret
    .endif
    inc edx
  .endw
  ;Indentation
  dec dCaret                                            ;dCaret = end of the trigger text
  xor edx, edx
  .while edx < dCaret
    movzx ecx, CHR ptr [xdi + sizeof(CHR)*xdx]
    .break .if !(ecx == SPC || ecx == TAB)
    inc edx
  .endw
  mov dIndentLen, edx
  .if edx >= dCaret
    xor eax, eax
    ret
  .endif
  ;1st token
  mov dWordBeg, edx
  .while edx < dCaret
    movzx ecx, CHR ptr [xdi + sizeof(CHR)*xdx]
    .break .if ecx == SPC || ecx == TAB
    inc edx
  .endw
  mov eax, edx
  sub eax, dWordBeg
  mov dWordLen, eax
  .if edx == dCaret
    mov dTokens, 1
    m2m dKeyBeg, dWordBeg, eax
    m2m dKeyLen, dWordLen, eax
  .else
    ;Blanks, then the 2nd token up to the caret (no further blanks)
    .while edx < dCaret
      movzx ecx, CHR ptr [xdi + sizeof(CHR)*xdx]
      .break .if !(ecx == SPC || ecx == TAB)
      inc edx
    .endw
    mov dKeyBeg, edx
    .while edx < dCaret
      movzx ecx, CHR ptr [xdi + sizeof(CHR)*xdx]
      .if ecx == SPC || ecx == TAB
        xor eax, eax                                    ;More than 2 tokens
        ret
      .endif
      inc edx
    .endw
    mov eax, edx
    sub eax, dKeyBeg
    mov dKeyLen, eax
    mov dTokens, 2
  .endif

  ;Find the rule
  mov pRule, NULL
  mov dIndex, 0
  .while TRUE
    mov xcx, pRules
    mov eax, dIndex
    .break .if eax >= [xcx].$Obj(DataCollection).dCount
    OCall pRules::DataCollection.ItemAt, dIndex
    mov xdx, xax                                        ;xdx -> AUTOCOMPLETERULE
    mov eax, [xdx].AUTOCOMPLETERULE.dTrigLen
    .if eax == dKeyLen
      mov ecx, 1
      .if [xdx].AUTOCOMPLETERULE.dWordMode != ACR_WORD_NONE
        mov ecx, 2
      .endif
      .if ecx == dTokens
        mov pRule, xdx
        m2m pTrig, [xdx].AUTOCOMPLETERULE.pTrigger, xax
        mov eax, dKeyBeg
        lea xcx, [xdi + sizeof(CHR)*xax]
        mov pKeyText, xcx
        invoke AcCompareKey, pKeyText, pTrig, dKeyLen
        .break .if eax != FALSE
        mov pRule, NULL
      .endif
    .endif
    inc dIndex
  .endw
  .if pRule == NULL
    xor eax, eax
    ret
  .endif

  ;Expand the sequences
  mov pIndent, xdi                                      ;Line start
  mov eax, dWordBeg
  lea xcx, [xdi + sizeof(CHR)*xax]
  mov pWord, xcx
  mov xcx, pRule
  m2m pSeqBefore, [xcx].AUTOCOMPLETERULE.pBefore, xax
  m2m pSeqAfter, [xcx].AUTOCOMPLETERULE.pAfter, xax
  .if [xcx].AUTOCOMPLETERULE.dWordMode != ACR_WORD_COPY
    mov dWordLen, 0
  .endif
  invoke StrLength, pSeqBefore
  mov dSize, eax
  invoke StrLength, pSeqAfter
  add eax, dSize
  add eax, 2
  mov ecx, dIndentLen
  add ecx, dWordLen
  add ecx, ACR_TAB_SIZE + 2
  mul ecx                                               ;Worst case: every code expands
  add eax, 16
  if sizeof(CHR) eq 2
    add eax, eax
  endif
  mov dSize, eax
  MemAlloc dSize
  .if xax == NULL
    ret
  .endif
  mov pBuffer, xax
  invoke AcExpand, pBuffer, pSeqBefore, pIndent, dIndentLen, pWord, dWordLen
  add xax, sizeof(CHR)                                  ;The after sequence follows
  mov pAfter, xax
  invoke AcExpand, pAfter, pSeqAfter, pIndent, dIndentLen, pWord, dWordLen

  ;Insert (own Undo group)
  mov xbx, pEditor
  mov dActionGroup, $32($OCall([xbx].$Obj(Editor).Actions::ActionCollection.GetNewActionGroup))
  OCall xbx::Editor.CreateSelAction, dActionGroup
  m2m Loc.dCharIndex, [xsi].$Obj(EditorView).CaretLocation.dCharIndex, eax
  m2m Loc.dLineIndex, [xsi].$Obj(EditorView).CaretLocation.dLineIndex, eax
  invoke AcInsertText, pEditor, pBuffer, addr Loc, dActionGroup
  s2s CaretLoc, Loc, xax, xdx                           ;The caret stays behind the before part
  invoke AcInsertText, pEditor, pAfter, addr Loc, dActionGroup
  MemFree pBuffer

  m2m [xsi].$Obj(EditorView).CaretLocation.dCharIndex, CaretLoc.dCharIndex, eax
  m2m [xsi].$Obj(EditorView).CaretLocation.dLineIndex, CaretLoc.dLineIndex, eax
  mov [xsi].$Obj(EditorView).dLockedCharIndex, -1
  OCall xsi::EditorView.ScrollCaretInViewBottom         ;Inserted lines may move the caret
  OCall xsi::EditorView.ScrollCaretInViewLeft           ;  out of the view
  OCall xsi::EditorView.ScrollCaretInViewRight
  OCall xsi::EditorView.CaretSet
  OCall xsi::EditorView.SelectBeginAtCaretLocation
  mov eax, TRUE
  ret
AcTry endp
