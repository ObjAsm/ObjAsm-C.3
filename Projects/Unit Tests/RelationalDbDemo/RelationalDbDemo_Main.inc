; ==================================================================================================
; Title:      RelationalDbDemo_Main.inc
; Author:     G. Friedrich
; Version:    See RelationalDbDemo.asm
; Purpose:    Application object of the demo. Each Step method shows one capability.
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


Object Application, ApplicationID, ConsoleApp
  RedefineMethod    Run

  StaticMethod      StepCreate                          ;a, b: database, keys and relations
  StaticMethod      StepInsert                          ;c: data and refused inserts
  StaticMethod      StepJoin                            ;d: joins
  StaticMethod      StepIndex                           ;e: unique index and range query
  StaticMethod      StepTransactions                    ;f: rollback and commit
  StaticMethod      StepCascade                         ;g: cascade and restrict rules
  StaticMethod      StepReopen                          ;h: catalog replay and validation

  StaticMethod      CheckCode,      PSTRING, DWORD, DWORD     ;-> Text, Error code, Expected code
  StaticMethod      CheckCount,     PSTRING, DWORD, DWORD     ;-> Text, Count, Expected count
  StaticMethod      FileOpen
  StaticMethod      GetTables
  StaticMethod      InsCustomer,    PSTRINGA, PSTRINGA        ;-> Name, -> Email
  StaticMethod      InsItem,        DWORD, PSTRINGA, DWORD    ;Order ID, -> Product code, Quantity
  StaticMethod      InsOrder,       DWORD, DWORD              ;Customer ID, Amount
  StaticMethod      InsProduct,     PSTRINGA, PSTRINGA, DWORD ;-> Code, -> Name, Price
  StaticMethod      LineOut,        PSTRING
  StaticMethod      PrintOrders,    $ObjPtr(DB_Join)          ;-> Join Customers, Orders
  StaticMethod      TableNew,       PSTRING                   ;-> File name
  StaticMethod      Title,          PSTRING

  DefineVariable    pDb,            $ObjPtr(DB_Database),   NULL
  DefineVariable    pCust,          $ObjPtr(DB_Table),      NULL    ;Tables are owned by pDb
  DefineVariable    pProd,          $ObjPtr(DB_Table),      NULL
  DefineVariable    pOrd,           $ObjPtr(DB_Table),      NULL
  DefineVariable    pItem,          $ObjPtr(DB_Table),      NULL
  DefineVariable    hFile,          HANDLE,                 INVALID_HANDLE_VALUE
  DefineVariable    dUnexpected,    DWORD,                  0       ;Results that were not expected
ObjectEnd

;Record helpers (RelationalDbDemo_Tools.inc)
FieldPutA   proto :POINTER, :POINTER, :DWORD, :POINTER
FieldPutD   proto :POINTER, :POINTER, :DWORD, :DWORD
FieldGetD   proto :POINTER, :DWORD, :DWORD
FieldGetS   proto :POINTER, :DWORD, :DWORD, :POINTER
KeySeekA    proto :POINTER, :DWORD, :POINTER
KeySeekD    proto :POINTER, :DWORD, :DWORD
LiveCount   proto :POINTER
RecordImage proto :POINTER, :DWORD, :POINTER
FolderClear proto :POINTER


.code
; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.Run
; Purpose:    Execute all demo steps.
; Arguments:  None.
; Return:     eax = Number of unexpected results.

Method Application.Run, uses xsi
  SetObject xsi
  OCall xsi.FileOpen
  Say "ObjAsm relational database demo"
  Say "Database folder: %s", offset cShopDir

  New DB_Database
  mov [xsi].pDb, xax
  OCall [xsi].pDb::DB_Database.Init, NULL, offset AppSetup
  OCall xsi.StepCreate
  .if eax == 0                                          ;The other steps need the complete schema
    OCall xsi.StepInsert
    OCall xsi.StepJoin
    OCall xsi.StepIndex
    OCall xsi.StepTransactions
    OCall xsi.StepCascade
    OCall xsi.StepReopen
  .endif
  Destroy [xsi].pDb                                     ;Closes the database

  OCall xsi.Title, $OfsCStr("Summary")
  .if [xsi].dUnexpected == 0
    Say "  All results are as expected."
  .else
    Say "  UNEXPECTED RESULTS: %u", [xsi].dUnexpected
  .endif
  Say "  This output was written to %sdemo_output.txt", offset cDemoDir
  .if [xsi].hFile != INVALID_HANDLE_VALUE
    invoke CloseHandle, [xsi].hFile
    mov [xsi].hFile, INVALID_HANDLE_VALUE
  .endif

  ;Started with a double click: keep the console window open
  mov eax, [xsi].dFlags
  and eax, CAF_OWNCONSOLE or CAF_INTERACTIVE
  .if eax == (CAF_OWNCONSOLE or CAF_INTERACTIVE)
    OCall xsi.WriteLn, $OfsCStr("Press any key to exit...")
    OCall xsi.GetInputChar
  .endif
  mov eax, [xsi].dUnexpected
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.StepCreate
; Purpose:    Create the database with its tables, keys, indexes and relations. All definitions are
;             stored in the catalog (SYS_CAT.dbf) of the database folder.
; Arguments:  None.
; Return:     eax = Number of unexpected results. 0 means that the schema is complete.

