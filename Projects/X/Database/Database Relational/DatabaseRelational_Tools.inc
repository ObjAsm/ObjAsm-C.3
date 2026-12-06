; ==================================================================================================
; Title:      DatabaseRelational_Tools.inc
; Author:     G. Friedrich
; Version:    See DatabaseRelational.asm
; Purpose:    Record and control helpers.
; Notes:      A record image has the layout of DB_Record.Buffer (deletion mark + fields). It is
;             filled with default values by DB_Database.ImageInit, completed with FieldPutA or
;             FieldPutD and passed to DB_Database.RecordInsert or RecordUpdate.
; ==================================================================================================


.code
; ==================================================================================================
;    Record helpers
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Procedure:  FieldInfo
; Purpose:    Return offset and length of a field.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: Field number.
; Return:     eax = Offset in the record buffer (deletion mark included), ecx = Length in bytes.

FieldInfo proc uses xbx pTable:POINTER, dFieldNo:DWORD
  mov xbx, pTable
  OCall [xbx].$Obj(DB_Table).Fields::Collection.ItemAt, dFieldNo
  movzx ecx, [xax].$Obj(DB_Field).Descriptor.bLength
  mov eax, [xax].$Obj(DB_Field).dOffset
  ret
FieldInfo endp

; --------------------------------------------------------------------------------------------------
; Procedure:  PadCopyA
; Purpose:    Copy an ANSI string to a field and fill the rest with blanks (no ZTC).
; Arguments:  Arg1: -> Destination.
;             Arg2: -> ANSI string.
;             Arg3: Field length.
; Return:     Nothing.

PadCopyA proc uses xdi pDst:POINTER, pSrcA:POINTER, dLength:DWORD
  mov xdi, pDst
  mov ecx, dLength
  mov al, " "
  rep stosb
  invoke StrLengthA, pSrcA
  .if eax > dLength
    mov eax, dLength
  .endif
  invoke MemClone, pDst, pSrcA, eax
  ret
PadCopyA endp

; --------------------------------------------------------------------------------------------------
; Procedure:  FieldPutA
; Purpose:    Write an ANSI text to a field of a record image.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: -> Record image.
;             Arg3: Field number.
;             Arg4: -> ANSI string.
; Return:     Nothing.

FieldPutA proc uses xbx xdi pTable:POINTER, pImage:POINTER, dFieldNo:DWORD, pTextA:POINTER
  invoke FieldInfo, pTable, dFieldNo
  mov ebx, ecx                                          ;invoke may overwrite volatile registers
  add xax, pImage
  mov xdi, xax
  invoke PadCopyA, xdi, pTextA, ebx
  ret
FieldPutA endp

; --------------------------------------------------------------------------------------------------
; Procedure:  FieldPutD
; Purpose:    Write a DWORD to a field of a record image.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: -> Record image.
;             Arg3: Field number.
;             Arg4: Value.
; Return:     Nothing.

FieldPutD proc pTable:POINTER, pImage:POINTER, dFieldNo:DWORD, dValue:DWORD
  invoke FieldInfo, pTable, dFieldNo
  add xax, pImage
  mov ecx, dValue
  mov [xax], ecx
  ret
FieldPutD endp

; --------------------------------------------------------------------------------------------------
; Procedure:  FieldCopy
; Purpose:    Copy the bytes of a field of a record to a field of the same length of a record image,
;             e.g. a product code to the foreign key of an order item.
; Arguments:  Arg1: -> Source DB_Table.
;             Arg2: Source RecNo.
;             Arg3: Source field number.
;             Arg4: -> Destination DB_Table.
;             Arg5: -> Destination record image.
;             Arg6: Destination field number.
; Return:     eax = Error code.

FieldCopy proc uses xbx xdi pSrcTable:POINTER, dRecNo:DWORD, dSrcFieldNo:DWORD, \
                            pDstTable:POINTER, pImage:POINTER, dDstFieldNo:DWORD
  local dSize:DWORD

  invoke FieldInfo, pDstTable, dDstFieldNo
  add xax, pImage
  mov xdi, xax
  OCall pSrcTable::DB_Table.DataGetFrom, dRecNo, dSrcFieldNo
  .if eax == OBJ_OK                                     ;xcx -> Data, edx = Size
    mov xbx, xcx                                        ;invoke may overwrite volatile registers
    mov dSize, edx
    invoke MemClone, xdi, xbx, dSize
    xor eax, eax
  .endif
  ret
