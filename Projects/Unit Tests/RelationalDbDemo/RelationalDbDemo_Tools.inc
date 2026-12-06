; ==================================================================================================
; Title:      RelationalDbDemo_Tools.inc
; Author:     G. Friedrich
; Version:    See RelationalDbDemo.asm
; Purpose:    Record helpers and output methods of the demo.
; Notes:      A record image has the layout of DB_Record.Buffer (deletion mark + fields). It is
;             filled with default values by DB_Database.ImageInit, completed with FieldPutA or
;             FieldPutD and passed to DB_Database.RecordInsert or RecordUpdate.
; ==================================================================================================


.code
; ==================================================================================================
;    Record helpers
; ==================================================================================================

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
; Procedure:  FieldLength
; Purpose:    Return the length of a field in bytes.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: Field number.
; Return:     eax = Length.

FieldLength proc uses xbx pTable:POINTER, dFieldNo:DWORD
  mov xbx, pTable
  OCall [xbx].$Obj(DB_Table).Fields::Collection.ItemAt, dFieldNo
  movzx eax, [xax].$Obj(DB_Field).Descriptor.bLength
  ret
FieldLength endp

; --------------------------------------------------------------------------------------------------
; Procedure:  FieldPutA
; Purpose:    Write an ANSI text to a field of a record image.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: -> Record image.
;             Arg3: Field number.
;             Arg4: -> ANSI string.
; Return:     Nothing.

FieldPutA proc uses xbx pTable:POINTER, pImage:POINTER, dFieldNo:DWORD, pTextA:POINTER
  invoke FieldLength, pTable, dFieldNo
  mov ebx, eax
  invoke DbRecField, pTable, pImage, dFieldNo
  invoke PadCopyA, xax, pTextA, ebx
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
  invoke DbRecField, pTable, pImage, dFieldNo
  mov ecx, dValue
  mov [xax], ecx
  ret
FieldPutD endp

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
; Purpose:    Read an ANSI text field of a record as a zero terminated string without the trailing
;             blanks.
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
; Procedure:  KeySeekD / KeySeekA
; Purpose:    Find a record with the index of a field.
; Arguments:  Arg1: -> DB_Table.
;             Arg2: Field number. The field must have an index.
;             Arg3: Key value / -> ANSI key text.
; Return:     eax = RecNo, 0 if not found.

KeySeekD proc uses xbx pTable:POINTER, dFieldNo:DWORD, dValue:DWORD
  local dKey:DWORD

  m2m dKey, dValue, eax
  mov xbx, pTable
  OCall [xbx].$Obj(DB_Table).Fields::Collection.ItemAt, dFieldNo
  mov xbx, [xax].$Obj(DB_Field).pIndex
  OCall xbx::DB_Index.Seek, addr dKey
  ret
KeySeekD endp

KeySeekA proc uses xbx pTable:POINTER, dFieldNo:DWORD, pTextA:POINTER
  local bKey[DB_INDEX_KEY_SIZE_MAX]:BYTE

  invoke FieldLength, pTable, dFieldNo
  invoke PadCopyA, addr bKey, pTextA, eax
  mov xbx, pTable
  OCall [xbx].$Obj(DB_Table).Fields::Collection.ItemAt, dFieldNo
  mov xbx, [xax].$Obj(DB_Field).pIndex
  OCall xbx::DB_Index.Seek, addr bKey
  ret
KeySeekA endp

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
    OCall pTable::DB_Table.Deleted?, ebx                ;eax = Error code, ecx = TRUE if deleted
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


; ==================================================================================================
;    Application implementation: inserts
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.InsCustomer
; Purpose:    Insert a customer. The ID is assigned by the table.
; Arguments:  Arg1: -> ANSI name.
;             Arg2: -> ANSI email.
; Return:     eax = Error code.

Method Application.InsCustomer, uses xsi, pNameA:PSTRINGA, pEmailA:PSTRINGA
  local bImage[IMAGE_SIZE]:BYTE

  SetObject xsi
  OCall [xsi].pDb::DB_Database.ImageInit, [xsi].pCust, addr bImage
  invoke FieldPutA, [xsi].pCust, addr bImage, CUST_NAME, pNameA
  invoke FieldPutA, [xsi].pCust, addr bImage, CUST_EMAIL, pEmailA
  OCall [xsi].pDb::DB_Database.RecordInsert, [xsi].pCust, addr bImage
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.InsItem
; Purpose:    Insert an order item. The ID is assigned by the table.
; Arguments:  Arg1: Order ID.
;             Arg2: -> ANSI product code.
;             Arg3: Quantity.
; Return:     eax = Error code.