Method Application.StepCreate, uses xsi
  SetObject xsi
  OCall xsi.Title, $OfsCStr("a) Create the database and its tables")
  OCall [xsi].pDb::DB_Database.Create, offset cShopDir
  Check "Create the database folder and catalog", OBJ_OK

  ;Create each table file first, then register it in the catalog
  OCall xsi.TableNew, $OfsCStr("Customers.dbf")
  mov [xsi].pCust, xax
  OCall [xsi].pCust::DB_Table.AppendField, $OfsCStrA("ID"), FDT_AUTOINC, 4, 0
  OCall [xsi].pCust::DB_Table.AppendField, $OfsCStrA("NAME"), FDT_CHAR_ANSI, 20, 0
  OCall [xsi].pCust::DB_Table.AppendField, $OfsCStrA("EMAIL"), FDT_CHAR_ANSI, 24, 0
  OCall [xsi].pDb::DB_Database.TableAdd, $OfsCStr("Customers"), $OfsCStr("Customers.dbf"), \
                                         [xsi].pCust
  Check "Add table Customers (ID+, NAME, EMAIL)", OBJ_OK

  OCall xsi.TableNew, $OfsCStr("Products.dbf")
  mov [xsi].pProd, xax
  OCall [xsi].pProd::DB_Table.AppendField, $OfsCStrA("CODE"), FDT_CHAR_ANSI, 8, 0
  OCall [xsi].pProd::DB_Table.AppendField, $OfsCStrA("NAME"), FDT_CHAR_ANSI, 16, 0
  OCall [xsi].pProd::DB_Table.AppendField, $OfsCStrA("PRICE"), FDT_SDWORD, 4, 0
  OCall [xsi].pDb::DB_Database.TableAdd, $OfsCStr("Products"), $OfsCStr("Products.dbf"), \
                                         [xsi].pProd
  Check "Add table Products (CODE, NAME, PRICE)", OBJ_OK

  OCall xsi.TableNew, $OfsCStr("Orders.dbf")
  mov [xsi].pOrd, xax
  OCall [xsi].pOrd::DB_Table.AppendField, $OfsCStrA("ID"), FDT_AUTOINC, 4, 0
  OCall [xsi].pOrd::DB_Table.AppendField, $OfsCStrA("CUST_ID"), FDT_SDWORD, 4, 0
  OCall [xsi].pOrd::DB_Table.AppendField, $OfsCStrA("AMOUNT"), FDT_SDWORD, 4, 0
  OCall [xsi].pDb::DB_Database.TableAdd, $OfsCStr("Orders"), $OfsCStr("Orders.dbf"), [xsi].pOrd
  Check "Add table Orders (ID+, CUST_ID, AMOUNT)", OBJ_OK

  OCall xsi.TableNew, $OfsCStr("OrderItems.dbf")
  mov [xsi].pItem, xax
  OCall [xsi].pItem::DB_Table.AppendField, $OfsCStrA("ID"), FDT_AUTOINC, 4, 0
  OCall [xsi].pItem::DB_Table.AppendField, $OfsCStrA("ORDER_ID"), FDT_SDWORD, 4, 0
  OCall [xsi].pItem::DB_Table.AppendField, $OfsCStrA("PRODUCT"), FDT_CHAR_ANSI, 8, 0
  OCall [xsi].pItem::DB_Table.AppendField, $OfsCStrA("QTY"), FDT_SDWORD, 4, 0
  OCall [xsi].pDb::DB_Database.TableAdd, $OfsCStr("OrderItems"), $OfsCStr("OrderItems.dbf"), \
                                         [xsi].pItem
  Check "Add table OrderItems (ID+, ORDER_ID, PRODUCT, QTY)", OBJ_OK

  OCall xsi.Title, $OfsCStr("b) Declare keys, indexes and relations")
  ;A key gets a unique index automatically
  OCall [xsi].pDb::DB_Database.KeyDeclare, [xsi].pCust, $OfsCStrA("ID"), DBKEY_PRIMARY
  Check "Primary key Customers.ID", OBJ_OK
  OCall [xsi].pDb::DB_Database.KeyDeclare, [xsi].pProd, $OfsCStrA("CODE"), DBKEY_PRIMARY
  Check "Primary key Products.CODE", OBJ_OK
  OCall [xsi].pDb::DB_Database.KeyDeclare, [xsi].pOrd, $OfsCStrA("ID"), DBKEY_PRIMARY
  Check "Primary key Orders.ID", OBJ_OK
  OCall [xsi].pDb::DB_Database.KeyDeclare, [xsi].pItem, $OfsCStrA("ID"), DBKEY_PRIMARY
  Check "Primary key OrderItems.ID", OBJ_OK

  ;NULL = default index file name Table_FIELD.ndx
  OCall [xsi].pDb::DB_Database.IndexAdd, [xsi].pCust, $OfsCStrA("EMAIL"), NULL, TRUE
  Check "Unique index Customers.EMAIL", OBJ_OK
  OCall [xsi].pDb::DB_Database.IndexAdd, [xsi].pProd, $OfsCStrA("PRICE"), NULL, FALSE
  Check "Index Products.PRICE", OBJ_OK

  ;Name, parent table and key, child table and foreign key, ON DELETE, ON UPDATE, flags.
  ;The foreign key gets an index if it has none.
  OCall [xsi].pDb::DB_Database.RelationAdd, $OfsCStr("CustOrders"), \
                                            $OfsCStr("Customers"), $OfsCStrA("ID"), \
                                            $OfsCStr("Orders"), $OfsCStrA("CUST_ID"), \
                                            DB_RULE_CASCADE, DB_RULE_CASCADE, DBREL_REQUIRED
  Check "Orders.CUST_ID to Customers.ID (delete cascade)", OBJ_OK
  OCall [xsi].pDb::DB_Database.RelationAdd, $OfsCStr("OrdItems"), \
                                            $OfsCStr("Orders"), $OfsCStrA("ID"), \
                                            $OfsCStr("OrderItems"), $OfsCStrA("ORDER_ID"), \
                                            DB_RULE_CASCADE, DB_RULE_CASCADE, DBREL_REQUIRED
  Check "OrderItems.ORDER_ID to Orders.ID (delete cascade)", OBJ_OK
  OCall [xsi].pDb::DB_Database.RelationAdd, $OfsCStr("ProdItems"), \
                                            $OfsCStr("Products"), $OfsCStrA("CODE"), \
                                            $OfsCStr("OrderItems"), $OfsCStrA("PRODUCT"), \
                                            DB_RULE_RESTRICT, DB_RULE_CASCADE, DBREL_REQUIRED
  Check "OrderItems.PRODUCT to Products.CODE (delete restrict)", OBJ_OK

  mov eax, [xsi].dUnexpected
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.StepInsert
; Purpose:    Insert sample data and show operations that are refused by the front door.
; Arguments:  None.
; Return:     Nothing.

