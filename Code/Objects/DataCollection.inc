; ==================================================================================================
; Title:      DataCollection.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Purpose:    ObjAsm implementation of DataCollection objects.
; Notes:      Version C.1.0, October 2017
;               - Initial release.
;             Version C.1.1, November 2026
;               - GetItem: argument list matches Collection.GetItem (-> Stream, -> DESER_INFO).
;               - GetItem: checks the amount of data read, returns NULL on a read error.
;               - PutItem: checks the HeapSize result, writes size 0 for an invalid item.
;               - Documentation corrections.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Object:     DataCollection
; Purpose:    DataCollection is a descendant of Collection. It implements a collection of raw data
;             structures instead of objects. To achieve this behavior, the dynamic method
;             DestroyItem is redefined.
; Notes:      - Since this object inherits from Streamable, it can store and restore its data
;               members from any Stream-derived object.
;             - This object and all descendants are thread-safe using the ObjAsm multithreading
;               infrastructure.
;             - Items must be allocated using MemAlloc, since their size is queried using HeapSize
;               when they are stored in a stream.

Object DataCollection, DataCollectionID, Collection
  RedefineMethod    DeserializeItem,  POINTER, PDESER_INFO
  RedefineMethod    DestroyItem,      POINTER
  RedefineMethod    GetItem,          $ObjPtr(Stream), PDESER_INFO
  RedefineMethod    PutItem,          $ObjPtr(Stream), POINTER
  RedefineMethod    SerializeItem,    POINTER
ObjectEnd


; ==================================================================================================

if IMPLEMENT

; --------------------------------------------------------------------------------------------------
; Method:     DataCollection.DeserializeItem
; Purpose:    Restores a serialized data item.
; Arguments:  Arg1: -> Item. This argument must never be NULL.
;             Arg2: -> DESER_INFO.
; Return:     Nothing.

Method DataCollection.DeserializeItem,, pItem:POINTER, pDeserInfo:PDESER_INFO
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DataCollection.DestroyItem
; Purpose:    Helper function to dispose of an item from the collection. Do not call directly!
; Arguments:  Arg1: -> Item.
; Return:     Nothing.

Method DataCollection.DestroyItem,, pItem:POINTER
  .if pItem != NULL
    MemFree pItem                                       ;Free data from the process heap
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DataCollection.GetItem
; Purpose:    Load an item from a stream object.
; Arguments:  Arg1: -> Stream object.
;             Arg2: -> DESER_INFO.
; Return:     xax -> Newly allocated and loaded data or NULL if failed.

Method DataCollection.GetItem, uses xbx, pStream:$ObjPtr(Stream), pDeserInfo:PDESER_INFO
  local dSize:DWORD

  mov dSize, 0
  OCall pStream::Stream.BinRead, addr dSize, sizeof(dSize)
  .if eax != sizeof(dSize)
    xor eax, eax                                        ;Read error => return NULL
    ExitMethod
  .endif
  MemAlloc dSize
  mov xbx, xax
  .if xax != NULL
    OCall pStream::Stream.BinRead, xbx, dSize
    .if eax != dSize
      MemFree xbx                                       ;Incomplete data => discard it
      xor ebx, ebx
    .endif
  .else
    OCall ErrorReport, NULL, COL_OUT_OF_MEMORY
  .endif
  mov xax, xbx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DataCollection.PutItem
; Purpose:    Store a data item in a stream object.
; Arguments:  Arg1: -> Stream.
;             Arg2: -> Item allocated using MemAlloc.
; Return:     Nothing.

Method DataCollection.PutItem,, pStream:$ObjPtr(Stream), pItem:POINTER
  local dSize:DWORD

  mov dSize, 0
  .if pItem != NULL
    invoke HeapSize, hProcessHeap, 0, pItem             ;Returns size in xax
    .if xax == -1
      OCall ErrorReport, NULL, COL_INVALID_ITEM         ;Not a MemAlloc block => store size 0
    .else
      mov dSize, eax
    .endif
  .endif
  OCall pStream::Stream.BinWrite, addr dSize, sizeof(dSize)
  .if dSize != 0
    OCall pStream::Stream.BinWrite, pItem, dSize
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DataCollection.SerializeItem
; Purpose:    Serialize a data item.
; Arguments:  Arg1: -> Item. This argument must never be NULL.
; Return:     Nothing.

Method DataCollection.SerializeItem,, pItem:POINTER
MethodEnd

endif
