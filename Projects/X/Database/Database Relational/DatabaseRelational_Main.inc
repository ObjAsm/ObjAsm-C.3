; ==================================================================================================
; Title:      DatabaseRelational_Main.inc
; Author:     G. Friedrich
; Version:    See DatabaseRelational.asm
; Purpose:    Application object of the relational database example.
;
;             Database schema:
;
;               Customers (ID+, NAME, EMAIL)
;                  ^
;                  | CustOrders: delete cascade, update cascade
;                  |
;               Orders (ID+, CUST_ID, AMOUNT)         Products (CODE, NAME, PRICE)
;                  ^                                     ^
;                  | OrdItems: delete cascade,           | ProdItems: delete restrict,
;                  |           update cascade            |            update cascade
;                  |                                     |
;               OrderItems (ID+, ORDER_ID, PRODUCT, QTY)-+
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Dialog application that shows and changes the tables of a DB_Database.

Object Application,, DlgApp
  RedefineMethod    Done
  RedefineMethod    Init

  VirtualEvent      OnCommand,      WM_COMMAND
  VirtualEvent      OnNotify,       WM_NOTIFY

  StaticMethod      DbCreate                            ;Schema and sample data
  StaticMethod      DbOpen                              ;Open or create
  StaticMethod      DbReset                             ;Delete and create again
  StaticMethod      GetTables
  StaticMethod      TableNew,       PSTRING                   ;-> File name

  StaticMethod      InsCustomer,    PSTRINGA, PSTRINGA        ;-> Name, -> Email
  StaticMethod      InsItem,        DWORD, DWORD, DWORD       ;Order ID, Product RecNo, Quantity
  StaticMethod      InsItemCode,    DWORD, PSTRINGA, DWORD    ;Order ID, -> Product code, Quantity
  StaticMethod      InsOrder,       DWORD, DWORD              ;Customer ID, Amount
  StaticMethod      InsProduct,     PSTRINGA, PSTRINGA, DWORD ;-> Code, -> Name, Price
  StaticMethod      AmountUpdate,   DWORD                     ;Order RecNo
  StaticMethod      TxLeave,        DWORD, DWORD              ;Outer level, Result

  StaticMethod      CustAdd
  StaticMethod      CustDelete
  StaticMethod      OrderAdd
  StaticMethod      OrderDelete
  StaticMethod      ItemAdd
  StaticMethod      ItemDelete
  StaticMethod      ProdAdd
  StaticMethod      ProdDelete
  StaticMethod      ProdCode
  StaticMethod      ProdShow
  StaticMethod      TxBegin
  StaticMethod      TxCommit
  StaticMethod      TxRollback
  StaticMethod      RefusalTests
  StaticMethod      ValidateAll

  StaticMethod      FillCustomers,  DWORD               ;RecNo to select
  StaticMethod      FillItems,      DWORD
  StaticMethod      FillOrders,     DWORD
  StaticMethod      FillProducts,   DWORD
  StaticMethod      RefreshAll
  StaticMethod      ShowTx

  StaticMethod      Expect,         PSTRING, DWORD, DWORD ;-> Text, Error code, Expected code
  StaticMethod      LogLine,        PSTRING
  StaticMethod      Report,         PSTRING, DWORD        ;-> Text, Error code

  DefineVariable    pDb,            $ObjPtr(DB_Database),   NULL
  DefineVariable    pCust,          $ObjPtr(DB_Table),      NULL    ;Tables are owned by pDb
  DefineVariable    pProd,          $ObjPtr(DB_Table),      NULL
  DefineVariable    pOrd,           $ObjPtr(DB_Table),      NULL
  DefineVariable    pItem,          $ObjPtr(DB_Table),      NULL
  DefineVariable    hLvCust,        HWND,                   0
  DefineVariable    hLvOrd,         HWND,                   0
  DefineVariable    hLvItem,        HWND,                   0
  DefineVariable    hLvProd,        HWND,                   0
  DefineVariable    hCboProd,       HWND,                   0
  DefineVariable    hLog,           HWND,                   0
  DefineVariable    dFilling,       DWORD,                  FALSE   ;Ignore selection changes
  DefineVariable    dTxShown,       DWORD,                  0       ;Last shown transaction level
  DefineVariable    dTxEndAsked,    DWORD,                  FALSE   ;Commit or Rollback clicked
ObjectEnd


.code
; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Close the database and finalize the application object.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  .if [xsi].pDb != NULL
    OCall [xsi].pDb::DB_Database.Close                  ;Rolls back an open transaction
    Destroy [xsi].pDb
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Create the dialog, open or create the database and show it.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xbx xdi xsi
  SetObject xsi
  ACall xsi.Init
  invoke CreateDialogParam, hInstance, IDD_DLG_MAIN, 0, $MethodAddr(DlgApp.WndProc), xsi
  .if [xsi].hWnd == 0
    ExitMethod
  .endif
  invoke LoadIcon, hInstance, $OfsCStr("ICON_APP")
  mov xbx, xax
  invoke SendMessage, [xsi].hWnd, WM_SETICON, ICON_BIG, xbx
  invoke SendMessage, [xsi].hWnd, WM_SETICON, ICON_SMALL, xbx

  mov xbx, [xsi].hWnd
  invoke GetDlgItem, xbx, IDC_LST_LOG
  mov [xsi].hLog, xax
  invoke GetDlgItem, xbx, IDC_CBO_IPROD
  mov [xsi].hCboProd, xax

  ;ListView columns. Widths are in dialog units.
  invoke GetDlgItem, xbx, IDC_LV_CUST
  mov [xsi].hLvCust, xax
  mov xdi, xax
  invoke SendMessage, xdi, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT or LVS_EX_GRIDLINES
  invoke LvAddCol, xbx, xdi, 0, 24, $OfsCStr("ID"), LVCFMT_LEFT
  invoke LvAddCol, xbx, xdi, 1, 60, $OfsCStr("Name"), LVCFMT_LEFT
  invoke LvAddCol, xbx, xdi, 2, 106, $OfsCStr("Email"), LVCFMT_LEFT

  invoke GetDlgItem, xbx, IDC_LV_ORD
  mov [xsi].hLvOrd, xax
  mov xdi, xax
  invoke SendMessage, xdi, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT or LVS_EX_GRIDLINES
  invoke LvAddCol, xbx, xdi, 0, 40, $OfsCStr("Order"), LVCFMT_LEFT
  invoke LvAddCol, xbx, xdi, 1, 50, $OfsCStr("Amount"), LVCFMT_RIGHT
  invoke LvAddCol, xbx, xdi, 2, 76, $OfsCStr("Customer"), LVCFMT_LEFT

  invoke GetDlgItem, xbx, IDC_LV_ITEM
  mov [xsi].hLvItem, xax
  mov xdi, xax
  invoke SendMessage, xdi, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT or LVS_EX_GRIDLINES
  invoke LvAddCol, xbx, xdi, 0, 24, $OfsCStr("Item"), LVCFMT_LEFT
  invoke LvAddCol, xbx, xdi, 1, 36, $OfsCStr("Code"), LVCFMT_LEFT
  invoke LvAddCol, xbx, xdi, 2, 64, $OfsCStr("Product"), LVCFMT_LEFT
  invoke LvAddCol, xbx, xdi, 3, 26, $OfsCStr("Qty"), LVCFMT_RIGHT
  invoke LvAddCol, xbx, xdi, 4, 32, $OfsCStr("Price"), LVCFMT_RIGHT
  invoke LvAddCol, xbx, xdi, 5, 34, $OfsCStr("Total"), LVCFMT_RIGHT

  invoke GetDlgItem, xbx, IDC_LV_PROD
  mov [xsi].hLvProd, xax
  mov xdi, xax
  invoke SendMessage, xdi, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT or LVS_EX_GRIDLINES
  invoke LvAddCol, xbx, xdi, 0, 40, $OfsCStr("Code"), LVCFMT_LEFT
  invoke LvAddCol, xbx, xdi, 1, 100, $OfsCStr("Name"), LVCFMT_LEFT
  invoke LvAddCol, xbx, xdi, 2, 50, $OfsCStr("Price"), LVCFMT_RIGHT

  invoke SetDlgItemInt, xbx, IDC_EDT_IQTY, 1, FALSE

  OCall xsi.DbOpen
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnCommand
; Purpose:    Event procedure for WM_COMMAND: buttons and IDCANCEL (Esc, close box).
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = TRUE if handled, otherwise FALSE.