Method Application.StepInsert, uses xbx xsi
  local bImage[IMAGE_SIZE]:BYTE, dValue:DWORD

  SetObject xsi
  OCall xsi.Title, $OfsCStr("c) Insert data")
  OCall xsi.InsProduct, $OfsCStrA("KB-01"), $OfsCStrA("Keyboard"), 45
  mov ebx, eax                                          ;OBJ_OK = 0: collect all results in ebx
  OCall xsi.InsProduct, $OfsCStrA("MO-02"), $OfsCStrA("Mouse"), 19
  or ebx, eax
  OCall xsi.InsProduct, $OfsCStrA("MN-03"), $OfsCStrA("Monitor"), 249
  or ebx, eax
  OCall xsi.InsProduct, $OfsCStrA("CB-04"), $OfsCStrA("USB cable"), 8
  or ebx, eax
  OCall xsi.InsProduct, $OfsCStrA("HD-05"), $OfsCStrA("Headset"), 79
  or eax, ebx
  Check "Insert 5 products", OBJ_OK

  OCall xsi.InsCustomer, $OfsCStrA("Alice"), $OfsCStrA("alice@example.com")   ;ID 1
  mov ebx, eax
  OCall xsi.InsCustomer, $OfsCStrA("Bob"), $OfsCStrA("bob@example.com")       ;ID 2
  or ebx, eax
  OCall xsi.InsCustomer, $OfsCStrA("Carol"), $OfsCStrA("carol@example.com")   ;ID 3
  or ebx, eax
  OCall xsi.InsCustomer, $OfsCStrA("Dave"), $OfsCStrA("dave@example.com")     ;ID 4
  or eax, ebx
  Check "Insert 4 customers", OBJ_OK

  OCall xsi.InsOrder, 1, 294                            ;Order 1: Alice
  mov ebx, eax
  OCall xsi.InsOrder, 1, 38                             ;Order 2: Alice
  or ebx, eax
  OCall xsi.InsOrder, 2, 79                             ;Order 3: Bob
  or ebx, eax
  OCall xsi.InsOrder, 2, 257                            ;Order 4: Bob
  or ebx, eax
  OCall xsi.InsOrder, 3, 90                             ;Order 5: Carol
  or eax, ebx
  Check "Insert 5 orders", OBJ_OK

  OCall xsi.InsItem, 1, $OfsCStrA("KB-01"), 1
  mov ebx, eax
  OCall xsi.InsItem, 1, $OfsCStrA("MN-03"), 1
  or ebx, eax
  OCall xsi.InsItem, 2, $OfsCStrA("MO-02"), 2
  or ebx, eax
  OCall xsi.InsItem, 3, $OfsCStrA("HD-05"), 1
  or ebx, eax
  OCall xsi.InsItem, 4, $OfsCStrA("MN-03"), 1
  or ebx, eax
  OCall xsi.InsItem, 4, $OfsCStrA("CB-04"), 1
  or ebx, eax
  OCall xsi.InsItem, 5, $OfsCStrA("KB-01"), 2
  or eax, ebx
  Check "Insert 7 order items", OBJ_OK

  Say " "
  Say "  Refused operations:"
  OCall xsi.InsProduct, $OfsCStrA("KB-01"), $OfsCStrA("Other keyboard"), 10
  Check "Insert a second product KB-01", DB_DUPLICATE_KEY
  invoke RecordImage, [xsi].pCust, 2, addr bImage       ;Bob should get the ID of Alice
  invoke FieldPutD, [xsi].pCust, addr bImage, CUST_ID, 1
  OCall [xsi].pDb::DB_Database.RecordUpdate, [xsi].pCust, 2, addr bImage
  Check "Change customer ID 2 to 1", DB_DUPLICATE_KEY
  OCall xsi.InsOrder, 99, 500
  Check "Insert an order for the missing customer 99", DB_FOREIGN_KEY_MISSING
  OCall xsi.InsItem, 1, $OfsCStrA("XX-99"), 1
  Check "Insert an item with the missing product XX-99", DB_FOREIGN_KEY_MISSING
  mov dValue, 2                                         ;Key fields can't be written directly, only
  OCall [xsi].pOrd::DB_Table.DataPutAt, 1, ORD_CUSTID, addr dValue  ;  through DB_Database
  Check "Write a foreign key with DB_Table.DataPutAt", DB_KEY_FIELD_PROTECTED

  Say " "
  Say "  Live records:"
  invoke LiveCount, [xsi].pProd
  OCall xsi.CheckCount, $OfsCStr("Products"), eax, 5
  invoke LiveCount, [xsi].pCust
  OCall xsi.CheckCount, $OfsCStr("Customers"), eax, 4
  invoke LiveCount, [xsi].pOrd
  OCall xsi.CheckCount, $OfsCStr("Orders"), eax, 5
  invoke LiveCount, [xsi].pItem
  OCall xsi.CheckCount, $OfsCStr("OrderItems"), eax, 7
