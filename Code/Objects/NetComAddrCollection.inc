; ==================================================================================================
; Title:      NetComAddrCollection.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm support of NetComAddrCollection objects.
; Notes:      Version C.1.0, October 2017
;               - Initial release.
; ==================================================================================================


.code

if IMPLEMENT

; ==================================================================================================
;    NetComAddrCollection implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:    NetComAddrCollection.Compare
; Purpose:   Compare 2 NETCOMADDR_ENTRYs
; Arguments: Arg1: -> First NETCOMADDR.
;            Arg2: -> Second NETCOMADDR (Search key).
; Return:    eax = Compare result: -1, 0 or 1.
; Note:      The order is family first, then the address in network byte order (unsigned).

Method NetComAddrCollection.Compare, uses xbx, pItem1:PNETCOMADDR, pItem2:PNETCOMADDR
  mov xcx, pItem1
  mov xdx, pItem2
  mov ax, [xcx].NETCOMADDR.wFamily
  cmp ax, [xdx].NETCOMADDR.wFamily
  .if ZERO?
    .if ax == AF_INET
      mov eax, DWORD ptr [xcx].NETCOMADDR.Address
      mov ecx, DWORD ptr [xdx].NETCOMADDR.Address
      bswap eax                                         ;Network byte order => compare as number
      bswap ecx
      cmp eax, ecx
    .elseif ax == AF_INET6
      xor ebx, ebx
      .while ebx < sizeof IN6_ADDR                      ;Byte by byte, most significant first
        mov al, [xcx + xbx].NETCOMADDR.Address
        cmp al, [xdx + xbx].NETCOMADDR.Address
        .break .if !ZERO?
        inc ebx
      .endw                                             ;When all are equal: ZF = 1, CF = 0
    .else
      DbgWarning "NetComAddrCollection.Compare - ss_family comparison not implemented"
      mov eax, -1
      ExitMethod
    .endif
  .endif
  seta cl                                               ;Flags of the last unsigned comparison
  setb ch
  sub cl, ch
  movsx eax, cl
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:    NetComAddrCollection.Init
; Purpose:   Initialize the NetComAddrCollection object.
; Arguments: Arg1: -> Owner object.
;            Arg2: Limit value of the collection (items).
;            Arg3: Growing factor of the collection (items).
;            Arg4: Maximum size of the collection (items).
; Return:    eax = Zero if succeeded, otherwise an error code.

Method NetComAddrCollection.Init, uses xsi, pOwner:POINTER, dLimit:DWORD, dDelta:DWORD, \
                                            dMaxCapacity:DWORD
  SetObject xsi
  ACall xsi.Init, pOwner, dLimit, dDelta, dMaxCapacity
  mov [xsi].dDuplicates, FALSE
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     NetComAddrCollection.Insert
; Purpose:    Insert item at the end of the collection.
; Arguments:  Arg1: -> NETCOMADDR.
; Return:     xax -> Inserted item or NULL if failed.

Method NetComAddrCollection.Insert, uses xsi, pItem:POINTER
  local pEntry:PNETCOMADDR

  SetObject xsi
  MemAlloc sizeof NETCOMADDR
  .if xax != NULL
    mov pEntry, xax
    invoke MemClone, xax, pItem, sizeof NETCOMADDR
    ACall xsi.Insert, pEntry
  .else
    OCall xsi.ErrorReport, NULL, COL_OUT_OF_MEMORY
    xor eax, eax                                        ;Return NULL
  .endif
MethodEnd

endif