Method Application.OnCommand, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  mov ecx, eax
  shr ecx, 16
  .if ecx != BN_CLICKED
    xor eax, eax
    ExitMethod
  .endif
  movzx eax, ax
  .if eax == IDCANCEL
    invoke DestroyWindow, [xsi].hWnd
  .elseif eax == IDC_BTN_CADD
    OCall xsi.CustAdd
  .elseif eax == IDC_BTN_CDEL
    OCall xsi.CustDelete
  .elseif eax == IDC_BTN_OADD
    OCall xsi.OrderAdd
  .elseif eax == IDC_BTN_ODEL
    OCall xsi.OrderDelete
  .elseif eax == IDC_BTN_IADD
    OCall xsi.ItemAdd
  .elseif eax == IDC_BTN_IDEL
    OCall xsi.ItemDelete
  .elseif eax == IDC_BTN_PADD
    OCall xsi.ProdAdd
  .elseif eax == IDC_BTN_PDEL
    OCall xsi.ProdDelete
  .elseif eax == IDC_BTN_PCODE
    OCall xsi.ProdCode
  .elseif eax == IDC_BTN_TBEGIN
    OCall xsi.TxBegin
  .elseif eax == IDC_BTN_TCOMMIT
    OCall xsi.TxCommit
  .elseif eax == IDC_BTN_TROLLBACK
    OCall xsi.TxRollback
  .elseif eax == IDC_BTN_TESTS
    OCall xsi.RefusalTests
  .elseif eax == IDC_BTN_VALIDATE
    OCall xsi.ValidateAll
  .elseif eax == IDC_BTN_RESET
    OCall xsi.DbReset
  .else
    xor eax, eax
    ExitMethod
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnNotify
; Purpose:    Event procedure for WM_NOTIFY: follow the selection of the ListViews.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = FALSE.

Method Application.OnNotify, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xbx, lParam
  .if [xsi].dFilling == FALSE && [xbx].NMHDR.code == LVN_ITEMCHANGED
    .ifBitSet [xbx].NMLISTVIEW.uChanged, LVIF_STATE
      .ifBitSet [xbx].NMLISTVIEW.uNewState, LVIS_SELECTED
        .ifBitClr [xbx].NMLISTVIEW.uOldState, LVIS_SELECTED
          mov xax, [xbx].NMHDR.idFrom
          .if eax == IDC_LV_CUST
            OCall xsi.FillOrders, 0
            OCall xsi.FillItems, 0
          .elseif eax == IDC_LV_ORD
            OCall xsi.FillItems, 0
          .elseif eax == IDC_LV_PROD
            OCall xsi.ProdShow
          .endif
        .endif
      .endif
    .endif
  .endif
  xor eax, eax
MethodEnd


; ==================================================================================================
;    Database
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.DbOpen
; Purpose:    Open the database in %TEMP%\DatabaseRelational\ShopDb or create it with sample data.
; Arguments:  None.
; Return:     Nothing.