MethodEnd

; --------------------------------------------------------------------------------------------------
; Procedure:  AmountAbove
; Purpose:    DB_Join.Filter callback: keep the rows with an order amount above a limit.
; Arguments:  Arg1: -> DB_Join. Column 0 = Customers, column 1 = Orders.
;             Arg2: Row.
;             Arg3: Limit.
; Return:     eax = TRUE to keep the row.

AmountAbove proc pJoin:POINTER, dRow:DWORD, xLimit:XWORD
  OCall pJoin::DB_Join.DataGetFrom, dRow, 1, ORD_AMOUNT
  .if eax == OBJ_OK
    mov eax, [xcx]
    .if eax > DWORD ptr xLimit
      mov eax, TRUE
      ret
    .endif
  .endif
  xor eax, eax
  ret
AmountAbove endp

; --------------------------------------------------------------------------------------------------
; Method:     Application.StepJoin
; Purpose:    Join tables over their relations.
; Arguments:  None.
; Return:     Nothing.

Method Application.StepJoin, uses xbx xsi
  local pJoin:$ObjPtr(DB_Join), dCount:DWORD, dOrder:DWORD, dQty:DWORD
  local cCust[TEXT_SIZE]:CHR, cProd[TEXT_SIZE]:CHR

  SetObject xsi
  New DB_Join
  mov pJoin, xax
  OCall pJoin::DB_Join.Init, NULL, [xsi].pDb

  OCall xsi.Title, $OfsCStr("d) Joins")
  ;From sets column 0, each JoinOn adds a column
  OCall pJoin::DB_Join.From, [xsi].pCust, NULL
  OCall pJoin::DB_Join.JoinOn, $OfsCStr("CustOrders"), DB_JOIN_INNER
  Check "Inner join Customers - Orders", OBJ_OK
  OCall xsi.PrintOrders, pJoin
  OCall pJoin::DB_Join.GetCount
  OCall xsi.CheckCount, $OfsCStr("Rows"), eax, 5

  Say " "
  Say "  The same join, filtered by an amount above 100:"
  OCall pJoin::DB_Join.Filter, offset AmountAbove, 100
  OCall xsi.PrintOrders, pJoin
  OCall pJoin::DB_Join.GetCount
  OCall xsi.CheckCount, $OfsCStr("Rows"), eax, 2

  Say " "
  OCall pJoin::DB_Join.From, [xsi].pCust, NULL          ;Starts a new join
  OCall pJoin::DB_Join.JoinOn, $OfsCStr("CustOrders"), DB_JOIN_LEFT
  Check "Left join: keeps customers without orders", OBJ_OK
  OCall xsi.PrintOrders, pJoin
  OCall pJoin::DB_Join.GetCount
  OCall xsi.CheckCount, $OfsCStr("Rows"), eax, 6

  Say " "
  OCall pJoin::DB_Join.From, [xsi].pCust, NULL
  OCall pJoin::DB_Join.JoinOn, $OfsCStr("CustOrders"), DB_JOIN_INNER    ;Column 1 = Orders
  mov ebx, eax
  OCall pJoin::DB_Join.JoinOn, $OfsCStr("OrdItems"), DB_JOIN_INNER      ;Column 2 = OrderItems
  or ebx, eax
  OCall pJoin::DB_Join.JoinOn, $OfsCStr("ProdItems"), DB_JOIN_INNER     ;Column 3 = Products
  or eax, ebx
  Check "Join of all four tables", OBJ_OK
  Say "    Customer   Order  Product      Qty"
  OCall pJoin::DB_Join.GetCount
  mov dCount, eax
  xor ebx, ebx
  .while ebx < dCount
    OCall pJoin::DB_Join.RecNoAt, ebx, 0
    invoke FieldGetS, [xsi].pCust, eax, CUST_NAME, addr cCust
    OCall pJoin::DB_Join.RecNoAt, ebx, 1
    invoke FieldGetD, [xsi].pOrd, eax, ORD_ID
    mov dOrder, eax
    OCall pJoin::DB_Join.RecNoAt, ebx, 2
    invoke FieldGetD, [xsi].pItem, eax, ITEM_QTY
    mov dQty, eax
    OCall pJoin::DB_Join.RecNoAt, ebx, 3
    invoke FieldGetS, [xsi].pProd, eax, PROD_NAME, addr cProd
    Say "    %-10s %5u  %-12s %3u", addr cCust, dOrder, addr cProd, dQty
    inc ebx
  .endw
  OCall xsi.CheckCount, $OfsCStr("Rows"), dCount, 7

  Destroy pJoin
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.StepIndex
; Purpose:    Show a unique index on a field that is not a key, and a range query.
; Arguments:  None.
; Return:     Nothing.

