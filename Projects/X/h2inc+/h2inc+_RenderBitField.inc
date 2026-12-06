; ==================================================================================================
; Title:      h2inc+_RenderBitField.inc
; Author:     G. Friedrich
; Version:    See h2inc+.asm
; Purpose:    ObjAsm h2inc+ translation procedures.
; ==================================================================================================

;Example 1:
;typedef struct DISPLAYCONFIG_TARGET_DEVICE_NAME_FLAGS
;{
;    union
;    {
;        struct
;        {
;            UINT32  friendlyNameFromEdid : 1;
;            UINT32  friendlyNameForced : 1;
;            UINT32  edidIdsValid : 1;
;            UINT32  reserved : 29;
;        } DUMMYSTRUCTNAME;
;        UINT32  value;
;    } DUMMYUNIONNAME;
;} DISPLAYCONFIG_TARGET_DEVICE_NAME_FLAGS;

;Example 2:
;typedef struct {
;  unsigned short bAppReturnCode:8,
;                 reserved:6,
;                 fBusy:1,
;                 fAck:1;
;} DDEACK;
;
;Example 3:
;typedef struct {
;#ifndef _MAC
;  unsigned short reserved:14,
;                 fDeferUpd:1,
;                  fAckReq:1;
;#else
;  unsigned short usFlags;
;#endif
;  short     cfFormat;
;} DDEADVISE;
;
;Example 4:
;typedef struct _COMSTAT {
;    DWORD fCtsHold : 1;
;    DWORD fDsrHold : 1;
;    DWORD fRlsdHold : 1;
;    DWORD fXoffHold : 1;
;    DWORD fXoffSent : 1;
;    DWORD fEof : 1;
;    DWORD fTxim : 1;
;    DWORD fReserved : 25;
;    DWORD cbInQue;
;    DWORD cbOutQue;
;} COMSTAT, *LPCOMSTAT;



;Strategy:
;1. Determine the size of the allocation unit (BYTE, WORD, DWORD, QWORD) that is the largest of
;   all field types (signed or unsigned).
;2. Fill the allocation unit with the fields in the reverse order in which they appear, until the
;   total size exceeds the size of the allocation unit.
;3. Fill the rest of the allocation unit with a dummy filler.
;4. Start a new allocation unit and repeat the process from step 2 to the first field.



.code

; --------------------------------------------------------------------------------------------------
; Procedure:  RenderBitField
; Purpose:    Parse a BitField into a RECORD.
; Arguments:  Arg1: -> Container name
;             Arg2: -> First field type
;             Arg3: -> First field name
;             Arg4: -> Record Suffix
;             xbx -> IncFile
; Return:     xax -> Last token or NULL.
; Note:       On entry, first ':' is consumed.


