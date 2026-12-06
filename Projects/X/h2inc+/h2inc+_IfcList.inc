; ==================================================================================================
; Title:      h2inc+_IfcList.inc
; Author:     G. Friedrich
; Version:    See h2inc+.asm
; Purpose:    ObjAsm h2inc+ COM interface list (-f switch => H2I_WinIfcs.lst).
; Notes:      Output only list, used by ADE. Line format:
;               IFoo=interface: IID, Ancestor, Method1, Method2, ...
;               IFoo.Method1=method: arg:type, arg:type, ...
;             - IID and Ancestor are positional and may be empty, e.g. "interface: , IUnknown, ..."
;             - The method lines follow their interface line, in vtable order. Internally they
;               are stored in the value of the interface entry, so the sorted list keeps them
;               together and in order.
;             - The methods are listed in vtable order. Only the methods declared by the interface
;               itself are listed; the inherited ones are found following the ancestor chain.
;             - The implicit "This" argument is omitted. Unnamed arguments are called Arg1, Arg2...
;             - Types are MASM types as written in the inc-file, e.g. REFIID, ptr ptr, ptr IUnknown.
; ==================================================================================================


IL_METHODS_CHARS    equ 12000                           ;Max. method name list length
IL_ARGS_CHARS       equ 8000                            ;Max. argument list length
IL_BLOCK_CHARS      equ 262144                          ;Max. length of all method lines

.data?
IL_cIfc       CHRA      MAX_NAME_CHARS dup (?)          ;Current interface name
IL_cHead      CHRA      MAX_NAME_CHARS + 96 dup (?)     ;"interface: IID, Ancestor"
IL_cMtd       CHRA      MAX_NAME_CHARS dup (?)          ;Current method name
IL_cMethods   CHRA      IL_METHODS_CHARS dup (?)        ;Method list
IL_cArgs      CHRA      IL_ARGS_CHARS dup (?)           ;Argument list of the current method
IL_cKey       CHRA      2*MAX_NAME_CHARS + 32 dup (?)
IL_cBlock     CHRA      IL_BLOCK_CHARS dup (?)          ;Method lines of the current interface
IL_cValue     CHRA      IL_BLOCK_CHARS + IL_METHODS_CHARS + MAX_NAME_CHARS + 128 dup (?)

.data
IL_bActive    DWORD     FALSE                           ;Inside a recorded interface
IL_dArgIndex  DWORD     0                               ;1-based argument index

.code

; --------------------------------------------------------------------------------------------------
; Procedure:  IL_AppendText
; Purpose:    Append ", " (if not empty) and a text to a buffer.
; Arguments:  Arg1: -> Buffer.
;             Arg2: Buffer size in chars.
;             Arg3: -> Text.
; Return:     Nothing.

IL_AppendText proc uses xdi pBuffer:PSTRINGA, dSize:DWORD, pText:PSTRINGA
  local dLength:DWORD

  invoke StrLengthA, pBuffer
  mov dLength, eax
  invoke StrLengthA, pText
  add eax, dLength
  add eax, 4
  .if eax < dSize                                       ;Ignore entries that don't fit
    mov xdi, pBuffer
    mov eax, dLength
    add xdi, xax
    .if eax != 0
      FillStringA [xdi], <, >
      add xdi, ??StrLen
    .endif
    invoke StrCopyA, xdi, pText
  .endif
  ret
IL_AppendText endp

; --------------------------------------------------------------------------------------------------
; Procedure:  IL_Begin
; Purpose:    Start recording an interface.
; Arguments:  Arg1: -> Interface name.
;             Arg2: -> Ancestor name or empty string.
;             Arg3: -> IID string or empty string.
; Return:     Nothing.

IL_Begin proc pIfc:PSTRINGA, pAnc:PSTRINGA, pIID:PSTRINGA
  mov IL_bActive, FALSE
  .if $ObjTmpl(Application).Options.bIfcList == FALSE
    ret
  .endif
  mov xax, pIfc
  .if xax == NULL || CHRA ptr [xax] == 0
    ret
  .endif
  invoke StrCCopyA, addr IL_cIfc, pIfc, MAX_NAME_CHARS - 1
  invoke StrLengthA, pAnc
  .if eax < MAX_NAME_CHARS
    invoke wsprintfA, addr IL_cHead, $OfsCStrA("interface: %hs, %hs"), pIID, pAnc
  .else
    invoke wsprintfA, addr IL_cHead, $OfsCStrA("interface: %hs, "), pIID
  .endif
  mov IL_cMethods, 0
  mov IL_cBlock, 0
  mov IL_cMtd, 0
  mov IL_bActive, TRUE
  ret
IL_Begin endp

; --------------------------------------------------------------------------------------------------
; Procedure:  IL_MethodBegin
; Purpose:    Start recording a method of the current interface.
; Arguments:  Arg1: -> Method name (as written in COM_MTD_STD).
; Return:     Nothing.