Method Application.StepIndex, uses xbx xdi xsi
  local pQuery:$ObjPtr(DB_Query), dLow:DWORD, dHigh:DWORD, dCount:DWORD, dPrice:DWORD
  local cName[TEXT_SIZE]:CHR

  SetObject xsi
  OCall xsi.Title, $OfsCStr("e) Unique index and range query")
  OCall xsi.InsCustomer, $OfsCStrA("Another Bob"), $OfsCStrA("bob@example.com")
  Check "Insert a customer with the email of Bob", DB_DUPLICATE_KEY

  New DB_Query
  mov pQuery, xax
  OCall pQuery::DB_Query.Init, NULL, [xsi].pProd
  ;Both limits are included. NULL instead of a limit leaves that end open.
  mov dLow, 19
  mov dHigh, 79
  OCall pQuery::DB_Query.StartRange, PROD_PRICE, addr dLow, addr dHigh, NULL
  mov dCount, eax
  Say " "
  Say "  Products with a price from %u to %u, in index order:", dLow, dHigh
  xor ebx, ebx
  .while ebx < dCount
    OCall pQuery::DB_Query.RecNoAt, ebx
    mov edi, eax
    invoke FieldGetS, [xsi].pProd, edi, PROD_NAME, addr cName
    invoke FieldGetD, [xsi].pProd, edi, PROD_PRICE
    mov dPrice, eax
    Say "    %-12s %5u", addr cName, dPrice
    inc ebx
  .endw
  OCall xsi.CheckCount, $OfsCStr("Products found"), dCount, 3
  Destroy pQuery
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.StepTransactions
; Purpose:    Show a rollback, the automatic rollback after a failed operation and a commit.
; Arguments:  None.
; Return:     Nothing.