FieldCopy endp

; --------------------------------------------------------------------------------------------------
; Procedure:  FieldGetD
; Purpose:    Read a DWORD field of a record.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: RecNo.
;             Arg3: Field number.
; Return:     eax = Value, -1 if the record can't be read.

FieldGetD proc pTable:POINTER, dRecNo:DWORD, dFieldNo:DWORD
  OCall pTable::DB_Table.DataGetFrom, dRecNo, dFieldNo
  .if eax == OBJ_OK
    mov eax, [xcx]
  .else
    mov eax, -1
  .endif
  ret
FieldGetD endp

; --------------------------------------------------------------------------------------------------
; Procedure:  FieldGetS
; Purpose:    Read an ANSI text field of a record as a zero terminated string (CHR) without the
;             trailing blanks.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: RecNo.
;             Arg3: Field number.
;             Arg4: -> Destination buffer (TEXT_SIZE characters).
; Return:     Nothing.

FieldGetS proc uses xdi pTable:POINTER, dRecNo:DWORD, dFieldNo:DWORD, pBuffer:POINTER
  mov xdi, pBuffer
  mov CHR ptr [xdi], 0
  OCall pTable::DB_Table.DataGetFrom, dRecNo, dFieldNo
  .if eax == OBJ_OK                                     ;xcx -> Data, edx = Size
    .while edx != 0 && BYTE ptr [xcx + xdx - 1] == " "
      dec edx
    .endw
    mov CHR ptr [xdi + xdx*sizeof(CHR)], 0
    .while edx != 0
      dec edx
      movzx eax, BYTE ptr [xcx + xdx]
      if sizeof(CHR) eq 2
        mov [xdi + xdx*2], ax
      else
        mov [xdi + xdx], al
      endif
    .endw
  .endif
  ret
FieldGetS endp

; --------------------------------------------------------------------------------------------------
; Procedure:  FirstLive
; Purpose:    Return the first record of a table that is not marked as deleted.
; Arguments:  Arg1: -> DB_Table.
; Return:     eax = RecNo, 0 if there is none.

FirstLive proc uses xbx pTable:POINTER
  mov ebx, 1
  .while TRUE
    mov xax, pTable
    .break .if ebx > [xax].$Obj(DB_Table).Descriptor.dNumRecs
    OCall pTable::DB_Table.Deleted?, ebx                ;eax = Error code, ecx = TRUE if deleted
    .if eax == OBJ_OK && ecx == FALSE
      mov eax, ebx
      ret
    .endif
    inc ebx
  .endw
  xor eax, eax
  ret
FirstLive endp

; --------------------------------------------------------------------------------------------------
; Procedure:  LiveCount
; Purpose:    Count the records of a table that are not marked as deleted.
; Arguments:  Arg1: -> DB_Table.
; Return:     eax = Number of live records.

LiveCount proc uses xbx xdi pTable:POINTER
  xor edi, edi
  mov ebx, 1
  .while TRUE
    mov xax, pTable
    .break .if ebx > [xax].$Obj(DB_Table).Descriptor.dNumRecs
    OCall pTable::DB_Table.Deleted?, ebx
    .if eax == OBJ_OK && ecx == FALSE
      inc edi
    .endif
    inc ebx
  .endw
  mov eax, edi
  ret
LiveCount endp

; --------------------------------------------------------------------------------------------------
; Procedure:  RecordImage
; Purpose:    Copy a record to a record image, e.g. to change a field with RecordUpdate.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: RecNo.
;             Arg3: -> Record image.
; Return:     eax = Error code.

RecordImage proc uses xbx xdi pTable:POINTER, dRecNo:DWORD, pImage:POINTER
  mov xbx, pTable
  OCall [xbx].$Obj(DB_Table).Records::DB_RecordCache.Get, dRecNo
  .if eax == OBJ_OK
    lea xdi, [xcx].$Obj(DB_Record).Buffer
    movzx ebx, [xbx].$Obj(DB_Table).Descriptor.wRecordLen
    invoke MemClone, pImage, xdi, ebx
    xor eax, eax
  .endif
  ret
RecordImage endp

; --------------------------------------------------------------------------------------------------
; Procedure:  FolderClear
; Purpose:    Delete the files of a folder (not recursive), then the folder itself if it is empty.
; Arguments:  Arg1: -> Folder name with a trailing backslash.
; Return:     Nothing.