RenderBitField proc uses xdi xsi, pContainerName:PSTRINGA, pType:PSTRINGA, pToken:PTOKEN, pSuffix:PSTRINGA
  local dAllocUnitSize:DWORD, dCummulatedSize:DWORD, cLineBuffer[8192]:CHRA
  local pFieldStackList:POINTER, dAllocUnitCounter:DWORD, cRecName[1024]:CHRA
  local dIndexUpper:DWORD, dIndexLower:DWORD, bMultipleAllocUnits:BYTE
  local cSeparator:CHRA, InpStat:INP_STAT, dAnonymousFieldCounter:DWORD
  local dNextTypeSize:DWORD, bInpStatSaved:DWORD, pEndToken:PTOKEN
  local cExprBuffer[4096]:CHRA, pExprFree:PSTRINGA, pExprStart:PSTRINGA, dExprTokens:DWORD
  local bSymbolicWidth:DWORD

  OCall $ObjTmpl(Application)::Application.ShowInfo, VERBOSITY_DEAFENING, $OfsCStr("RenderBitField")
  ;Build the RECORD name ----------------------------------------------------------------
  lea xdi, cRecName
  .if pContainerName != NULL
    WriteFA xdi, "¦SA", pContainerName
  .endif
  WriteFA xdi, "¦SA", pSuffix

  ;Initialization -----------------------------------------------------------------------
  mov dAnonymousFieldCounter, 0
  mov pEndToken, NULL
  mov bSymbolicWidth, FALSE
  lea xax, cExprBuffer
  mov pExprFree, xax
  mov cSeparator, ';'
  mov bMultipleAllocUnits, FALSE
  mov pFieldStackList, $Create@Stacklist()
  mov xax, pType
  invoke GetTypeSize, pType
  shl eax, 3                                            ;Convert to bit size
  .if eax == 0
    OCall xbx::IncFile.ShowWarning, WARNING_MAYOR, $OfsCStr("Unknown type '%hs' in bitfield"), pType
    mov eax, sizeof(DWORD)*8                            ;Default 32-bit
  .endif
  mov dAllocUnitSize, eax                               ;First value

  ;Gatter field informaton into the StackList -------------------------------------------
  .while TRUE
    ;3 StackList items per field: -> name, numeric width, -> width expression or NULL
    Add@Stacklist pFieldStackList, pToken               ;Bitfield name

    ;Collect the width up to ';' or ','. It can be a number, a symbol or an expression,
    ;e.g. "DWORD64 Reserved : 64 - MEM_EXTENDED_PARAMETER_TYPE_BITS;"
    m2m pExprStart, pExprFree, xax
    mov dExprTokens, 0
    .while TRUE
      OCall xbx::IncFile.GetNextTokenC
      test xax, xax
      jz @ErrorEoF
      .break .if CHRA ptr [xax] == ';' || CHRA ptr [xax] == ','
      mov pToken, xax
      lea xcx, cExprBuffer[sizeof(cExprBuffer) - 256]
      .if pExprFree > xcx
        jmp @ErrorTooLong
      .endif
      .if dExprTokens != 0
        mov xcx, pExprFree
        mov CHRA ptr [xcx], SPC
        inc pExprFree
      .endif
      invoke TranslateNumOperator, pToken               ;e.g. "<<" => "shl"
      invoke StrECopyA, pExprFree, xax                  ;xax -> ZTC
      mov pExprFree, xax
      inc dExprTokens
    .endw
    mov pToken, xax                                     ;pToken -> ';' or ','
    inc pExprFree                                       ;Skip the ZTC of the expression

    .if dExprTokens == 1
      invoke AsmNum2dwordA, pExprStart                  ;Decimal, hex or octal
    .else
      mov ecx, -1
    .endif
    .if ecx == 0                                        ;Simple number
      .if eax == 0
        ;Zero-width bitfield ("type : 0;") has no bits, it only moves the next field to a new
        ;allocation unit. A RECORD field can't have 0 bits => drop it (name already saved).
        sub StackListPtr, sizeof(XWORD)
        OCall xbx::IncFile.ShowWarning, WARNING_MINOR, \
              $OfsCStr("zero-width bitfield ignored, the following fields may be misplaced")
      .else
        Add@Stacklist pFieldStackList, xax, xcx         ;Numeric width
        Add@Stacklist pFieldStackList, NULL, xcx        ;No expression
      .endif
    .else
      .if dExprTokens == 0
        OCall xbx::IncFile.ShowWarning, WARNING_MAYOR, $OfsCStr("Missing bitfield width")
        jmp @ErrorSyntax
      .endif
      mov bSymbolicWidth, TRUE                          ;MASM has to evaluate it
      Add@Stacklist pFieldStackList, 0, xcx
      Add@Stacklist pFieldStackList, pExprStart, xcx
    .endif

    mov xax, pToken                                     ;';' or ','
    mov bInpStatSaved, FALSE
    mov dNextTypeSize, 0
    mov cl, [xax]
    .if cl == ';'
      mov pEndToken, xax                                ;Save token for exit
      .break .if cSeparator == ','
      OCall xbx::IncFile.PeekNextTokenLogicC
      test xax, xax
      jz @ErrorEoF
      .break .if CHRA ptr [xax] == '}'                  ;End of block detected
      OCall xbx::IncFile.InputStatusSave, addr InpStat
      mov bInpStatSaved, TRUE
      OCall xbx::IncFile.GetNextTokenC
      test xax, xax
      jz @ErrorEoF
      .if $DoesStringMatchA?([xax], <unsigned>)         ;Skip it
        OCall xbx::IncFile.GetNextTokenC
        test xax, xax
        jz @ErrorEoF
      .endif
      invoke TranslateType, xax
      invoke GetTypeSize, xax
      shl eax, 3                                        ;Convert to bit size
      mov dNextTypeSize, eax                            ;Used only if it is a bitfield
    .elseif cl == ','
      mov cSeparator, cl
    .else
      jmp @ErrorSyntax
    .endif
    OCall xbx::IncFile.GetNextTokenC                    ;New name
    test xax, xax
    jz @ErrorEoF
    .if CHRA ptr [xax] == ':'                           ;Anonymous fieldname
      mov pToken, NULL
    .else
      mov pToken, xax
      OCall xbx::IncFile.GetNextTokenC                  ;Consume ':'
      test xax, xax
      jz @ErrorEoF
      .if CHRA ptr [xax] != ':'                         ;Not a bitfield
        .if bInpStatSaved != FALSE
          OCall xbx::IncFile.InputStatusLoad, addr InpStat  ;Restore => regular member
        .else
          mov pEndToken, xax                            ;e.g. "a:1, b;" => b is lost
        .endif
        .break
      .endif
    .endif
    ;It is a bitfield => now the allocation unit can be enlarged
    mov eax, dNextTypeSize
    .if eax > dAllocUnitSize
      mov dAllocUnitSize, eax
    .endif
  .endw

  ;-t structure list: add the fields in C order (3 StackList items per field) -----------
  .if $ObjTmpl(Application).Options.bStructList != FALSE
    xor esi, esi
    .while TRUE
      mov eax, $GetCount@Stacklist(pFieldStackList)
      .break .if esi >= eax
      mov xax, $GetItem@Stacklist(pFieldStackList, esi)    ;-> Name or NULL
      mov pExprStart, xax
      lea edx, [esi + 2]
      mov xax, $GetItem@Stacklist(pFieldStackList, edx)    ;-> Width expression or NULL
      mov pExprFree, xax
      lea edx, [esi + 1]
      mov xax, $GetItem@Stacklist(pFieldStackList, edx)    ;Numeric width
      invoke SL_AddField, pExprStart, pType, pExprFree, eax
      add esi, 3
    .endw
  .endif

  ;Create the RECORD in memory ----------------------------------------------------------

  lea xdi, cLineBuffer
  WriteFA xdi, "¦SA record ", addr cRecName

  ;Write a single field (esi = StackList index of its name)
  BF_WriteField macro
    lea xax, cLineBuffer[sizeof(cLineBuffer) - 2048]
    .if xdi > xax                                       ;Avoid a buffer overflow
      jmp @ErrorTooLong
    .endif
    WriteFA xdi, "¦SA_", addr cRecName
    mov xdx, $GetItem@Stacklist(pFieldStackList, esi)   ;-> Name
    .if xdx == NULL
      WriteFA xdi, "FLD¦UD:", dAnonymousFieldCounter
      inc dAnonymousFieldCounter
    .else
      WriteFA xdi, "¦SA:", xdx
    .endif
    lea xdx, [xsi + 2]
    mov xdx, $GetItem@Stacklist(pFieldStackList, edx)   ;-> Width expression
    .if xdx != NULL
      WriteFA xdi, "¦SA, ", xdx
    .else
      lea xdx, [xsi + 1]
      mov xdx, $GetItem@Stacklist(pFieldStackList, edx) ;Numeric width
      WriteFA xdi, "¦UD, ", edx
    .endif
  endm

  mov esi, $GetCount@Stacklist(pFieldStackList)        ;3 items per field
  mov dIndexUpper, esi
  mov dAllocUnitCounter, 0

  .if bSymbolicWidth != FALSE
    ;At least one width is a symbol or an expression that only MASM can evaluate. Allocation
    ;units and fillers can not be calculated => all fields go into the RECORD, the last C field
    ;first (MASM RECORD fields are defined from the MSB to the LSB).
    OCall xbx::IncFile.ShowInfo, VERBOSITY_NORMAL, \
          $OfsCStr("bitfield '%hs' has symbolic widths, no filler generated"), addr cRecName
    mov esi, dIndexUpper
    .while esi != 0
      sub esi, 3
      BF_WriteField
    .endw

  .else
    ;Start finding how to fill the allocation unit
    .repeat
      mov esi, dIndexUpper
      mov dCummulatedSize, 0
      .while esi != 0
        sub esi, 2                                      ;-> Numeric width
        mov xdx, $GetItem@Stacklist(pFieldStackList, esi)
        add edx, dCummulatedSize
        ;A field that doesn't fit starts a new unit. A field that is larger than an allocation
        ;unit is taken anyway, otherwise this loop would never end.
        .if (edx > dAllocUnitSize) && (dCummulatedSize != 0)
          add esi, 2                                    ;Back to the field boundary
          .break
        .endif
        mov dCummulatedSize, edx
        dec esi                                         ;-> Name = field boundary
      .endw
      mov dIndexLower, esi
      .if esi != 0
        mov bMultipleAllocUnits, TRUE                   ;If we are not at the end then more
      .endif                                            ;   Allocation Units must exist

      ;Process the filler
      mov esi, dAllocUnitSize
      sub esi, dCummulatedSize
      .if !ZERO?                                        ;Filler needed?
        .if bMultipleAllocUnits
          WriteFA xdi, "¦SA_Filler¦UD:¦UD, ", addr cRecName, dAllocUnitCounter, esi
        .else
          WriteFA xdi, "¦SA_Filler:¦UD, ", addr cRecName, esi
        .endif
      .endif

      mov esi, dIndexUpper
      .while esi != dIndexLower
        sub esi, 3                                      ;-> Name
        BF_WriteField
      .endw

      inc dAllocUnitCounter
      mov eax, dIndexLower
      mov dIndexUpper, eax
    .until eax == 0
  .endif
  mov DCHRA ptr [xdi - 2*sizeof(CHRA)], 0               ;Delete last comma and SPC

  ;Declare the RECORD -------------------------------------------------------------------
  OCall xbx::IncFile.StmWrite, addr cLineBuffer
  OCall xbx::IncFile.StmWriteComment
  OCall xbx::IncFile.StmWriteEoL

  ;Declare the member
  lea xdi, cLineBuffer
  .if pContainerName == NULL
    WriteFA xdi, "¦SA \[\]", addr cRecName
  .else
    WriteFA xdi, "¦SA_BITS ¦SA \[\]", pContainerName, addr cRecName
  .endif
  OCall xbx::IncFile.StmWrite, addr cLineBuffer
  OCall xbx::IncFile.StmWriteComment
  OCall xbx::IncFile.StmWriteEoL

  ;Exit ---------------------------------------------------------------------------------
  Destroy@Stacklist pFieldStackList
  mov xax, pEndToken                                    ;xax -> last ';'
  test xax, xax
  ret

@ErrorTooLong:
  OCall xbx::IncFile.ShowError, $OfsCStr("RenderBitField - record definition too long")

@ErrorSyntax:
  OCall xbx::IncFile.ShowError, $OfsCStr("RenderBitField")
  OCall xbx::IncFile.StmWriteError
  Destroy@Stacklist pFieldStackList, xcx                ;Preserve xax and ZF
  invoke GotoClosingToken, '{', '}'
  ret

@ErrorEoF:
  inc [xbx].$Obj(IncFile).dErrorCount
  Destroy@Stacklist pFieldStackList
  xor xax, xax                                          ;xax = NULL and ZF set
  ret
RenderBitField endp