Method Application.InsItem, uses xsi, dOrderID:DWORD, pCodeA:PSTRINGA, dQuantity:DWORD
  local bImage[IMAGE_SIZE]:BYTE

  SetObject xsi
  OCall [xsi].pDb::DB_Database.ImageInit, [xsi].pItem, addr bImage
  invoke FieldPutD, [xsi].pItem, addr bImage, ITEM_ORDERID, dOrderID
  invoke FieldPutA, [xsi].pItem, addr bImage, ITEM_PRODUCT, pCodeA
  invoke FieldPutD, [xsi].pItem, addr bImage, ITEM_QTY, dQuantity
  OCall [xsi].pDb::DB_Database.RecordInsert, [xsi].pItem, addr bImage
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.InsOrder
; Purpose:    Insert an order. The ID is assigned by the table.
; Arguments:  Arg1: Customer ID.
;             Arg2: Amount.
; Return:     eax = Error code.

Method Application.InsOrder, uses xsi, dCustomerID:DWORD, dAmount:DWORD
  local bImage[IMAGE_SIZE]:BYTE

  SetObject xsi
  OCall [xsi].pDb::DB_Database.ImageInit, [xsi].pOrd, addr bImage
  invoke FieldPutD, [xsi].pOrd, addr bImage, ORD_CUSTID, dCustomerID
  invoke FieldPutD, [xsi].pOrd, addr bImage, ORD_AMOUNT, dAmount
  OCall [xsi].pDb::DB_Database.RecordInsert, [xsi].pOrd, addr bImage
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.InsProduct
; Purpose:    Insert a product. Its primary key is the product code.
; Arguments:  Arg1: -> ANSI product code.
;             Arg2: -> ANSI name.
;             Arg3: Price.
; Return:     eax = Error code.

Method Application.InsProduct, uses xsi, pCodeA:PSTRINGA, pNameA:PSTRINGA, dPrice:DWORD
  local bImage[IMAGE_SIZE]:BYTE

  SetObject xsi
  OCall [xsi].pDb::DB_Database.ImageInit, [xsi].pProd, addr bImage
  invoke FieldPutA, [xsi].pProd, addr bImage, PROD_CODE, pCodeA
  invoke FieldPutA, [xsi].pProd, addr bImage, PROD_NAME, pNameA
  invoke FieldPutD, [xsi].pProd, addr bImage, PROD_PRICE, dPrice
  OCall [xsi].pDb::DB_Database.RecordInsert, [xsi].pProd, addr bImage
MethodEnd


; ==================================================================================================
;    Application implementation: tables
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.GetTables
; Purpose:    Get the table objects of the open database by name.
; Arguments:  None.
; Return:     eax = TRUE if all tables were found.

Method Application.GetTables, uses xsi
  SetObject xsi
  OCall [xsi].pDb::DB_Database.TableGet, $OfsCStr("Customers")
  mov [xsi].pCust, xax
  OCall [xsi].pDb::DB_Database.TableGet, $OfsCStr("Products")
  mov [xsi].pProd, xax
  OCall [xsi].pDb::DB_Database.TableGet, $OfsCStr("Orders")
  mov [xsi].pOrd, xax
  OCall [xsi].pDb::DB_Database.TableGet, $OfsCStr("OrderItems")
  mov [xsi].pItem, xax
  .if [xsi].pCust != NULL && [xsi].pProd != NULL && [xsi].pOrd != NULL && [xsi].pItem != NULL
    mov eax, TRUE
  .else
    xor eax, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.TableNew
; Purpose:    Create an empty table file in the database folder. It is not part of the database
;             until DB_Database.TableAdd is called, which also takes the ownership.
; Arguments:  Arg1: -> File name.
; Return:     xax -> DB_Table.

Method Application.TableNew, uses xbx xsi, pFileName:PSTRING
  local cPath[MAX_PATH]:CHR

  SetObject xsi
  OCall [xsi].pDb::DB_Database.MakePath, addr cPath, pFileName
  New DB_Table
  mov xbx, xax
  OCall xbx::DB_Table.Init, NULL, offset AppSetup
  OCall xbx::DB_Table.New, addr cPath, TRUE
  mov xax, xbx
MethodEnd


; ==================================================================================================
;    Application implementation: output
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.CheckCode
; Purpose:    Print the result of an operation with the symbol name of its error code.
; Arguments:  Arg1: -> Description.
;             Arg2: Error code.
;             Arg3: Expected error code.
; Return:     Nothing.