FolderClear proc pFolder:POINTER
  local Fd:WIN32_FIND_DATA, cPath[MAX_PATH]:CHR, hFind:HANDLE

  invoke StrCopy, addr cPath, pFolder
  invoke StrCat, addr cPath, $OfsCStr("*.*")
  invoke FindFirstFile, addr cPath, addr Fd
  .if xax != INVALID_HANDLE_VALUE
    mov hFind, xax
    .repeat
      .ifBitClr Fd.dwFileAttributes, FILE_ATTRIBUTE_DIRECTORY
        invoke StrCopy, addr cPath, pFolder
        invoke StrCat, addr cPath, addr Fd.cFileName
        invoke DeleteFile, addr cPath
      .endif
      invoke FindNextFile, hFind, addr Fd
    .until eax == FALSE
    invoke FindClose, hFind
  .endif
  invoke RemoveDirectory, pFolder
  ret
FolderClear endp

; --------------------------------------------------------------------------------------------------
; Procedure:  FilterRecNo
; Purpose:    DB_Join.Filter callback: keep the rows whose column 0 holds a given record.
; Arguments:  Arg1: -> DB_Join.
;             Arg2: Row.
;             Arg3: RecNo of the table of column 0.
; Return:     eax = TRUE to keep the row.

FilterRecNo proc pJoin:POINTER, dRow:DWORD, xRecNo:XWORD
  OCall pJoin::DB_Join.RecNoAt, dRow, 0
  .if eax == DWORD ptr xRecNo
    mov eax, TRUE
  .else
    xor eax, eax
  .endif
  ret
FilterRecNo endp


; ==================================================================================================
;    ListView helpers
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Procedure:  LvAddCol
; Purpose:    Append a column to a report ListView.
; Arguments:  Arg1: Dialog HANDLE (to convert dialog units).
;             Arg2: ListView HANDLE.
;             Arg3: Column index.
;             Arg4: Width in dialog units.
;             Arg5: -> Title.
;             Arg6: LVCFMT_LEFT or LVCFMT_RIGHT.
; Return:     Nothing.

LvAddCol proc hDlg:HWND, hLv:HWND, dIndex:DWORD, dWidth:DWORD, pTitle:PSTRING, dFormat:DWORD
  local Rct:RECT, Col:LVCOLUMN

  m2m Rct.left, dWidth, eax
  m2z Rct.top
  m2z Rct.right
  m2z Rct.bottom
  invoke MapDialogRect, hDlg, addr Rct
  mov Col.mask_, LVCF_FMT or LVCF_WIDTH or LVCF_TEXT or LVCF_SUBITEM
  m2m Col.fmt, dFormat, eax
  m2m Col.cx_, Rct.left, eax
  m2m Col.pszText, pTitle, xax
  m2m Col.iSubItem, dIndex, eax
  invoke SendMessage, hLv, LVM_INSERTCOLUMN, dIndex, addr Col
  ret
LvAddCol endp

; --------------------------------------------------------------------------------------------------
; Procedure:  LvAddRow
; Purpose:    Append a row to a ListView.
; Arguments:  Arg1: ListView HANDLE.
;             Arg2: Row parameter (RecNo).
;             Arg3: -> Text of the first column.
; Return:     eax = Row index.

LvAddRow proc hLv:HWND, dParam:DWORD, pText:PSTRING
  local Itm:LVITEM

  mov Itm.mask_, LVIF_TEXT or LVIF_PARAM
  mov Itm.iItem, 7FFFFFFFh                              ;Append
  m2z Itm.iSubItem
  m2m Itm.pszText, pText, xax
  mov eax, dParam
  mov Itm.lParam, xax
  invoke SendMessage, hLv, LVM_INSERTITEM, 0, addr Itm
  ret
LvAddRow endp

; --------------------------------------------------------------------------------------------------
; Procedure:  LvSetText
; Purpose:    Set the text of a cell.
; Arguments:  Arg1: ListView HANDLE.
;             Arg2: Row index.
;             Arg3: Column index.
;             Arg4: -> Text.
; Return:     Nothing.

LvSetText proc hLv:HWND, dRow:DWORD, dCol:DWORD, pText:PSTRING
  local Itm:LVITEM

  m2m Itm.iSubItem, dCol, eax
  m2m Itm.pszText, pText, xax
  invoke SendMessage, hLv, LVM_SETITEMTEXT, dRow, addr Itm
  ret