Method Application.StepTransactions, uses xbx xsi
  local bImage[IMAGE_SIZE]:BYTE, cName[TEXT_SIZE]:CHR

  SetObject xsi
  OCall xsi.Title, $OfsCStr("f) Transactions")
  Say "  Before the transaction:"
  invoke LiveCount, [xsi].pCust
  OCall xsi.CheckCount, $OfsCStr("Customers"), eax, 4
  invoke LiveCount, [xsi].pOrd
  OCall xsi.CheckCount, $OfsCStr("Orders"), eax, 5
  invoke FieldGetD, [xsi].pOrd, 1, ORD_AMOUNT
  OCall xsi.CheckCount, $OfsCStr("Amount of order 1"), eax, 294

  Say " "
  OCall [xsi].pDb::DB_Database.BeginTransaction
  Check "BeginTransaction", OBJ_OK
  OCall xsi.InsCustomer, $OfsCStrA("Eve"), $OfsCStrA("eve@example.com")
  Check "Insert customer Eve (ID 5)", OBJ_OK
  OCall xsi.InsOrder, 5, 1000
  Check "Insert an order for customer 5", OBJ_OK
  invoke RecordImage, [xsi].pOrd, 1, addr bImage        ;An update replaces the whole record
  invoke FieldPutD, [xsi].pOrd, addr bImage, ORD_AMOUNT, 999
  OCall [xsi].pDb::DB_Database.RecordUpdate, [xsi].pOrd, 1, addr bImage
  Check "Set the amount of order 1 to 999", OBJ_OK
  Say "  Inside the transaction:"
  invoke LiveCount, [xsi].pCust
  OCall xsi.CheckCount, $OfsCStr("Customers"), eax, 5
  invoke LiveCount, [xsi].pOrd
  OCall xsi.CheckCount, $OfsCStr("Orders"), eax, 6
  invoke FieldGetD, [xsi].pOrd, 1, ORD_AMOUNT
  OCall xsi.CheckCount, $OfsCStr("Amount of order 1"), eax, 999

  OCall [xsi].pDb::DB_Database.Rollback
  Check "Rollback", OBJ_OK
  Say "  After the rollback:"
  invoke LiveCount, [xsi].pCust
  OCall xsi.CheckCount, $OfsCStr("Customers"), eax, 4
  invoke LiveCount, [xsi].pOrd
  OCall xsi.CheckCount, $OfsCStr("Orders"), eax, 5
  invoke FieldGetD, [xsi].pOrd, 1, ORD_AMOUNT
  OCall xsi.CheckCount, $OfsCStr("Amount of order 1"), eax, 294

  ;The restrict rule is checked while the delete is applied. The whole transaction is rolled back.
  Say " "
  Say "  A restricted delete ends the whole transaction:"
  OCall [xsi].pDb::DB_Database.BeginTransaction
  Check "BeginTransaction", OBJ_OK
  OCall xsi.InsCustomer, $OfsCStrA("Frank"), $OfsCStrA("frank@example.com")
  Check "Insert customer Frank", OBJ_OK
  invoke KeySeekA, [xsi].pProd, PROD_CODE, $OfsCStrA("KB-01")
  mov ebx, eax
  OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pProd, ebx
  Check "Delete product KB-01, which was ordered", DB_RESTRICT_VIOLATION
  OCall [xsi].pDb::DB_Database.Commit
  Check "Commit: the transaction is already over", DB_TRANSACTION_ERROR
  invoke LiveCount, [xsi].pCust
  OCall xsi.CheckCount, $OfsCStr("Customers"), eax, 4

  ;Keys and foreign keys of a new record are checked before anything is written. A refused insert
  ;leaves the transaction open.
  Say " "
  Say "  Committed transaction, with a refused insert that does not end it:"
  OCall [xsi].pDb::DB_Database.BeginTransaction
  Check "BeginTransaction", OBJ_OK
  OCall xsi.InsCustomer, $OfsCStrA("Eve"), $OfsCStrA("eve@example.com")
  Check "Insert customer Eve", OBJ_OK
  OCall xsi.InsOrder, 99, 19
  Check "Insert an order for the missing customer 99", DB_FOREIGN_KEY_MISSING
  OCall xsi.InsOrder, 5, 19                             ;ID 5 again: the counter was rolled back too
  Check "Insert an order for customer 5", OBJ_OK
  OCall xsi.InsItem, 6, $OfsCStrA("MO-02"), 1
  Check "Insert an item for order 6", OBJ_OK
  OCall [xsi].pDb::DB_Database.Commit
  Check "Commit", OBJ_OK
  invoke LiveCount, [xsi].pCust
  OCall xsi.CheckCount, $OfsCStr("Customers"), eax, 5
  invoke LiveCount, [xsi].pOrd
  OCall xsi.CheckCount, $OfsCStr("Orders"), eax, 6
  invoke LiveCount, [xsi].pItem
  OCall xsi.CheckCount, $OfsCStr("OrderItems"), eax, 8
  invoke KeySeekD, [xsi].pCust, CUST_ID, 5
  invoke FieldGetS, [xsi].pCust, eax, CUST_NAME, addr cName
  Say "    Customer 5: %s", addr cName
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.StepCascade
; Purpose:    Show the ON DELETE and ON UPDATE rules of the relations.
; Arguments:  None.
; Return:     Nothing.

