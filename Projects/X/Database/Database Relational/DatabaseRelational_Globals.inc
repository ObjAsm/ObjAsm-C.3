; ==================================================================================================
; Title:      DatabaseRelational_Globals.inc
; Author:     G. Friedrich
; Version:    See DatabaseRelational.asm
; Purpose:    Global definitions for this ObjAsm application.
; ==================================================================================================


include DatabaseRelational_Shared.inc

;Field numbers of the tables
CUST_ID           equ   0                               ;AutoInc primary key
CUST_NAME         equ   1                               ;C(20)
CUST_EMAIL        equ   2                               ;C(24), unique index

PROD_CODE         equ   0                               ;C(8) primary key
PROD_NAME         equ   1                               ;C(16)
PROD_PRICE        equ   2                               ;I, index

ORD_ID            equ   0                               ;AutoInc primary key
ORD_CUSTID        equ   1                               ;I -> Customers.ID
ORD_AMOUNT        equ   2                               ;I = sum of QTY * PRICE of the items

ITEM_ID           equ   0                               ;AutoInc primary key
ITEM_ORDERID      equ   1                               ;I -> Orders.ID
ITEM_PRODUCT      equ   2                               ;C(8) -> Products.CODE
ITEM_QTY          equ   3                               ;I

IMAGE_SIZE        equ   256                             ;Bigger than any record of this example
TEXT_SIZE         equ   64                              ;Bigger than any text field
LINE_SIZE         equ   1024 + 1                        ;wsprintf writes 1024 characters at most

ERR_NAME struct                                         ;Error code and its symbol name
  dErrorCode      DWORD     ?
  pName           PSTRING   ?
ERR_NAME ends

; --------------------------------------------------------------------------------------------------
; Macro:      Say
; Purpose:    Add a formatted line to the log.
; Arguments:  Arg1: Quoted format string (see wsprintf).
;             Arg2: Arguments. Volatile registers are not allowed here.
; Note:       xsi -> Application.

Say macro Format:req, Args:vararg
  ifb <Args>
    invoke wsprintf, offset cLine, $OfsCStr(Format)
  else
    invoke wsprintf, offset cLine, $OfsCStr(Format), Args
  endif
  OCall xsi.LogLine, offset cLine
endm

.data
align @WordSize                                         ;The Str..W procedures need even addresses
cLine             CHR       LINE_SIZE dup (0)
cBaseDir          CHR       MAX_PATH dup (0)            ;%TEMP%\DatabaseRelational\
cShopDir          CHR       MAX_PATH dup (0)            ;Database folder ShopDb in cBaseDir

;Symbol names of the error codes that this example can show
align @WordSize
ErrNames          ERR_NAME  {OBJ_OK,                    $OfsCStr("OBJ_OK")}
                  ERR_NAME  {DB_FILE_NOT_FOUND,         $OfsCStr("DB_FILE_NOT_FOUND")}
                  ERR_NAME  {DB_INVALID_PARAMETER,      $OfsCStr("DB_INVALID_PARAMETER")}
                  ERR_NAME  {DB_DUPLICATE_KEY,          $OfsCStr("DB_DUPLICATE_KEY")}
                  ERR_NAME  {DB_FOREIGN_KEY_MISSING,    $OfsCStr("DB_FOREIGN_KEY_MISSING")}
                  ERR_NAME  {DB_RESTRICT_VIOLATION,     $OfsCStr("DB_RESTRICT_VIOLATION")}
                  ERR_NAME  {DB_KEY_FIELD_PROTECTED,    $OfsCStr("DB_KEY_FIELD_PROTECTED")}
                  ERR_NAME  {DB_RELATION_TYPE_MISMATCH, $OfsCStr("DB_RELATION_TYPE_MISMATCH")}
                  ERR_NAME  {DB_CATALOG_ERROR,          $OfsCStr("DB_CATALOG_ERROR")}
                  ERR_NAME  {DB_KEY_BLANK,              $OfsCStr("DB_KEY_BLANK")}
                  ERR_NAME  {DB_NOT_FOUND,              $OfsCStr("DB_NOT_FOUND")}
                  ERR_NAME  {DB_TRANSACTION_ERROR,      $OfsCStr("DB_TRANSACTION_ERROR")}
                  ERR_NAME  {DB_JOURNAL_ERROR,          $OfsCStr("DB_JOURNAL_ERROR")}
                  ERR_NAME  {DB_RECORD_DELETED,         $OfsCStr("DB_RECORD_DELETED")}
                  ERR_NAME  {DB_FILE_CLOSED,            $OfsCStr("DB_FILE_CLOSED")}
ERR_NAME_COUNT    equ       ($ - offset ErrNames)/sizeof(ERR_NAME)

;Names of DB_RULE_RESTRICT, DB_RULE_CASCADE and DB_RULE_SET_BLANK
RuleNames         PSTRING   $OfsCStr("restrict"), $OfsCStr("cascade"), $OfsCStr("set blank")

AppSetup          APP_SETUP {0, FDF_DD?MM?YYYY, ".", ":", "."}