Method Application.CheckCode, uses xbx xdi xsi, pText:PSTRING, dCode:DWORD, dExpected:DWORD
  SetObject xsi
  lea xdi, ErrNames
  mov ebx, ERR_NAME_COUNT
  mov eax, dCode
  .while ebx != 0 && [xdi].ERR_NAME.dErrorCode != eax
    add xdi, sizeof(ERR_NAME)
    dec ebx
  .endw
  .if ebx != 0
    Say "  %-54s %s", pText, [xdi].ERR_NAME.pName
  .else
    Say "  %-54s Error %08Xh", pText, dCode
  .endif
  mov eax, dCode
  .if eax != dExpected
    inc [xsi].dUnexpected
    Say "  ^^^ UNEXPECTED, expected error code: %08Xh", dExpected
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.CheckCount
; Purpose:    Print a number and compare it with the expected one.
; Arguments:  Arg1: -> Description.
;             Arg2: Number.
;             Arg3: Expected number.
; Return:     Nothing.

Method Application.CheckCount, uses xsi, pText:PSTRING, dCount:DWORD, dExpected:DWORD
  SetObject xsi
  Say "    %s: %u", pText, dCount
  mov eax, dCount
  .if eax != dExpected
    inc [xsi].dUnexpected
    Say "  ^^^ UNEXPECTED, expected: %u", dExpected
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FileOpen
; Purpose:    Create an empty demo folder and the output file.
; Arguments:  None.
; Return:     Nothing.

Method Application.FileOpen, uses xsi
  local cPath[MAX_PATH]:CHR

  SetObject xsi
  invoke GetTempPath, MAX_PATH, offset cDemoDir
  invoke StrCat, offset cDemoDir, $OfsCStr("RelationalDbDemo\")
  invoke StrCopy, offset cShopDir, offset cDemoDir
  invoke StrCat, offset cShopDir, $OfsCStr("ShopDb\")
  invoke FolderClear, offset cShopDir
  invoke FolderClear, offset cDemoDir
  invoke CreateDirectory, offset cDemoDir, NULL
  invoke StrCopy, addr cPath, offset cDemoDir
  invoke StrCat, addr cPath, $OfsCStr("demo_output.txt")
  invoke CreateFile, addr cPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, \
                     FILE_ATTRIBUTE_NORMAL, NULL
  mov [xsi].hFile, xax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.LineOut
; Purpose:    Write a line to the console (or the redirected standard output) and to the output file.
; Arguments:  Arg1: -> Text.
; Return:     Nothing.
; Note:       Files and pipes receive ANSI text.

Method Application.LineOut, uses xbx xsi, pText:PSTRING
  local bLine[LINE_SIZE + 2]:CHRA, dWritten:DWORD

  SetObject xsi
  invoke wsprintfA, addr bLine, $OfsCStrA("%S", 13, 10), pText   ;S = other string type (WIDE here)
  mov ebx, eax
  .if [xsi].hFile != INVALID_HANDLE_VALUE
    invoke WriteFile, [xsi].hFile, addr bLine, ebx, addr dWritten, NULL
  .endif
  .ifBitSet [xsi].dFlags, CAF_REDIRECTED
    invoke WriteFile, [xsi].hOutput, addr bLine, ebx, addr dWritten, NULL
  .else
    OCall xsi.PrintLn, pText
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.PrintOrders
; Purpose:    Print customer name, order ID and amount of each row of a join.
; Arguments:  Arg1: -> DB_Join. Column 0 = Customers, column 1 = Orders.
; Return:     Nothing.

Method Application.PrintOrders, uses xbx xdi xsi, pJoin:$ObjPtr(DB_Join)
  local dCount:DWORD, dOrder:DWORD, dAmount:DWORD, cName[TEXT_SIZE]:CHR

  SetObject xsi
  Say "    Customer   Order  Amount"
  OCall pJoin::DB_Join.GetCount
  mov dCount, eax
  xor ebx, ebx
  .while ebx < dCount
    OCall pJoin::DB_Join.RecNoAt, ebx, 0
    invoke FieldGetS, [xsi].pCust, eax, CUST_NAME, addr cName
    OCall pJoin::DB_Join.RecNoAt, ebx, 1
    .if eax == 0                                        ;Left join: customer without orders
      Say "    %-10s     -       -", addr cName
    .else
      mov edi, eax
      invoke FieldGetD, [xsi].pOrd, edi, ORD_ID
      mov dOrder, eax
      invoke FieldGetD, [xsi].pOrd, edi, ORD_AMOUNT
      mov dAmount, eax
      Say "    %-10s %5u %7u", addr cName, dOrder, dAmount
    .endif
    inc ebx
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Title
; Purpose:    Print a section title.
; Arguments:  Arg1: -> Text.
; Return:     Nothing.

Method Application.Title, uses xsi, pText:PSTRING
  SetObject xsi
  Say " "
  Say "=== %s ===", pText
MethodEnd