Method Application.StepCascade, uses xbx xsi
  local bImage[IMAGE_SIZE]:BYTE, cCode[TEXT_SIZE]:CHR

  SetObject xsi
  OCall xsi.Title, $OfsCStr("g) Cascade and restrict rules")
  Say "  Alice has 2 orders with 3 items."
  invoke KeySeekD, [xsi].pCust, CUST_ID, 1
  mov ebx, eax
  OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pCust, ebx
  Check "Delete customer Alice", OBJ_OK
  invoke LiveCount, [xsi].pCust
  OCall xsi.CheckCount, $OfsCStr("Customers"), eax, 4
  invoke LiveCount, [xsi].pOrd
  OCall xsi.CheckCount, $OfsCStr("Orders"), eax, 4
  invoke LiveCount, [xsi].pItem
  OCall xsi.CheckCount, $OfsCStr("OrderItems"), eax, 5

  Say " "
  invoke KeySeekA, [xsi].pProd, PROD_CODE, $OfsCStrA("MN-03")
  mov ebx, eax
  OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pProd, ebx
  Check "Delete product MN-03, ordered by Bob", DB_RESTRICT_VIOLATION
  OCall xsi.InsProduct, $OfsCStrA("WC-06"), $OfsCStrA("Webcam"), 59
  Check "Insert product WC-06", OBJ_OK
  invoke KeySeekA, [xsi].pProd, PROD_CODE, $OfsCStrA("WC-06")
  mov ebx, eax
  OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pProd, ebx
  Check "Delete product WC-06, never ordered", OBJ_OK
  invoke LiveCount, [xsi].pProd
  OCall xsi.CheckCount, $OfsCStr("Products"), eax, 5

  ;Carol ordered KB-01: her order item (RecNo 7) follows the new product code
  Say " "
  invoke KeySeekA, [xsi].pProd, PROD_CODE, $OfsCStrA("KB-01")
  mov ebx, eax
  invoke RecordImage, [xsi].pProd, ebx, addr bImage
  invoke FieldPutA, [xsi].pProd, addr bImage, PROD_CODE, $OfsCStrA("KB-99")
  OCall [xsi].pDb::DB_Database.RecordUpdate, [xsi].pProd, ebx, addr bImage
  Check "Change the product code KB-01 to KB-99", OBJ_OK
  invoke FieldGetS, [xsi].pItem, 7, ITEM_PRODUCT, addr cCode
  Say "    Product of the order item of Carol: %s", addr cCode
  invoke StrComp, addr cCode, $OfsCStr("KB-99")
  .if eax != 0
    inc [xsi].dUnexpected
    Say "  ^^^ UNEXPECTED"
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.StepReopen
; Purpose:    Close the database, open it again with a new object and check that the catalog brings
;             back tables, relations and rules.
; Arguments:  None.
; Return:     Nothing.