LvSetText endp

; --------------------------------------------------------------------------------------------------
; Procedure:  LvSetNum
; Purpose:    Set the text of a cell to an unsigned number.
; Arguments:  Arg1: ListView HANDLE.
;             Arg2: Row index.
;             Arg3: Column index.
;             Arg4: Number.
; Return:     Nothing.

LvSetNum proc hLv:HWND, dRow:DWORD, dCol:DWORD, dNumber:DWORD
  local cText[16]:CHR

  invoke wsprintf, addr cText, $OfsCStr("%u"), dNumber
  invoke LvSetText, hLv, dRow, dCol, addr cText
  ret
LvSetNum endp

; --------------------------------------------------------------------------------------------------
; Procedure:  LvSelParam
; Purpose:    Return the parameter (RecNo) of the selected row.
; Arguments:  Arg1: ListView HANDLE.
; Return:     eax = RecNo, 0 if nothing is selected.

LvSelParam proc hLv:HWND
  local Itm:LVITEM

  invoke SendMessage, hLv, LVM_GETNEXTITEM, -1, LVNI_SELECTED
  .if eax == -1
    xor eax, eax
  .else
    mov Itm.iItem, eax
    mov Itm.mask_, LVIF_PARAM
    m2z Itm.iSubItem
    invoke SendMessage, hLv, LVM_GETITEM, 0, addr Itm
    mov xax, Itm.lParam
  .endif
  ret
LvSelParam endp

; --------------------------------------------------------------------------------------------------
; Procedure:  LvSelect
; Purpose:    Select the row with a parameter (RecNo) or the first row if there is none.
; Arguments:  Arg1: ListView HANDLE.
;             Arg2: RecNo.
; Return:     Nothing.

LvSelect proc hLv:HWND, dParam:DWORD
  local Fi:LVFINDINFO, Itm:LVITEM, dIndex:DWORD

  mov Fi.flags, LVFI_PARAM
  mov eax, dParam
  mov Fi.lParam, xax
  invoke SendMessage, hLv, LVM_FINDITEM, -1, addr Fi
  .if eax == -1
    invoke SendMessage, hLv, LVM_GETITEMCOUNT, 0, 0
    test eax, eax
    jz @@Exit
    xor eax, eax
  .endif
  mov dIndex, eax
  mov Itm.stateMask, LVIS_SELECTED or LVIS_FOCUSED
  mov Itm.state, LVIS_SELECTED or LVIS_FOCUSED
  invoke SendMessage, hLv, LVM_SETITEMSTATE, dIndex, addr Itm
  invoke SendMessage, hLv, LVM_ENSUREVISIBLE, dIndex, FALSE
@@Exit:
  ret
LvSelect endp

; --------------------------------------------------------------------------------------------------
; Procedure:  KeySeek
; Purpose:    Find a record with the index of a field.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: Field number. The field must have an index.
;             Arg3: -> Key with the length of the field (text padded with blanks).
; Return:     eax = RecNo, 0 if not found.

KeySeek proc uses xbx pTable:POINTER, dFieldNo:DWORD, pKey:POINTER
  mov xbx, pTable
  OCall [xbx].$Obj(DB_Table).Fields::Collection.ItemAt, dFieldNo
  mov xbx, [xax].$Obj(DB_Field).pIndex
  OCall xbx::DB_Index.Seek, pKey
  ret
KeySeek endp

; --------------------------------------------------------------------------------------------------
; Procedure:  ErrName
; Purpose:    Return the symbol name of an error code.
; Arguments:  Arg1: Error code.
; Return:     xax -> Name. Unknown codes are written as hex number to a static buffer.

.data?
align @WordSize
cErrUnknown   CHR   32 dup (?)
.code

ErrName proc dCode:DWORD
  lea xax, ErrNames
  mov ecx, ERR_NAME_COUNT
  mov edx, dCode
  .while ecx != 0
    .if [xax].ERR_NAME.dErrorCode == edx
      mov xax, [xax].ERR_NAME.pName
      ret
    .endif
    add xax, sizeof(ERR_NAME)
    dec ecx
  .endw
  invoke wsprintf, offset cErrUnknown, $OfsCStr("error %08Xh"), dCode
  lea xax, cErrUnknown
  ret
ErrName endp
