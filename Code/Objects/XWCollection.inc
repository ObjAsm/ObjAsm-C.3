; ==================================================================================================
; Title:      XWCollection.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Purpose:    ObjAsm support of XWCollection objects.
; Notes:      Version C.1.0, October 2017
;               - Initial release.
;               - Can only be used with MakeObjects. There is no precompiled object.
;             Version C.1.1, November 2026
;               - Store called itself endlessly (virtual call of Streamable.Store).
;               - Load: reads the Streamable data written by Store, 2nd argument is -> DESER_INFO
;                 like in Collection.Load, item array sized for all items, read errors checked.
;                 Returns a status code.
;               - Insert: with dDuplicates = TRUE, a garbage value was inserted.
;               - Documentation corrections.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Object:     XWCollection
; Purpose:    Implement collection of unique XWORDs instead of objects.
; Notes:      - Items are stored in native size (XWORD). Streams written by 32 bit code can not be
;               loaded by 64 bit code and vice versa.

Object XWCollection, XWCollectionID, Collection
  RedefineMethod    DeserializeItem,  XWORD, PDESER_INFO
  RedefineMethod    DestroyItem,      XWORD
  RedefineMethod    Insert,           XWORD
  RedefineMethod    Load,             $ObjPtr(Stream), PDESER_INFO ;-> Stream, -> DESER_INFO
  RedefineMethod    Store,            $ObjPtr(Stream)              ;-> Stream
  RedefineMethod    SerializeItem,    XWORD

  DefineVariable    dDuplicates,  DWORD,    FALSE
ObjectEnd

; ==================================================================================================

if IMPLEMENT

; --------------------------------------------------------------------------------------------------
; Method:     XWCollection.DeserializeItem
; Purpose:    Convert a serialized XWORD back.
; Arguments:  Arg1: Item.
;             Arg2: -> DESER_INFO.
; Return:     Nothing.

Method XWCollection.DeserializeItem,, xItem:XWORD, pDeserInfo:PDESER_INFO
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XWCollection.DestroyItem
; Purpose:    Auxiliary procedure. Don't call directly!
; Arguments:  Arg1: Item.
; Return:     Nothing.

Method XWCollection.DestroyItem,, xItem:XWORD
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XWCollection.Insert
; Purpose:    Insert item at the end of the XWCollection. If duplicates are not allowed and the
;             item is already present, it is not inserted again.
; Arguments:  Arg1: New XWORD.
; Return:     xax = Inserted (or already present) item, 0 if failed.

Method XWCollection.Insert, uses xsi, xItem:XWORD
  SetObject xsi
  .if [xsi].dDuplicates == FALSE
    OCall xsi.IndexOf, xItem
    .if eax != -1
      mov xax, xItem                                    ;Already present => return it
      ExitMethod
    .endif
  .endif
  ACall xsi.Insert, xItem
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XWCollection.Load
; Purpose:    Load and initializes the XWCollection from a stream object.
;             It bypasses the GetItem method.
; Arguments:  Arg1: -> Stream object.
;             Arg2: -> DESER_INFO.
; Return:     eax = OBJ_OK or error code.

Method XWCollection.Load, uses xbx xsi, pStream:$ObjPtr(Stream), pDeserInfo:PDESER_INFO
  local dCount:DWORD, dLimit:DWORD

  SetObject xsi
  TCall xsi::Streamable.Load, pStream, pDeserInfo       ;Data written by Streamable.Store
  mov dCount, $32($OCall(pStream::Stream.BinRead32))
  mov dLimit, $32($OCall(pStream::Stream.BinRead32))
  mov [xsi].dDelta, $32($OCall(pStream::Stream.BinRead32))
  mov [xsi].dMaxCapacity, $32($OCall(pStream::Stream.BinRead32))

  xor eax, eax
  mov [xsi].dCount, eax
  mov [xsi].dLimit, eax
  mov eax, dLimit
  .if eax < dCount
    mov eax, dCount                                     ;Room for all stored items
  .endif
  OCall xsi.SetLimit, eax
  .if eax == OBJ_OK
    mov eax, dCount
    .if [xsi].dLimit < eax                              ;SetLimit limits to dMaxCapacity
      mov eax, COL_OVERFLOW                             ;Inconsistent stream data
    .else
      shl eax, $Log2(sizeof(XWORD))
      mov ebx, eax
      xor eax, eax
      .if ebx != 0
        OCall pStream::Stream.BinRead, [xsi].pItems, ebx
        .if eax == ebx
          xor eax, eax
        .else
          mov eax, STM_READ_ERROR
        .endif
      .endif
      .if eax == OBJ_OK
        m2m [xsi].dCount, dCount, ecx
        ExitMethod
      .endif
    .endif
  .endif
  mov ebx, eax
  OCall xsi.ErrorReport, NULL, ebx
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XWCollection.Store
; Purpose:    Store the XWCollection in a stream object bypassing the PutItem method.
; Arguments:  Arg1: -> Stream object.
; Return:     Nothing.

Method XWCollection.Store, uses xsi, pStream:$ObjPtr(Stream)
  SetObject xsi
  TCall xsi::Streamable.Store, pStream                  ;Not virtual => no recursion
  OCall pStream::Stream.BinWrite32, [xsi].dCount
  OCall pStream::Stream.BinWrite32, [xsi].dLimit
  OCall pStream::Stream.BinWrite32, [xsi].dDelta
  OCall pStream::Stream.BinWrite32, [xsi].dMaxCapacity
  mov eax, [xsi].dCount
  shl eax, $Log2(sizeof(XWORD))
  OCall pStream::Stream.BinWrite, [xsi].pItems, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XWCollection.SerializeItem
; Purpose:    Serialize an XWORD item.
; Arguments:  Arg1: Item.
; Return:     Nothing.

Method XWCollection.SerializeItem,, xItem:XWORD
MethodEnd

endif