Method Application.StepReopen, uses xbx xdi xsi
  local pQuery:$ObjPtr(DB_Query), dCount:DWORD, pParent:POINTER, pChild:POINTER
  local pOnDelete:PSTRING, pOnUpdate:PSTRING

  SetObject xsi
  OCall xsi.Title, $OfsCStr("h) Close and reopen the database")
  OCall [xsi].pDb::DB_Database.Close
  Check "Close", OBJ_OK
  Destroy [xsi].pDb
  New DB_Database
  mov [xsi].pDb, xax
  OCall [xsi].pDb::DB_Database.Init, NULL, offset AppSetup
  OCall [xsi].pDb::DB_Database.Open, offset cShopDir
  Check "Open with a new DB_Database object", OBJ_OK
  OCall xsi.GetTables
  .if eax == FALSE
    inc [xsi].dUnexpected
    Say "  UNEXPECTED: a table is missing"
    ExitMethod
  .endif

  Say " "
  Say "  Tables in the catalog:"
  xor ebx, ebx
  .while TRUE
    mov xax, [xsi].pDb
    .break .if ebx >= [xax].$Obj(DB_Database).Tables.dCount
    OCall [xax].$Obj(DB_Database).Tables::Collection.ItemAt, ebx
    mov xdi, xax
    invoke LiveCount, xdi
    mov dCount, eax
    Say "    %-11s %u live records", addr [xdi].$Obj(DB_Table).TableName, dCount
    inc ebx
  .endw
  OCall xsi.CheckCount, $OfsCStr("Tables"), ebx, 4

  Say " "
  Say "  Relations in the catalog:"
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
    Say "    %-11s %s to %s, delete %s, update %s", addr [xdi].$Obj(DB_Relation).RelName, \
        pChild, pParent, pOnDelete, pOnUpdate
    ;Find child records without a parent. The query receives their record numbers.
    mov xax, pQuery
    m2z [xax].$Obj(DB_Query).pTable                     ;Validate sets the child table
    OCall [xsi].pDb::DB_Database.Validate, addr [xdi].$Obj(DB_Relation).RelName, pQuery
    mov dCount, ecx
    Check "  Validate", OBJ_OK
    OCall xsi.CheckCount, $OfsCStr("Orphans"), dCount, 0
    inc ebx
  .endw
  OCall xsi.CheckCount, $OfsCStr("Relations"), ebx, 3
  Destroy pQuery

  Say " "
  Say "  Keys and rules are active again:"
  OCall xsi.InsProduct, $OfsCStrA("MO-02"), $OfsCStrA("Other mouse"), 10
  Check "Insert a second product MO-02", DB_DUPLICATE_KEY
  OCall xsi.InsOrder, 1, 50
  Check "Insert an order for the deleted customer 1", DB_FOREIGN_KEY_MISSING
  invoke KeySeekA, [xsi].pProd, PROD_CODE, $OfsCStrA("MN-03")
  mov ebx, eax
  OCall [xsi].pDb::DB_Database.RecordDelete, [xsi].pProd, ebx
  Check "Delete product MN-03, ordered by Bob", DB_RESTRICT_VIOLATION
MethodEnd
