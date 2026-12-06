; ==================================================================================================
; Title:      ADE_KeywordCollection.inc
; Author:     G. Friedrich
; Version:    See ADE.asm
; Purpose:    ObjAsm KeywordCollection object implementation.
; ==================================================================================================


; ==================================================================================================
; KeywordCollection implementation
; ==================================================================================================

.code
; --------------------------------------------------------------------------------------------------
; Method:    KeywordCollection.Compare
; Purpose:   Compare the WIDE strings Key1 and Key2.
; Arguments: Arg1: -> First key.
;            Arg2: -> Second key.
; Return:    eax =   (-)  if Key1 < Key2
;                     0   if Key1 = Key2
;                    (+)  if Key1 > Key2
; Note:      Keywords are ordered by length, then case-insensitive, then case-sensitive. So
;            "Error" and "ERROR" are 2 keywords next to each other (KWF_CASE_SENSITIVE, "^" in
;            ADE.ini). All case variants of a word are adjacent, Find relies on it.

Method KeywordCollection.Compare, uses xbx xdi, pCollKey:PKEYWORD, pTestKey:PKEYWORD
  mov xbx, pCollKey                                     ;-> KEYWORD structure (Items)
  mov xdi, pTestKey                                     ;-> KEYWORD structure (Target)
  mov eax, [xbx].KEYWORD.dLength                        ;Get the string length
  .if eax == [xdi].KEYWORD.dLength                      ;Compare lengths
    invoke StrCIComp, [xdi].KEYWORD.pString, [xbx].KEYWORD.pString, eax
    .if eax == 0                                        ;Same word => order by case
      invoke StrCComp, [xdi].KEYWORD.pString, [xbx].KEYWORD.pString, [xbx].KEYWORD.dLength
    .endif
  .else
    mov edx, [xdi].KEYWORD.dLength
    sub eax, edx
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     KeywordCollection.Find
; Purpose:    Find the keyword of a word. A keyword with the exact case always matches. Other case
;             variants only match keywords without KWF_CASE_SENSITIVE ("^" in ADE.ini).
; Arguments:  Arg1: -> Word characters.
;             Arg2: Number of characters.
; Return:     xax -> KEYWORD or NULL.

Method KeywordCollection.Find, uses xbx xdi xsi, pString:PSTRING, dLength:DWORD
  local KW:KEYWORD, dIndex:DWORD

  SetObject xsi
  m2m KW.pString, pString, xax
  m2m KW.dLength, dLength, eax
  OCall xsi.Search, addr KW                             ;eax = Found (TRUE/FALSE), ecx = Index
  mov dIndex, ecx
  .if eax != FALSE                                      ;Exact case
    OCall xsi.ItemAt, dIndex
    ExitMethod
  .endif

  ;Other case variants are adjacent to the insertion index
  mov ebx, dIndex
  .while ebx != 0                                       ;Downwards
    dec ebx
    OCall xsi.ItemAt, ebx
    mov xdi, xax
    mov eax, [xdi].KEYWORD.dLength
    .break .if eax != dLength
    invoke StrCIComp, pString, [xdi].KEYWORD.pString, dLength
    .break .if eax != 0
    .ifBitClr [xdi].KEYWORD.dFlags, KWF_CASE_SENSITIVE
      mov xax, xdi
      ExitMethod
    .endif
  .endw
  mov ebx, dIndex
  .while ebx < [xsi].dCount                             ;Upwards
    OCall xsi.ItemAt, ebx
    mov xdi, xax
    mov eax, [xdi].KEYWORD.dLength
    .break .if eax != dLength
    invoke StrCIComp, pString, [xdi].KEYWORD.pString, dLength
    .break .if eax != 0
    .ifBitClr [xdi].KEYWORD.dFlags, KWF_CASE_SENSITIVE
      mov xax, xdi
      ExitMethod
    .endif
    inc ebx
  .endw
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     KeywordCollection.Insert
; Purpose:    If the target item is not found in the sorted collection, it is inserted at the
;             correct index position. Calls Search to determine if the item exists, and if not,
;             where to insert it.
; Arguments:  Arg1: -> KeywordGoup
;             Arg2: Keyword flags
;             Arg3: String length
;             Arg3: -> String
; Return:     xax -> Inserted item or NULL if the item was not inserted.
; Note:       Don't change the order of method arguments! They build a KEYWORD structure.

Method KeywordCollection.Insert, uses xbx xsi, pGroup:PKEYWORDGROUP, dFlags:DWORD, \
                                               dLength:DWORD, pString:PSTRING
  SetObject xsi
  MemAlloc sizeof(KEYWORD)
  .if xax != NULL
    mov xbx, xax                                          ;xbx -> KEYWORD
    m2m [xbx].KEYWORD.pGroup, pGroup, xdx
    m2m [xbx].KEYWORD.dFlags, dFlags, ecx
    m2m [xbx].KEYWORD.dLength, dLength, eax
    m2m [xbx].KEYWORD.pString, pString, xdx
    OCall xsi.KeyOf, xbx
    OCall xsi.Search, xax                                 ;eax = Found (TRUE/FALSE), ecx = Index
    .if eax == FALSE                                      ;Found?
      mov edx, ecx
      OCall xsi.InsertAt, edx, xbx
    .else
      DbgText "--- Duplicate Keyword ---"
      DbgStr [xbx].KEYWORD.pString
      DbgHex [xbx].KEYWORD.dFlags
      MemFree xbx
      xor eax, eax
    .endif
  .endif
MethodEnd