Method Application.DbOpen, uses xsi
  local cPath[MAX_PATH]:CHR

  SetObject xsi
  invoke GetTempPath, MAX_PATH, offset cBaseDir
  invoke StrCat, offset cBaseDir, $OfsCStr("DatabaseRelational\")
  invoke CreateDirectory, offset cBaseDir, NULL
  invoke StrCopy, offset cShopDir, offset cBaseDir
  invoke StrCat, offset cShopDir, $OfsCStr("ShopDb\")
  Say "Database folder: %s", offset cShopDir

  New DB_Database
  mov [xsi].pDb, xax
  OCall [xsi].pDb::DB_Database.Init, NULL, offset AppSetup

  invoke StrCopy, addr cPath, offset cShopDir
  invoke StrCat, addr cPath, $OfsCStr(DB_CATALOG_FILE)
  invoke PathFileExists, addr cPath
  .if eax != FALSE
    ;Tables, indexes, keys and relations are restored from the catalog. A journal left by a crash
    ;is rolled back.
    OCall [xsi].pDb::DB_Database.Open, offset cShopDir
    OCall xsi.Report, $OfsCStr("Open the database"), eax
    .if eax == OBJ_OK
      OCall xsi.GetTables
      .if eax != FALSE
        ExitMethod
      .endif
      Say "A table is missing in the catalog. The database is created again."
    .endif
    OCall [xsi].pDb::DB_Database.Close
    invoke FolderClear, offset cShopDir
  .endif
  OCall xsi.DbCreate
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DbReset
; Purpose:    Delete the database and create it again with the sample data.
; Arguments:  None.
; Return:     Nothing.

Method Application.DbReset, uses xsi
  SetObject xsi
  OCall [xsi].pDb::DB_Database.Close                    ;Rolls back an open transaction
  m2z [xsi].pCust
  m2z [xsi].pProd
  m2z [xsi].pOrd
  m2z [xsi].pItem
  invoke FolderClear, offset cShopDir
  Say " "
  Say "Reset: the database folder was deleted."
  OCall xsi.DbCreate
  m2z [xsi].dTxShown
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DbCreate
; Purpose:    Create the database with its tables, keys, indexes, relations and sample data. All
;             definitions are stored in the catalog (SYS_CAT.dbf) of the database folder.
; Arguments:  None.
; Return:     eax = Error code.

Method Application.DbCreate, uses xbx xdi xsi
  SetObject xsi
  OCall [xsi].pDb::DB_Database.Create, offset cShopDir
  .if eax != OBJ_OK
    OCall xsi.Report, $OfsCStr("Create the database"), eax
    ExitMethod
  .endif

  ;Create each table file first, then register it in the catalog. ebx collects the error codes.
  OCall xsi.TableNew, $OfsCStr("Customers.dbf")
  mov [xsi].pCust, xax
  OCall [xsi].pCust::DB_Table.AppendField, $OfsCStrA("ID"), FDT_AUTOINC, 4, 0
  mov ebx, eax
  OCall [xsi].pCust::DB_Table.AppendField, $OfsCStrA("NAME"), FDT_CHAR_ANSI, 20, 0
  or ebx, eax
  OCall [xsi].pCust::DB_Table.AppendField, $OfsCStrA("EMAIL"), FDT_CHAR_ANSI, 24, 0
  or ebx, eax
  OCall [xsi].pDb::DB_Database.TableAdd, $OfsCStr("Customers"), $OfsCStr("Customers.dbf"), \
                                         [xsi].pCust
  or ebx, eax

  OCall xsi.TableNew, $OfsCStr("Products.dbf")
  mov [xsi].pProd, xax
  OCall [xsi].pProd::DB_Table.AppendField, $OfsCStrA("CODE"), FDT_CHAR_ANSI, 8, 0
  or ebx, eax
  OCall [xsi].pProd::DB_Table.AppendField, $OfsCStrA("NAME"), FDT_CHAR_ANSI, 16, 0
  or ebx, eax
  OCall [xsi].pProd::DB_Table.AppendField, $OfsCStrA("PRICE"), FDT_SDWORD, 4, 0
  or ebx, eax
  OCall [xsi].pDb::DB_Database.TableAdd, $OfsCStr("Products"), $OfsCStr("Products.dbf"), \
                                         [xsi].pProd
  or ebx, eax

  OCall xsi.TableNew, $OfsCStr("Orders.dbf")
  mov [xsi].pOrd, xax
  OCall [xsi].pOrd::DB_Table.AppendField, $OfsCStrA("ID"), FDT_AUTOINC, 4, 0
  or ebx, eax
  OCall [xsi].pOrd::DB_Table.AppendField, $OfsCStrA("CUST_ID"), FDT_SDWORD, 4, 0
  or ebx, eax
  OCall [xsi].pOrd::DB_Table.AppendField, $OfsCStrA("AMOUNT"), FDT_SDWORD, 4, 0
  or ebx, eax
  OCall [xsi].pDb::DB_Database.TableAdd, $OfsCStr("Orders"), $OfsCStr("Orders.dbf"), [xsi].pOrd
  or ebx, eax

  OCall xsi.TableNew, $OfsCStr("OrderItems.dbf")
  mov [xsi].pItem, xax
  OCall [xsi].pItem::DB_Table.AppendField, $OfsCStrA("ID"), FDT_AUTOINC, 4, 0
  or ebx, eax
  OCall [xsi].pItem::DB_Table.AppendField, $OfsCStrA("ORDER_ID"), FDT_SDWORD, 4, 0
  or ebx, eax
  OCall [xsi].pItem::DB_Table.AppendField, $OfsCStrA("PRODUCT"), FDT_CHAR_ANSI, 8, 0
  or ebx, eax
  OCall [xsi].pItem::DB_Table.AppendField, $OfsCStrA("QTY"), FDT_SDWORD, 4, 0
  or ebx, eax
  OCall [xsi].pDb::DB_Database.TableAdd, $OfsCStr("OrderItems"), $OfsCStr("OrderItems.dbf"), \
                                         [xsi].pItem
  or eax, ebx
  OCall xsi.Report, $OfsCStr("Create the database and its 4 tables"), eax
  .if eax != OBJ_OK
    ExitMethod
  .endif

  ;A key gets a unique index automatically
  OCall [xsi].pDb::DB_Database.KeyDeclare, [xsi].pCust, $OfsCStrA("ID"), DBKEY_PRIMARY
  mov ebx, eax
  OCall [xsi].pDb::DB_Database.KeyDeclare, [xsi].pProd, $OfsCStrA("CODE"), DBKEY_PRIMARY
  or ebx, eax
  OCall [xsi].pDb::DB_Database.KeyDeclare, [xsi].pOrd, $OfsCStrA("ID"), DBKEY_PRIMARY
  or ebx, eax
  OCall [xsi].pDb::DB_Database.KeyDeclare, [xsi].pItem, $OfsCStrA("ID"), DBKEY_PRIMARY
  or ebx, eax
  ;NULL = default index file name Table_FIELD.ndx
  OCall [xsi].pDb::DB_Database.IndexAdd, [xsi].pCust, $OfsCStrA("EMAIL"), NULL, TRUE
  or ebx, eax
  OCall [xsi].pDb::DB_Database.IndexAdd, [xsi].pProd, $OfsCStrA("PRICE"), NULL, FALSE
  or eax, ebx
  OCall xsi.Report, $OfsCStr("Declare 4 primary keys and the unique index on EMAIL"), eax
  .if eax != OBJ_OK
    ExitMethod
  .endif

  ;Name, parent table and key, child table and foreign key, ON DELETE, ON UPDATE, flags.
  ;The foreign key gets an index if it has none.
  OCall [xsi].pDb::DB_Database.RelationAdd, $OfsCStr("CustOrders"), \
                                            $OfsCStr("Customers"), $OfsCStrA("ID"), \
                                            $OfsCStr("Orders"), $OfsCStrA("CUST_ID"), \
                                            DB_RULE_CASCADE, DB_RULE_CASCADE, DBREL_REQUIRED
  mov ebx, eax
  OCall [xsi].pDb::DB_Database.RelationAdd, $OfsCStr("OrdItems"), \
                                            $OfsCStr("Orders"), $OfsCStrA("ID"), \
                                            $OfsCStr("OrderItems"), $OfsCStrA("ORDER_ID"), \
                                            DB_RULE_CASCADE, DB_RULE_CASCADE, DBREL_REQUIRED
  or ebx, eax
  OCall [xsi].pDb::DB_Database.RelationAdd, $OfsCStr("ProdItems"), \
                                            $OfsCStr("Products"), $OfsCStrA("CODE"), \
                                            $OfsCStr("OrderItems"), $OfsCStrA("PRODUCT"), \
                                            DB_RULE_RESTRICT, DB_RULE_CASCADE, DBREL_REQUIRED
  or eax, ebx
  OCall xsi.Report, $OfsCStr("Add the relations CustOrders, OrdItems and ProdItems"), eax
  .if eax != OBJ_OK
    ExitMethod
  .endif

  ;Sample data in one transaction
  OCall [xsi].pDb::DB_Database.BeginTransaction
  mov ebx, eax
  OCall xsi.InsProduct, $OfsCStrA("KB-01"), $OfsCStrA("Keyboard"), 45
  or ebx, eax
  OCall xsi.InsProduct, $OfsCStrA("MO-02"), $OfsCStrA("Mouse"), 19
  or ebx, eax
  OCall xsi.InsProduct, $OfsCStrA("MN-03"), $OfsCStrA("Monitor"), 249
  or ebx, eax
  OCall xsi.InsProduct, $OfsCStrA("CB-04"), $OfsCStrA("USB cable"), 8
  or ebx, eax
  OCall xsi.InsProduct, $OfsCStrA("HD-05"), $OfsCStrA("Headset"), 79
  or ebx, eax
  OCall xsi.InsProduct, $OfsCStrA("WC-06"), $OfsCStrA("Webcam"), 59
  or ebx, eax

  OCall xsi.InsCustomer, $OfsCStrA("Alice"), $OfsCStrA("alice@example.com")   ;ID 1
  or ebx, eax
  OCall xsi.InsCustomer, $OfsCStrA("Bob"), $OfsCStrA("bob@example.com")       ;ID 2
  or ebx, eax
  OCall xsi.InsCustomer, $OfsCStrA("Carol"), $OfsCStrA("carol@example.com")   ;ID 3
  or ebx, eax
  OCall xsi.InsCustomer, $OfsCStrA("Dave"), $OfsCStrA("dave@example.com")     ;ID 4
  or ebx, eax

  OCall xsi.InsOrder, 1, 0                              ;Order 1: Alice
  or ebx, eax
  OCall xsi.InsOrder, 1, 0                              ;Order 2: Alice
  or ebx, eax
  OCall xsi.InsOrder, 2, 0                              ;Order 3: Bob
  or ebx, eax
  OCall xsi.InsOrder, 2, 0                              ;Order 4: Bob
  or ebx, eax
  OCall xsi.InsOrder, 3, 0                              ;Order 5: Carol
  or ebx, eax

  OCall xsi.InsItemCode, 1, $OfsCStrA("KB-01"), 1
  or ebx, eax
  OCall xsi.InsItemCode, 1, $OfsCStrA("MN-03"), 1
  or ebx, eax
  OCall xsi.InsItemCode, 2, $OfsCStrA("MO-02"), 2
  or ebx, eax
  OCall xsi.InsItemCode, 3, $OfsCStrA("HD-05"), 1
  or ebx, eax
  OCall xsi.InsItemCode, 4, $OfsCStrA("MN-03"), 1
  or ebx, eax
  OCall xsi.InsItemCode, 4, $OfsCStrA("CB-04"), 2
  or ebx, eax
  OCall xsi.InsItemCode, 5, $OfsCStrA("KB-01"), 2
  or ebx, eax

  mov edi, 1                                            ;Order RecNo = ID here
  .while edi <= 5
    OCall xsi.AmountUpdate, edi
    or ebx, eax
    inc edi
  .endw

  mov xax, [xsi].pDb
  .if [xax].$Obj(DB_Database).dTxLevel != 0
    .if ebx == OBJ_OK
      OCall [xsi].pDb::DB_Database.Commit
      mov ebx, eax
    .else
      OCall [xsi].pDb::DB_Database.Rollback
    .endif
  .endif
  OCall xsi.Report, $OfsCStr("Insert the sample data in one transaction"), ebx
MethodEnd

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
;    Inserts through the front door of DB_Database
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
;             Arg2: Product RecNo.
;             Arg3: Quantity.
; Return:     eax = Error code.

Method Application.InsItem, uses xsi, dOrderID:DWORD, dProdRecNo:DWORD, dQuantity:DWORD
  local bImage[IMAGE_SIZE]:BYTE

  SetObject xsi
  OCall [xsi].pDb::DB_Database.ImageInit, [xsi].pItem, addr bImage
  invoke FieldPutD, [xsi].pItem, addr bImage, ITEM_ORDERID, dOrderID
  invoke FieldCopy, [xsi].pProd, dProdRecNo, PROD_CODE, [xsi].pItem, addr bImage, ITEM_PRODUCT
  invoke FieldPutD, [xsi].pItem, addr bImage, ITEM_QTY, dQuantity
  OCall [xsi].pDb::DB_Database.RecordInsert, [xsi].pItem, addr bImage
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.InsItemCode
; Purpose:    Insert an order item with a product code.
; Arguments:  Arg1: Order ID.
;             Arg2: -> ANSI product code.
;             Arg3: Quantity.
; Return:     eax = Error code.

Method Application.InsItemCode, uses xsi, dOrderID:DWORD, pCodeA:PSTRINGA, dQuantity:DWORD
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

; --------------------------------------------------------------------------------------------------
; Method:     Application.AmountUpdate
; Purpose:    Set the amount of an order to the sum of QTY * PRICE of its items. The items and their
;             prices come from a join Orders - OrderItems - Products.
; Arguments:  Arg1: Order RecNo.
; Return:     eax = Error code.

Method Application.AmountUpdate, uses xbx xdi xsi, dOrdRecNo:DWORD
  local pJoin:$ObjPtr(DB_Join), dCount:DWORD, dTotal:DWORD, dQty:DWORD
  local bImage[IMAGE_SIZE]:BYTE

  SetObject xsi
  New DB_Join
  mov pJoin, xax
  OCall pJoin::DB_Join.Init, NULL, [xsi].pDb
  OCall pJoin::DB_Join.From, [xsi].pOrd, NULL           ;Column 0 = Orders
  OCall pJoin::DB_Join.Filter, offset FilterRecNo, dOrdRecNo
  OCall pJoin::DB_Join.JoinOn, $OfsCStr("OrdItems"), DB_JOIN_INNER   ;Column 1 = OrderItems
  OCall pJoin::DB_Join.JoinOn, $OfsCStr("ProdItems"), DB_JOIN_INNER  ;Column 2 = Products
  OCall pJoin::DB_Join.GetCount
  mov dCount, eax
  m2z dTotal
  xor ebx, ebx
  .while ebx < dCount
    OCall pJoin::DB_Join.RecNoAt, ebx, 1
    invoke FieldGetD, [xsi].pItem, eax, ITEM_QTY
    mov dQty, eax
    OCall pJoin::DB_Join.RecNoAt, ebx, 2
    invoke FieldGetD, [xsi].pProd, eax, PROD_PRICE
    mul dQty
    add dTotal, eax
    inc ebx
  .endw
  Destroy pJoin

  invoke FieldGetD, [xsi].pOrd, dOrdRecNo, ORD_AMOUNT
  .if eax == dTotal
    xor eax, eax                                        ;Nothing to change
  .else
    ;An update replaces the whole record
    invoke RecordImage, [xsi].pOrd, dOrdRecNo, addr bImage
    .if eax == OBJ_OK
      invoke FieldPutD, [xsi].pOrd, addr bImage, ORD_AMOUNT, dTotal
      OCall [xsi].pDb::DB_Database.RecordUpdate, [xsi].pOrd, dOrdRecNo, addr bImage
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.TxLeave
; Purpose:    End the transaction level that an item change opened to keep item and order amount
;             together.
; Arguments:  Arg1: Transaction level before the change.
;             Arg2: Result of the change.
; Return:     eax = Result.
; Note:       A failure while a change is applied has already rolled back everything (level 0).
;             A refused key check leaves the level open. Without an outer transaction it is
;             rolled back; inside one, the level is closed and the outer transaction goes on.

Method Application.TxLeave, uses xbx xsi, dOuterLevel:DWORD, dResult:DWORD
  SetObject xsi
  mov ebx, dResult
  mov xax, [xsi].pDb
  mov eax, [xax].$Obj(DB_Database).dTxLevel
  .if eax > dOuterLevel
    .if ebx == OBJ_OK
      OCall [xsi].pDb::DB_Database.Commit
      mov ebx, eax
    .elseif dOuterLevel == 0
      OCall [xsi].pDb::DB_Database.Rollback
    .else
      OCall [xsi].pDb::DB_Database.Commit
    .endif
  .endif
  mov eax, ebx
MethodEnd


; ==================================================================================================
;    Commands
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.CustAdd
; Purpose:    Insert a customer with the name and email of the edit fields.
; Arguments:  None.
; Return:     Nothing.

Method Application.CustAdd, uses xbx xsi
  local cNameA[TEXT_SIZE]:CHRA, cEmailA[TEXT_SIZE]:CHRA, cText[256]:CHR

  SetObject xsi
  invoke GetDlgItemTextA, [xsi].hWnd, IDC_EDT_CNAME, addr cNameA, TEXT_SIZE
  invoke GetDlgItemTextA, [xsi].hWnd, IDC_EDT_CEMAIL, addr cEmailA, TEXT_SIZE
  .if cNameA == 0 || cEmailA == 0
    Say "Enter the name and the email of the new customer."
    ExitMethod
  .endif
  OCall xsi.InsCustomer, addr cNameA, addr cEmailA
  mov ebx, eax
  invoke wsprintf, addr cText, $OfsCStr("Add customer %hs (%hs)"), addr cNameA, addr cEmailA
  OCall xsi.Report, addr cText, ebx
  .if ebx == OBJ_OK
    mov xax, [xsi].pCust
    OCall xsi.FillCustomers, [xax].$Obj(DB_Table).Descriptor.dNumRecs   ;Select the new record
    OCall xsi.FillOrders, 0
    OCall xsi.FillItems, 0
  .endif
  OCall xsi.ShowTx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.CustDelete
; Purpose:    Delete the selected customer. Its orders and their items are deleted by cascade.
; Arguments:  None.
; Return:     Nothing.

Method Application.CustDelete, uses xbx xdi xsi
  local dRecNo:DWORD, dOrders:DWORD, dItems:DWORD, cName[TEXT_SIZE]:CHR, cText[256]:CHR

  SetObject xsi
  invoke LvSelParam, [xsi].hLvCust
  .if eax == 0
    Say "Select a customer first."
    ExitMethod
  .endif
  mov dRecNo, eax
  invoke FieldGetS, [xsi].pCust, dRecNo, CUST_NAME, addr cName
  invoke LiveCount, [xsi].pOrd
  mov dOrders, eax
  invoke LiveCount, [xsi].pItem
  mov dItems, eax
  OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pCust, dRecNo
  mov ebx, eax
  invoke wsprintf, addr cText, $OfsCStr("Delete customer %s"), addr cName
  OCall xsi.Report, addr cText, ebx
  .if ebx == OBJ_OK
    invoke LiveCount, [xsi].pOrd
    sub dOrders, eax
    invoke LiveCount, [xsi].pItem
    sub dItems, eax
    Say "    Cascade: %u orders and %u order items deleted with the customer.", dOrders, dItems
  .endif
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OrderAdd
; Purpose:    Insert an empty order for the selected customer.
; Arguments:  None.
; Return:     Nothing.

Method Application.OrderAdd, uses xbx xsi
  local dCustID:DWORD, cName[TEXT_SIZE]:CHR, cText[256]:CHR

  SetObject xsi
  invoke LvSelParam, [xsi].hLvCust
  .if eax == 0
    Say "Select a customer first."
    ExitMethod
  .endif
  mov ebx, eax
  invoke FieldGetS, [xsi].pCust, ebx, CUST_NAME, addr cName
  invoke FieldGetD, [xsi].pCust, ebx, CUST_ID
  mov dCustID, eax
  OCall xsi.InsOrder, dCustID, 0
  mov ebx, eax
  invoke wsprintf, addr cText, $OfsCStr("New order for %s (customer ID %u)"), addr cName, dCustID
  OCall xsi.Report, addr cText, ebx
  .if ebx == OBJ_OK
    mov xax, [xsi].pOrd
    OCall xsi.FillOrders, [xax].$Obj(DB_Table).Descriptor.dNumRecs
    OCall xsi.FillItems, 0
  .endif
  OCall xsi.ShowTx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OrderDelete
; Purpose:    Delete the selected order. Its items are deleted by cascade.
; Arguments:  None.
; Return:     Nothing.

Method Application.OrderDelete, uses xbx xsi
  local dRecNo:DWORD, dItems:DWORD, dOrderID:DWORD, cText[256]:CHR

  SetObject xsi
  invoke LvSelParam, [xsi].hLvOrd
  .if eax == 0
    Say "Select an order first."
    ExitMethod
  .endif
  mov dRecNo, eax
  invoke FieldGetD, [xsi].pOrd, dRecNo, ORD_ID
  mov dOrderID, eax
  invoke LiveCount, [xsi].pItem
  mov dItems, eax
  OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pOrd, dRecNo
  mov ebx, eax
  invoke wsprintf, addr cText, $OfsCStr("Delete order %u"), dOrderID
  OCall xsi.Report, addr cText, ebx
  .if ebx == OBJ_OK
    invoke LiveCount, [xsi].pItem
    sub dItems, eax
    Say "    Cascade: %u order items deleted with the order.", dItems
  .endif
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ItemAdd
; Purpose:    Add the product of the combobox to the selected order and update the order amount.
;             Both changes run in one transaction (nested if one is open).
; Arguments:  None.
; Return:     Nothing.

Method Application.ItemAdd, uses xbx xdi xsi
  local dOrdRecNo:DWORD, dOrderID:DWORD, dProdRecNo:DWORD, dQty:DWORD, dOuter:DWORD
  local bOk:BOOL, cCode[TEXT_SIZE]:CHR, cText[256]:CHR

  SetObject xsi
  invoke LvSelParam, [xsi].hLvOrd
  .if eax == 0
    Say "Select an order first."
    ExitMethod
  .endif
  mov dOrdRecNo, eax
  invoke SendMessage, [xsi].hCboProd, CB_GETCURSEL, 0, 0
  .if eax == CB_ERR
    Say "Select a product first."
    ExitMethod
  .endif
  invoke SendMessage, [xsi].hCboProd, CB_GETITEMDATA, eax, 0
  mov dProdRecNo, eax
  invoke GetDlgItemInt, [xsi].hWnd, IDC_EDT_IQTY, addr bOk, FALSE
  .if bOk == FALSE || eax == 0
    Say "Enter a quantity."
    ExitMethod
  .endif
  mov dQty, eax
  invoke FieldGetD, [xsi].pOrd, dOrdRecNo, ORD_ID
  mov dOrderID, eax
  invoke FieldGetS, [xsi].pProd, dProdRecNo, PROD_CODE, addr cCode

  mov xax, [xsi].pDb
  m2m dOuter, [xax].$Obj(DB_Database).dTxLevel, ecx
  OCall [xsi].pDb::DB_Database.BeginTransaction
  OCall xsi.InsItem, dOrderID, dProdRecNo, dQty
  .if eax == OBJ_OK
    OCall xsi.AmountUpdate, dOrdRecNo
  .endif
  OCall xsi.TxLeave, dOuter, eax
  mov ebx, eax
  invoke wsprintf, addr cText, $OfsCStr("Add %u x %s to order %u and update its amount"), \
                   dQty, addr cCode, dOrderID
  OCall xsi.Report, addr cText, ebx
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ItemDelete
; Purpose:    Delete the selected order item and update the order amount in one transaction.
; Arguments:  None.
; Return:     Nothing.

Method Application.ItemDelete, uses xbx xsi
  local dItemRecNo:DWORD, dOrdRecNo:DWORD, dItemID:DWORD, dOuter:DWORD, cText[256]:CHR

  SetObject xsi
  invoke LvSelParam, [xsi].hLvItem
  .if eax == 0
    Say "Select an order item first."
    ExitMethod
  .endif
  mov dItemRecNo, eax
  invoke LvSelParam, [xsi].hLvOrd
  mov dOrdRecNo, eax
  invoke FieldGetD, [xsi].pItem, dItemRecNo, ITEM_ID
  mov dItemID, eax

  mov xax, [xsi].pDb
  m2m dOuter, [xax].$Obj(DB_Database).dTxLevel, ecx
  OCall [xsi].pDb::DB_Database.BeginTransaction
  OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pItem, dItemRecNo
  .if eax == OBJ_OK
    OCall xsi.AmountUpdate, dOrdRecNo
  .endif
  OCall xsi.TxLeave, dOuter, eax
  mov ebx, eax
  invoke wsprintf, addr cText, $OfsCStr("Delete order item %u and update the order amount"), \
                   dItemID
  OCall xsi.Report, addr cText, ebx
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ProdAdd
; Purpose:    Insert a product with the code, name and price of the edit fields.
; Arguments:  None.
; Return:     Nothing.

Method Application.ProdAdd, uses xbx xsi
  local cCodeA[TEXT_SIZE]:CHRA, cNameA[TEXT_SIZE]:CHRA, dPrice:DWORD, bOk:BOOL, cText[256]:CHR

  SetObject xsi
  invoke GetDlgItemTextA, [xsi].hWnd, IDC_EDT_PCODE, addr cCodeA, TEXT_SIZE
  invoke GetDlgItemTextA, [xsi].hWnd, IDC_EDT_PNAME, addr cNameA, TEXT_SIZE
  invoke GetDlgItemInt, [xsi].hWnd, IDC_EDT_PPRICE, addr bOk, FALSE
  mov dPrice, eax
  .if cCodeA == 0 || cNameA == 0 || bOk == FALSE
    Say "Enter code, name and price of the new product."
    ExitMethod
  .endif
  OCall xsi.InsProduct, addr cCodeA, addr cNameA, dPrice
  mov ebx, eax
  invoke wsprintf, addr cText, $OfsCStr("Add product %hs (%hs, %u)"), addr cCodeA, addr cNameA, \
                   dPrice
  OCall xsi.Report, addr cText, ebx
  .if ebx == OBJ_OK
    mov xax, [xsi].pProd
    OCall xsi.FillProducts, [xax].$Obj(DB_Table).Descriptor.dNumRecs
  .endif
  OCall xsi.ShowTx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ProdDelete
; Purpose:    Delete the selected product. The relation ProdItems refuses it while order items use
;             the product (ON DELETE RESTRICT).
; Arguments:  None.
; Return:     Nothing.

Method Application.ProdDelete, uses xbx xsi
  local dRecNo:DWORD, cCode[TEXT_SIZE]:CHR, cText[256]:CHR

  SetObject xsi
  invoke LvSelParam, [xsi].hLvProd
  .if eax == 0
    Say "Select a product first."
    ExitMethod
  .endif
  mov dRecNo, eax
  invoke FieldGetS, [xsi].pProd, dRecNo, PROD_CODE, addr cCode
  OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pProd, dRecNo
  mov ebx, eax
  invoke wsprintf, addr cText, $OfsCStr("Delete product %s"), addr cCode
  OCall xsi.Report, addr cText, ebx
  .if ebx == DB_RESTRICT_VIOLATION
    Say "    The product is used by order items (ProdItems: on delete restrict)."
  .endif
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ProdCode
; Purpose:    Change the code (primary key) of the selected product. The order items follow by
;             cascade (ProdItems: on update cascade).
; Arguments:  None.
; Return:     Nothing.

Method Application.ProdCode, uses xbx xsi
  local dRecNo:DWORD, cCode[TEXT_SIZE]:CHR, cCodeA[TEXT_SIZE]:CHRA, cText[256]:CHR
  local bImage[IMAGE_SIZE]:BYTE

  SetObject xsi
  invoke LvSelParam, [xsi].hLvProd
  .if eax == 0
    Say "Select a product first."
    ExitMethod
  .endif
  mov dRecNo, eax
  invoke GetDlgItemTextA, [xsi].hWnd, IDC_EDT_PCODE, addr cCodeA, TEXT_SIZE
  .if cCodeA == 0
    Say "Enter the new product code."
    ExitMethod
  .endif
  invoke FieldGetS, [xsi].pProd, dRecNo, PROD_CODE, addr cCode
  invoke RecordImage, [xsi].pProd, dRecNo, addr bImage
  invoke FieldPutA, [xsi].pProd, addr bImage, PROD_CODE, addr cCodeA
  OCall [xsi].pDb::DB_Database.RecordUpdate, [xsi].pProd, dRecNo, addr bImage
  mov ebx, eax
  invoke wsprintf, addr cText, $OfsCStr("Change product code %s to %hs"), addr cCode, addr cCodeA
  OCall xsi.Report, addr cText, ebx
  .if ebx == OBJ_OK
    Say "    Cascade: the order items with this product got the new code."
  .endif
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ProdShow
; Purpose:    Copy the selected product to the edit fields.
; Arguments:  None.
; Return:     Nothing.

Method Application.ProdShow, uses xbx xsi
  local cText[TEXT_SIZE]:CHR

  SetObject xsi
  invoke LvSelParam, [xsi].hLvProd
  .if eax != 0
    mov ebx, eax
    invoke FieldGetS, [xsi].pProd, ebx, PROD_CODE, addr cText
    invoke SetDlgItemText, [xsi].hWnd, IDC_EDT_PCODE, addr cText
    invoke FieldGetS, [xsi].pProd, ebx, PROD_NAME, addr cText
    invoke SetDlgItemText, [xsi].hWnd, IDC_EDT_PNAME, addr cText
    invoke FieldGetD, [xsi].pProd, ebx, PROD_PRICE
    invoke SetDlgItemInt, [xsi].hWnd, IDC_EDT_PPRICE, eax, FALSE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.TxBegin / TxCommit / TxRollback
; Purpose:    Explicit transaction.
; Arguments:  None.
; Return:     Nothing.

Method Application.TxBegin, uses xsi
  SetObject xsi
  OCall [xsi].pDb::DB_Database.BeginTransaction
  OCall xsi.Report, $OfsCStr("Begin transaction"), eax
  OCall xsi.ShowTx
MethodEnd

Method Application.TxCommit, uses xsi
  SetObject xsi
  mov [xsi].dTxEndAsked, TRUE
  OCall [xsi].pDb::DB_Database.Commit
  OCall xsi.Report, $OfsCStr("Commit: the changes are written to disk"), eax
  OCall xsi.RefreshAll
MethodEnd

Method Application.TxRollback, uses xsi
  SetObject xsi
  mov [xsi].dTxEndAsked, TRUE
  OCall [xsi].pDb::DB_Database.Rollback
  OCall xsi.Report, $OfsCStr("Rollback: all changes of the transaction are undone"), eax
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.RefusalTests
; Purpose:    Try operations that keys and relations refuse and compare the results.
; Arguments:  None.
; Return:     Nothing.

Method Application.RefusalTests, uses xbx xdi xsi
  local dRecNo:DWORD, dOrderID:DWORD, dValue:DWORD, bImage[IMAGE_SIZE]:BYTE
  local bKey[DB_INDEX_KEY_SIZE_MAX]:BYTE

  SetObject xsi
  Say " "
  Say "Refused operations:"

  ;Duplicate primary key
  invoke FirstLive, [xsi].pProd
  .if eax != 0
    mov dRecNo, eax
    OCall [xsi].pDb::DB_Database.ImageInit, [xsi].pProd, addr bImage
    invoke FieldCopy, [xsi].pProd, dRecNo, PROD_CODE, [xsi].pProd, addr bImage, PROD_CODE
    invoke FieldPutA, [xsi].pProd, addr bImage, PROD_NAME, $OfsCStrA("Copy")
    OCall [xsi].pDb::DB_Database.RecordInsert, [xsi].pProd, addr bImage
    OCall xsi.Expect, $OfsCStr("Insert a product with an existing code"), eax, DB_DUPLICATE_KEY
  .endif

  ;Duplicate value of a unique index
  invoke FirstLive, [xsi].pCust
  .if eax != 0
    mov dRecNo, eax
    OCall [xsi].pDb::DB_Database.ImageInit, [xsi].pCust, addr bImage
    invoke FieldPutA, [xsi].pCust, addr bImage, CUST_NAME, $OfsCStrA("Copy")
    invoke FieldCopy, [xsi].pCust, dRecNo, CUST_EMAIL, [xsi].pCust, addr bImage, CUST_EMAIL
    OCall [xsi].pDb::DB_Database.RecordInsert, [xsi].pCust, addr bImage
    OCall xsi.Expect, $OfsCStr("Insert a customer with an existing email"), eax, DB_DUPLICATE_KEY
  .endif

  ;Missing parents
  OCall xsi.InsOrder, 9999, 0
  OCall xsi.Expect, $OfsCStr("Insert an order for the missing customer 9999"), eax, \
                    DB_FOREIGN_KEY_MISSING
  mov dOrderID, 1
  invoke FirstLive, [xsi].pOrd
  mov dRecNo, eax
  .if eax != 0
    invoke FieldGetD, [xsi].pOrd, dRecNo, ORD_ID
    mov dOrderID, eax
  .endif
  OCall xsi.InsItemCode, dOrderID, $OfsCStrA("XX-99"), 1
  OCall xsi.Expect, $OfsCStr("Insert an order item with the missing product XX-99"), eax, \
                    DB_FOREIGN_KEY_MISSING

  ;Key fields can only be written through DB_Database
  .if dRecNo != 0
    mov dValue, 9999
    OCall [xsi].pOrd::DB_Table.DataPutAt, dRecNo, ORD_CUSTID, addr dValue
    OCall xsi.Expect, $OfsCStr("Write a foreign key with DB_Table.DataPutAt"), eax, \
                      DB_KEY_FIELD_PROTECTED
  .endif

  ;ON DELETE RESTRICT. This check runs while the delete is applied: it ends an open transaction.
  invoke FirstLive, [xsi].pItem
  .if eax != 0
    mov ebx, eax
    invoke FieldInfo, [xsi].pItem, ITEM_PRODUCT
    mov edi, ecx
    OCall [xsi].pItem::DB_Table.DataGetFrom, ebx, ITEM_PRODUCT
    .if eax == OBJ_OK
      mov xbx, xcx                                      ;invoke may overwrite xcx
      invoke MemClone, addr bKey, xbx, edi
      invoke KeySeek, [xsi].pProd, PROD_CODE, addr bKey
      .if eax != 0
        mov dRecNo, eax
        OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pProd, dRecNo
        OCall xsi.Expect, $OfsCStr("Delete a product that is ordered"), eax, \
                          DB_RESTRICT_VIOLATION
      .endif
    .endif
  .endif
  OCall xsi.RefreshAll
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ValidateAll
; Purpose:    Look for child records without a parent in all relations.
; Arguments:  None.
; Return:     Nothing.

Method Application.ValidateAll, uses xbx xdi xsi
  local pQuery:$ObjPtr(DB_Query), dCount:DWORD, pParent:POINTER, pChild:POINTER
  local pOnDelete:PSTRING, pOnUpdate:PSTRING, pName:PSTRING

  SetObject xsi
  Say " "
  Say "Relations in the catalog:"
  New DB_Query
  mov pQuery, xax
  OCall pQuery::DB_Query.Init, NULL, NULL
  xor ebx, ebx
  .while TRUE
    mov xax, [xsi].pDb
    .break .if ebx >= [xax].$Obj(DB_Database).Relations.dCount
    OCall [xax].$Obj(DB_Database).Relations::Collection.ItemAt, ebx
    mov xdi, xax
    mov xax, [xdi].$Obj(DB_Relation).pParentTable
    lea xcx, [xax].$Obj(DB_Table).TableName
    mov pParent, xcx
    mov xax, [xdi].$Obj(DB_Relation).pChildTable
    lea xcx, [xax].$Obj(DB_Table).TableName
    mov pChild, xcx
    lea xdx, RuleNames
    mov eax, [xdi].$Obj(DB_Relation).dOnDelete
    mov xcx, [xdx + xax*sizeof(PSTRING)]
    mov pOnDelete, xcx
    mov eax, [xdi].$Obj(DB_Relation).dOnUpdate
    mov xcx, [xdx + xax*sizeof(PSTRING)]
    mov pOnUpdate, xcx
    lea xax, [xdi].$Obj(DB_Relation).RelName
    mov pName, xax
    ;Find child records without a parent. The query receives their record numbers.
    mov xax, pQuery
    m2z [xax].$Obj(DB_Query).pTable                     ;Validate sets the child table
    OCall [xsi].pDb::DB_Database.Validate, pName, pQuery
    mov dCount, ecx
    .if eax == OBJ_OK
      Say "    %-10s %s to %s, on delete %s, on update %s:  %u orphans", pName, pChild, pParent, \
          pOnDelete, pOnUpdate, dCount
    .else
      OCall xsi.Report, pName, eax
    .endif
    inc ebx
  .endw
  Destroy pQuery
MethodEnd


; ==================================================================================================
;    Display
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.FillCustomers
; Purpose:    Show the live customers.
; Arguments:  Arg1: RecNo to select. If it is not shown, the first row is selected.
; Return:     Nothing.

Method Application.FillCustomers, uses xbx xdi xsi, dSelect:DWORD
  local cText[TEXT_SIZE]:CHR

  SetObject xsi
  mov [xsi].dFilling, TRUE
  invoke SendMessage, [xsi].hLvCust, LVM_DELETEALLITEMS, 0, 0
  mov ebx, 1
  .while TRUE
    mov xax, [xsi].pCust
    .break .if ebx > [xax].$Obj(DB_Table).Descriptor.dNumRecs
    OCall [xsi].pCust::DB_Table.Deleted?, ebx
    .if eax == OBJ_OK && ecx == FALSE
      invoke FieldGetD, [xsi].pCust, ebx, CUST_ID
      invoke wsprintf, addr cText, $OfsCStr("%u"), eax
      invoke LvAddRow, [xsi].hLvCust, ebx, addr cText
      mov edi, eax
      invoke FieldGetS, [xsi].pCust, ebx, CUST_NAME, addr cText
      invoke LvSetText, [xsi].hLvCust, edi, 1, addr cText
      invoke FieldGetS, [xsi].pCust, ebx, CUST_EMAIL, addr cText
      invoke LvSetText, [xsi].hLvCust, edi, 2, addr cText
    .endif
    inc ebx
  .endw
  invoke LvSelect, [xsi].hLvCust, dSelect
  mov [xsi].dFilling, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FillOrders
; Purpose:    Show the orders of the selected customer: join Customers - Orders over CustOrders,
;             restricted to the selected customer.
; Arguments:  Arg1: RecNo to select.
; Return:     Nothing.

Method Application.FillOrders, uses xbx xdi xsi, dSelect:DWORD
  local pJoin:$ObjPtr(DB_Join), dCustRecNo:DWORD, dCount:DWORD, dOrdRecNo:DWORD
  local cText[TEXT_SIZE]:CHR

  SetObject xsi
  mov [xsi].dFilling, TRUE
  invoke SendMessage, [xsi].hLvOrd, LVM_DELETEALLITEMS, 0, 0
  invoke LvSelParam, [xsi].hLvCust
  .if eax != 0
    mov dCustRecNo, eax
    New DB_Join
    mov pJoin, xax
    OCall pJoin::DB_Join.Init, NULL, [xsi].pDb
    OCall pJoin::DB_Join.From, [xsi].pCust, NULL                    ;Column 0 = Customers
    OCall pJoin::DB_Join.Filter, offset FilterRecNo, dCustRecNo
    OCall pJoin::DB_Join.JoinOn, $OfsCStr("CustOrders"), DB_JOIN_INNER ;Column 1 = Orders
    OCall pJoin::DB_Join.GetCount
    mov dCount, eax
    xor ebx, ebx
    .while ebx < dCount
      OCall pJoin::DB_Join.RecNoAt, ebx, 1
      mov dOrdRecNo, eax
      invoke FieldGetD, [xsi].pOrd, dOrdRecNo, ORD_ID
      invoke wsprintf, addr cText, $OfsCStr("%u"), eax
      invoke LvAddRow, [xsi].hLvOrd, dOrdRecNo, addr cText
      mov edi, eax
      invoke FieldGetD, [xsi].pOrd, dOrdRecNo, ORD_AMOUNT
      invoke LvSetNum, [xsi].hLvOrd, edi, 1, eax
      OCall pJoin::DB_Join.RecNoAt, ebx, 0
      mov dCustRecNo, eax                               ;32 bit: addr overwrites eax
      invoke FieldGetS, [xsi].pCust, dCustRecNo, CUST_NAME, addr cText
      invoke LvSetText, [xsi].hLvOrd, edi, 2, addr cText
      inc ebx
    .endw
    Destroy pJoin
  .endif
  invoke LvSelect, [xsi].hLvOrd, dSelect
  mov [xsi].dFilling, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FillItems
; Purpose:    Show the items of the selected order with their products: join Orders - OrderItems
;             over OrdItems and OrderItems - Products over ProdItems.
; Arguments:  Arg1: RecNo to select.
; Return:     Nothing.

Method Application.FillItems, uses xbx xdi xsi, dSelect:DWORD
  local pJoin:$ObjPtr(DB_Join), dOrdRecNo:DWORD, dCount:DWORD, dItemRecNo:DWORD
  local dProdRecNo:DWORD, dQty:DWORD, dPrice:DWORD, cText[TEXT_SIZE]:CHR

  SetObject xsi
  mov [xsi].dFilling, TRUE
  invoke SendMessage, [xsi].hLvItem, LVM_DELETEALLITEMS, 0, 0
  invoke LvSelParam, [xsi].hLvOrd
  .if eax != 0
    mov dOrdRecNo, eax
    New DB_Join
    mov pJoin, xax
    OCall pJoin::DB_Join.Init, NULL, [xsi].pDb
    OCall pJoin::DB_Join.From, [xsi].pOrd, NULL                     ;Column 0 = Orders
    OCall pJoin::DB_Join.Filter, offset FilterRecNo, dOrdRecNo
    OCall pJoin::DB_Join.JoinOn, $OfsCStr("OrdItems"), DB_JOIN_INNER   ;Column 1 = OrderItems
    OCall pJoin::DB_Join.JoinOn, $OfsCStr("ProdItems"), DB_JOIN_INNER  ;Column 2 = Products
    OCall pJoin::DB_Join.GetCount
    mov dCount, eax
    xor ebx, ebx
    .while ebx < dCount
      OCall pJoin::DB_Join.RecNoAt, ebx, 1
      mov dItemRecNo, eax
      OCall pJoin::DB_Join.RecNoAt, ebx, 2
      mov dProdRecNo, eax
      invoke FieldGetD, [xsi].pItem, dItemRecNo, ITEM_ID
      invoke wsprintf, addr cText, $OfsCStr("%u"), eax
      invoke LvAddRow, [xsi].hLvItem, dItemRecNo, addr cText
      mov edi, eax
      invoke FieldGetS, [xsi].pProd, dProdRecNo, PROD_CODE, addr cText
      invoke LvSetText, [xsi].hLvItem, edi, 1, addr cText
      invoke FieldGetS, [xsi].pProd, dProdRecNo, PROD_NAME, addr cText
      invoke LvSetText, [xsi].hLvItem, edi, 2, addr cText
      invoke FieldGetD, [xsi].pItem, dItemRecNo, ITEM_QTY
      mov dQty, eax
      invoke LvSetNum, [xsi].hLvItem, edi, 3, dQty
      invoke FieldGetD, [xsi].pProd, dProdRecNo, PROD_PRICE
      mov dPrice, eax
      invoke LvSetNum, [xsi].hLvItem, edi, 4, dPrice
      mov eax, dPrice
      mul dQty
      invoke LvSetNum, [xsi].hLvItem, edi, 5, eax
      inc ebx
    .endw
    Destroy pJoin
  .endif
  invoke LvSelect, [xsi].hLvItem, dSelect
  mov [xsi].dFilling, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.FillProducts
; Purpose:    Show the live products in the ListView and in the combobox of the order items.
; Arguments:  Arg1: RecNo to select.
; Return:     Nothing.

Method Application.FillProducts, uses xbx xdi xsi, dSelect:DWORD
  local dCboSel:DWORD, cCode[TEXT_SIZE]:CHR, cName[TEXT_SIZE]:CHR, cText[2*TEXT_SIZE]:CHR

  SetObject xsi
  mov [xsi].dFilling, TRUE
  m2z dCboSel                                           ;Keep the product of the combobox
  invoke SendMessage, [xsi].hCboProd, CB_GETCURSEL, 0, 0
  .if eax != CB_ERR
    invoke SendMessage, [xsi].hCboProd, CB_GETITEMDATA, eax, 0
    mov dCboSel, eax
  .endif
  invoke SendMessage, [xsi].hLvProd, LVM_DELETEALLITEMS, 0, 0
  invoke SendMessage, [xsi].hCboProd, CB_RESETCONTENT, 0, 0
  mov ebx, 1
  .while TRUE
    mov xax, [xsi].pProd
    .break .if ebx > [xax].$Obj(DB_Table).Descriptor.dNumRecs
    OCall [xsi].pProd::DB_Table.Deleted?, ebx
    .if eax == OBJ_OK && ecx == FALSE
      invoke FieldGetS, [xsi].pProd, ebx, PROD_CODE, addr cCode
      invoke FieldGetS, [xsi].pProd, ebx, PROD_NAME, addr cName
      invoke LvAddRow, [xsi].hLvProd, ebx, addr cCode
      mov edi, eax
      invoke LvSetText, [xsi].hLvProd, edi, 1, addr cName
      invoke FieldGetD, [xsi].pProd, ebx, PROD_PRICE
      invoke LvSetNum, [xsi].hLvProd, edi, 2, eax
      invoke FieldGetD, [xsi].pProd, ebx, PROD_PRICE
      invoke wsprintf, addr cText, $OfsCStr("%s   %s   (%u)"), addr cCode, addr cName, eax
      invoke SendMessage, [xsi].hCboProd, CB_ADDSTRING, 0, addr cText
      mov edi, eax
      invoke SendMessage, [xsi].hCboProd, CB_SETITEMDATA, edi, ebx
      .if ebx == dCboSel
        invoke SendMessage, [xsi].hCboProd, CB_SETCURSEL, edi, 0
      .endif
    .endif
    inc ebx
  .endw
  invoke SendMessage, [xsi].hCboProd, CB_GETCURSEL, 0, 0
  .if eax == CB_ERR
    invoke SendMessage, [xsi].hCboProd, CB_SETCURSEL, 0, 0
  .endif
  invoke LvSelect, [xsi].hLvProd, dSelect
  mov [xsi].dFilling, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.RefreshAll
; Purpose:    Show all tables again and keep the selected records if they are still there.
; Arguments:  None.
; Return:     Nothing.

Method Application.RefreshAll, uses xbx xdi xsi
  local dOrdSel:DWORD, dItemSel:DWORD

  SetObject xsi
  .if [xsi].pCust == NULL                               ;No database
    ExitMethod
  .endif
  invoke LvSelParam, [xsi].hLvCust
  mov ebx, eax
  invoke LvSelParam, [xsi].hLvOrd
  mov dOrdSel, eax
  invoke LvSelParam, [xsi].hLvItem
  mov dItemSel, eax
  invoke LvSelParam, [xsi].hLvProd
  mov edi, eax
  OCall xsi.FillCustomers, ebx
  OCall xsi.FillOrders, dOrdSel
  OCall xsi.FillItems, dItemSel
  OCall xsi.FillProducts, edi
  OCall xsi.ShowTx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ShowTx
; Purpose:    Show the transaction state. A transaction that ended without Commit or Rollback was
;             rolled back by the database because a change failed while it was applied.
; Arguments:  None.
; Return:     Nothing.

Method Application.ShowTx, uses xbx xsi
  SetObject xsi
  mov xax, [xsi].pDb
  mov ebx, [xax].$Obj(DB_Database).dTxLevel
  .if ebx == 0
    .if [xsi].dTxShown != 0 && [xsi].dTxEndAsked == FALSE
      Say "    The failed change rolled back the whole transaction: all its changes are undone."
    .endif
    invoke SetDlgItemText, [xsi].hWnd, IDC_TXT_TX, \
           $OfsCStr("No transaction is open: every change is committed at once.")
  .else
    invoke wsprintf, offset cLine, \
           $OfsCStr("Transaction open (level %u): the changes are visible, but not durable before Commit."), \
           ebx
    invoke SetDlgItemText, [xsi].hWnd, IDC_TXT_TX, offset cLine
  .endif
  mov [xsi].dTxShown, ebx
  mov [xsi].dTxEndAsked, FALSE
  invoke GetDlgItem, [xsi].hWnd, IDC_BTN_TCOMMIT
  invoke EnableWindow, xax, ebx
  invoke GetDlgItem, [xsi].hWnd, IDC_BTN_TROLLBACK
  invoke EnableWindow, xax, ebx
MethodEnd


; ==================================================================================================
;    Log
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.LogLine
; Purpose:    Append a line to the log and show it.
; Arguments:  Arg1: -> Text.
; Return:     Nothing.

Method Application.LogLine, uses xsi, pText:PSTRING
  SetObject xsi
  invoke SendMessage, [xsi].hLog, LB_ADDSTRING, 0, pText
  invoke SendMessage, [xsi].hLog, LB_SETTOPINDEX, eax, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Report
; Purpose:    Log the result of an operation with the symbol name of its error code.
; Arguments:  Arg1: -> Description.
;             Arg2: Error code.
; Return:     eax = Error code.

Method Application.Report, uses xsi, pText:PSTRING, dCode:DWORD
  local pName:PSTRING

  SetObject xsi
  invoke ErrName, dCode
  mov pName, xax
  .if dCode == OBJ_OK
    Say "%s:  %s", pText, pName
  .else
    Say "%s:  REFUSED  %s", pText, pName
  .endif
  mov eax, dCode
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Expect
; Purpose:    Log the result of an operation and compare it with the expected one.
; Arguments:  Arg1: -> Description.
;             Arg2: Error code.
;             Arg3: Expected error code.
; Return:     Nothing.

Method Application.Expect, uses xsi, pText:PSTRING, dCode:DWORD, dExpected:DWORD
  local pName:PSTRING

  SetObject xsi
  invoke ErrName, dCode
  mov pName, xax
  mov eax, dCode
  .if eax == dExpected
    Say "    %s:  %s  (as expected)", pText, pName
  .else
    Say "    %s:  %s  UNEXPECTED", pText, pName
  .endif
MethodEnd