IL_MethodBegin proc pName:PSTRINGA
  mov IL_cMtd, 0
  .if IL_bActive == FALSE || pName == NULL
    ret
  .endif
  invoke StrCCopyA, addr IL_cMtd, pName, MAX_NAME_CHARS - 1
  invoke IL_AppendText, addr IL_cMethods, IL_METHODS_CHARS, addr IL_cMtd
  mov IL_cArgs, 0
  mov IL_dArgIndex, 0
  ret
IL_MethodBegin endp

; --------------------------------------------------------------------------------------------------
; Procedure:  IL_Arg
; Purpose:    Add an argument to the current method.
; Arguments:  Arg1: -> Argument name or NULL.
;             Arg2: Pointer indirection count.
;             Arg3: -> Argument type or NULL.
; Return:     Nothing.

IL_Arg proc uses xdi pName:PSTRINGA, dPtrCount:DWORD, pType:PSTRINGA
  local cItem[3*MAX_NAME_CHARS]:CHRA, cTransBuffer[128]:CHRA

  .if IL_bActive == FALSE || IL_cMtd == 0
    ret
  .endif
  inc IL_dArgIndex
  lea xdi, cItem
  mov xax, pName
  .if xax != NULL && CHRA ptr [xax] != 0
    invoke TranslateReservedWord, pName, addr cTransBuffer
    invoke StrCCopyA, xdi, xax, MAX_NAME_CHARS - 1
  .else
    invoke wsprintfA, xdi, $OfsCStrA("Arg%u"), IL_dArgIndex   ;Unnamed argument
  .endif
  invoke StrEndA, xdi
  mov xdi, xax
  mov CHRA ptr [xdi], ':'
  inc xdi
  mov ecx, dPtrCount
  .while ecx != 0 && ecx < 16
    FillStringA [xdi], <ptr >                          ;Doesn't change ecx
    add xdi, ??StrLen
    dec ecx
  .endw
  mov xax, pType
  .if xax != NULL && CHRA ptr [xax] != 0
    invoke TranslateReservedWord, pType, addr cTransBuffer
    invoke StrCCopyA, xdi, xax, MAX_NAME_CHARS - 1
  .else
    .if CHRA ptr [xdi - 1] == ' '
      dec xdi                                           ;"ptr " => "ptr"
    .endif
    mov CHRA ptr [xdi], 0
  .endif
  invoke IL_AppendText, addr IL_cArgs, IL_ARGS_CHARS, addr cItem
  ret
IL_Arg endp

; --------------------------------------------------------------------------------------------------
; Procedure:  IL_MethodEnd
; Purpose:    Finish the current method: append the line "IFoo.Method=method: args" to the
;             method lines of the current interface.
; Arguments:  None.
; Return:     Nothing.

IL_MethodEnd proc uses xdi
  local dLength:DWORD

  .if IL_bActive == FALSE || IL_cMtd == 0
    ret
  .endif
  invoke wsprintfA, addr IL_cKey, $OfsCStrA("%hs%hs.%hs=method:"), \
                    $OfsCStrA(CRLF), addr IL_cIfc, addr IL_cMtd
  invoke StrLengthA, addr IL_cBlock
  mov dLength, eax
  invoke StrLengthA, addr IL_cKey
  add dLength, eax
  invoke StrLengthA, addr IL_cArgs
  add eax, dLength
  .if eax < IL_BLOCK_CHARS - 4                          ;Ignore lines that don't fit
    invoke StrCatA, addr IL_cBlock, addr IL_cKey
    .if IL_cArgs != 0
      invoke StrCatA, addr IL_cBlock, $OfsCStrA(" ")
      invoke StrCatA, addr IL_cBlock, addr IL_cArgs
    .endif
  .endif
  mov IL_cMtd, 0
  ret
IL_MethodEnd endp

; --------------------------------------------------------------------------------------------------
; Procedure:  IL_End
; Purpose:    Finish the current interface: "IFoo=interface: IID, Ancestor, Methods".
; Arguments:  None.
; Return:     Nothing.

IL_End proc uses xdi
  .if IL_bActive == FALSE
    ret
  .endif
  invoke IL_MethodEnd                                   ;Just in case
  invoke StrCopyA, addr IL_cValue, addr IL_cHead
  .if IL_cMethods != 0
    invoke StrCatA, addr IL_cValue, $OfsCStrA(", ")
    invoke StrCatA, addr IL_cValue, addr IL_cMethods
  .endif
  invoke StrCatA, addr IL_cValue, addr IL_cBlock        ;Method lines in vtable order
  invoke StrLengthA, addr IL_cValue
  inc eax                                               ;Size including ZTC
  mov edi, eax
  invoke StrLengthA, addr IL_cIfc
  invoke InsertEqui, pNewIfcList, addr IL_cIfc, eax, addr IL_cValue, edi
  mov IL_bActive, FALSE
  ret
IL_End endp
