; ==================================================================================================
; Title:      GridView.inc
; Author:     G. Friedrich
; Version:    C.2.0
; Purpose:    ObjAsm support of GridView objects.
;             GridView is a grid control with a header, cells of different types, in-place
;             editing, sorting, keyboard and mouse handling, per monitor DPI support and color
;             schemes (system, light, dark).
; Notes:      Version C.2.0, December 2026
;               - Complete implementation. The previous versions were a display skeleton.
;               - Columns, rows and cells are kept in the object instance, there is no global
;                 state. Insert, delete, move and sort only move row pointers.
;               - Cell types: edit text, edit long, check box, combo box, hot key, button,
;                 image, edit button, edit combo box and user data (string or fixed size).
;                 Date and time cells are shown as numbers and are not editable yet.
;               - All texts are stored as WIDE strings. The string arguments of the methods and
;                 of the GVM_xxx messages follow the target string type (TARGET_STR_TYPE).
;               - In-place editors are created when needed and subclassed with SetWindowSubclass
;                 and the object pointer as reference data.
;               - Widths and heights are in pixels of the current DPI. They are rescaled on
;                 WM_DPICHANGED_AFTERPARENT. The default font follows the DPI of the window.
;               - The values of the messages, notifications, styles, column types and structures
;                 are compatible with RAGrid (KetilO). A RAGrid caller only changes the class
;                 name to "OAC_GridView" (szGridViewAlias).
;               - uxtheme.dll and GetDpiForWindow are loaded dynamically.
;             Version C.1.2, November 2026
;               - WM_LBUTTONUP, WM_MOUSEMOVE and WM_SETTEXT are now handled by redefining the
;                 Window methods OnLButtonUp, OnMouseMove and OnSetText. Window dispatches these
;                 messages itself (non-client area support) and the event table search stops at
;                 the first match, so the GridView handlers were never called.
;               - The class name is defined only once, to allow LoadObjects.
;             Version C.1.1, May 2020
;               - Initial release.
; ==================================================================================================


; Design notes:
; - Data model
;     pCols   -> array of GV_COLUMN (dColCount used, dColLimit allocated).
;     pRows   -> array of PGV_ROW (dRowCount used, dRowLimit allocated).
;     GV_ROW  is followed by one POINTER sized cell slot per column. A slot holds
;             - a PSTRINGW (or NULL) for text cells,
;             - a POINTER to a MemAlloc'ed block of dTextMax BYTEs for fixed size user cells,
;             - a DWORD value (zero extended) for all other cell types.
;     Columns can only be added as long as the grid has no rows (as RAGrid).
; - Combo box items of a column are kept sorted (case insensitive, like LBS_SORT). Every item has
;   a data value, the count of items added before it (as RAGrid). A combo box cell holds this
;   data value, not the index.
; - Painting is double buffered. The complete client area is drawn on each WM_PAINT.
; - Notifications are sent as WM_NOTIFY with a GV_NOTIFY structure. Data passed with lpdata uses
;   the target string type for texts or a DWORD for numeric cells.


if IMPLEMENT
  CStr szGridViewClass, "OAC_GridView", "&$ToStr(%TARGET_BITNESS)", "&TARGET_STR_AFFIX"
  CStr szGridViewAlias, "OAC_GridView"
else
  externdef szGridViewClass:CHR                        ;Defined in the object library
  externdef szGridViewAlias:CHR
endif

;GridView Window Flag
GVWF_RESOURCE           equ   BIT00

;Messages (values compatible with RAGrid GM_xxx)
GVM_ADDCOL              equ   WM_USER + 1     ;wParam = 0, lParam -> GV_COLUMNDEF
GVM_ADDROW              equ   WM_USER + 2     ;wParam = 0, lParam -> row data (can be NULL)
GVM_INSROW              equ   WM_USER + 3     ;wParam = row, lParam -> row data (can be NULL)
GVM_DELROW              equ   WM_USER + 4     ;wParam = row, lParam = 0
GVM_MOVEROW             equ   WM_USER + 5     ;wParam = from row, lParam = to row
GVM_COMBOADDSTRING      equ   WM_USER + 6     ;wParam = col, lParam -> string
GVM_COMBOCLEAR          equ   WM_USER + 7     ;wParam = col, lParam = 0
GVM_GETCURSEL           equ   WM_USER + 8     ;wParam = 0, lParam = 0
GVM_SETCURSEL           equ   WM_USER + 9     ;wParam = col, lParam = row
GVM_GETCURCOL           equ   WM_USER + 10    ;wParam = 0, lParam = 0
GVM_SETCURCOL           equ   WM_USER + 11    ;wParam = col, lParam = 0
GVM_GETCURROW           equ   WM_USER + 12    ;wParam = 0, lParam = 0
GVM_SETCURROW           equ   WM_USER + 13    ;wParam = row, lParam = 0
GVM_GETCOLCOUNT         equ   WM_USER + 14    ;wParam = 0, lParam = 0
GVM_GETROWCOUNT         equ   WM_USER + 15    ;wParam = 0, lParam = 0
GVM_GETCELLDATA         equ   WM_USER + 16    ;wParam = row:col, lParam -> buffer
GVM_SETCELLDATA         equ   WM_USER + 17    ;wParam = row:col, lParam -> data (can be NULL)
GVM_GETCELLRECT         equ   WM_USER + 18    ;wParam = row:col, lParam -> RECT
GVM_SCROLLCELL          equ   WM_USER + 19    ;wParam = 0, lParam = 0
GVM_GETBACKCOLOR        equ   WM_USER + 20    ;wParam = 0, lParam = 0
GVM_SETBACKCOLOR        equ   WM_USER + 21    ;wParam = COLORREF, lParam = 0
GVM_GETGRIDCOLOR        equ   WM_USER + 22    ;wParam = 0, lParam = 0
GVM_SETGRIDCOLOR        equ   WM_USER + 23    ;wParam = COLORREF, lParam = 0
GVM_GETTEXTCOLOR        equ   WM_USER + 24    ;wParam = 0, lParam = 0
GVM_SETTEXTCOLOR        equ   WM_USER + 25    ;wParam = COLORREF, lParam = 0
GVM_ENTEREDIT           equ   WM_USER + 26    ;wParam = col, lParam = row
GVM_ENDEDIT             equ   WM_USER + 27    ;wParam = row:col, lParam = fCancel
GVM_GETCOLWIDTH         equ   WM_USER + 28    ;wParam = col, lParam = 0
GVM_SETCOLWIDTH         equ   WM_USER + 29    ;wParam = col, lParam = width
GVM_GETHDRHEIGHT        equ   WM_USER + 30    ;wParam = 0, lParam = 0
GVM_SETHDRHEIGHT        equ   WM_USER + 31    ;wParam = 0, lParam = height (0 = automatic)
GVM_GETROWHEIGHT        equ   WM_USER + 32    ;wParam = 0, lParam = 0
GVM_SETROWHEIGHT        equ   WM_USER + 33    ;wParam = 0, lParam = height (0 = automatic)
GVM_RESETCONTENT        equ   WM_USER + 34    ;wParam = 0, lParam = 0
GVM_COLUMNSORT          equ   WM_USER + 35    ;wParam = col, lParam = GVSORT_xxx
GVM_GETHDRTEXT          equ   WM_USER + 36    ;wParam = col, lParam -> buffer
GVM_SETHDRTEXT          equ   WM_USER + 37    ;wParam = col, lParam -> string
GVM_GETCOLFORMAT        equ   WM_USER + 38    ;wParam = col, lParam -> buffer
GVM_SETCOLFORMAT        equ   WM_USER + 39    ;wParam = col, lParam -> string
GVM_CELLCONVERT         equ   WM_USER + 40    ;wParam = row:col, lParam -> buffer
GVM_RESETCOLUMNS        equ   WM_USER + 41    ;wParam = 0, lParam = 0
GVM_GETROWCOLOR         equ   WM_USER + 42    ;wParam = row, lParam -> GV_ROWCOLOR
GVM_SETROWCOLOR         equ   WM_USER + 43    ;wParam = row, lParam -> GV_ROWCOLOR
GVM_GETCOLDATA          equ   WM_USER + 44    ;wParam = col, lParam -> GV_COLUMNDEF
GVM_COMBOFINDSTRING     equ   WM_USER + 45    ;wParam = col, lParam -> string
GVM_SETCOLORSCHEME      equ   WM_USER + 46    ;wParam = GVCS_xxx, lParam = 0
GVM_FIRST               equ   GVM_ADDCOL
GVM_LAST                equ   GVM_SETCOLORSCHEME

;Notifications (values compatible with RAGrid GN_xxx)
GVN_HEADERCLICK         equ   1               ;Header clicked
GVN_BUTTONCLICK         equ   2               ;Button of a button or edit button cell clicked
GVN_CHECKCLICK          equ   3               ;Check box cell clicked
GVN_IMAGECLICK          equ   4               ;Image cell clicked
GVN_BEFORESELCHANGE     equ   5               ;Before a selection change (col/row may be changed)
GVN_AFTERSELCHANGE      equ   6               ;After a selection change
GVN_BEFOREEDIT          equ   7               ;Before the in-place editor shows
GVN_AFTEREDIT           equ   8               ;Editing ended, lpdata -> new data
GVN_BEFOREUPDATE        equ   9               ;Before a cell is updated, lpdata -> new data
GVN_AFTERUPDATE         equ   10              ;After a cell was updated
GVN_USERCONVERT         equ   11              ;Not sent (RAGrid compatibility)
GVN_EDITCHANGE          equ   12              ;Text of the in-place editor changed

;Alignment (= DT_LEFT, DT_CENTER, DT_RIGHT)
GVA_LEFT                equ   0
GVA_CENTER              equ   1
GVA_RIGHT               equ   2

;Column types (values compatible with RAGrid TYPE_xxx)
GVCT_EDITTEXT           equ   0               ;String
GVCT_EDITLONG           equ   1               ;SDWORD
GVCT_CHECKBOX           equ   2               ;DWORD, bit 0 = checked
GVCT_COMBOBOX           equ   3               ;DWORD, item data
GVCT_HOTKEY             equ   4               ;DWORD, HKM_GETHOTKEY value
GVCT_BUTTON             equ   5               ;String
GVCT_IMAGE              equ   6               ;DWORD, image index
GVCT_DATE               equ   7               ;DWORD (shown as number)
GVCT_TIME               equ   8               ;DWORD (shown as number)
GVCT_USER               equ   9               ;dTextMax = 0: string, else dTextMax BYTEs
GVCT_EDITBUTTON         equ   10              ;String
GVCT_EDITCOMBOBOX       equ   11              ;String

;Sorting
GVSORT_ASCENDING        equ   0
GVSORT_DESCENDING       equ   1
GVSORT_INVERT           equ   2

;Window styles (values compatible with RAGrid STYLE_xxx)
GVS_NOSEL               equ   01h             ;Don't highlight the current row
GVS_NOFOCUS             equ   02h             ;Don't show the current cell frame
GVS_HGRIDLINES          equ   04h             ;Horizontal grid lines
GVS_VGRIDLINES          equ   08h             ;Vertical grid lines
GVS_GRIDFRAME           equ   10h             ;Frame around the cells
GVS_NOCOLSIZE           equ   20h             ;Columns can't be resized with the mouse

;Color schemes
GVCS_SYSTEM             equ   0               ;System colors (also high contrast)
GVCS_LIGHT              equ   1
GVCS_DARK               equ   2

;Color indices (GridView.SetColor)
GVC_BACK                equ   0
GVC_TEXT                equ   1
GVC_GRID                equ   2
GVC_HDRBACK             equ   3
GVC_HDRTEXT             equ   4
GVC_HDRLINE             equ   5
GVC_SELBACK             equ   6
GVC_SELTEXT             equ   7
GVC_FOCUS               equ   8
GVC_BTNFACE             equ   9
GVC_BTNTEXT             equ   10
GVC_COUNT               equ   11

;Size of the buffers used for cell data in notifications (characters)
GV_BUFFER_CHARS         equ   512

GV_COLORS struc
  dBack         DWORD     ?
  dText         DWORD     ?
  dGrid         DWORD     ?
  dHdrBack      DWORD     ?
  dHdrText      DWORD     ?
  dHdrLine      DWORD     ?
  dSelBack      DWORD     ?
  dSelText      DWORD     ?
  dFocus        DWORD     ?
  dBtnFace      DWORD     ?
  dBtnText      DWORD     ?
GV_COLORS ends
PGV_COLORS typedef ptr GV_COLORS

;Column definition (layout compatible with RAGrid COLUMN)
GV_COLUMNDEF struc
  dWidth        DWORD     ?         ;Column width (pixels)
  pHdrText      PSTRING   ?         ;-> Header text
  dHdrAlign     DWORD     ?         ;Header text alignment GVA_xxx
  dCellAlign    DWORD     ?         ;Cell text alignment GVA_xxx
  dType         DWORD     ?         ;GVCT_xxx
  dTextMax      DWORD     ?         ;Max. text length or size of fixed user data
  pFormat       PSTRING   ?         ;-> Format string (kept, not used)
  hImageList    HANDLE    ?         ;Image list of image columns
  dHdrFlag      DWORD     ?         ;Initial sort state: 0 = none, 1 = ascending, 2 = descending
  dPosX         DWORD     ?         ;Not used (RAGrid compatibility)
  hEditor       HANDLE    ?         ;Not used (RAGrid compatibility)
  xUserData     XWORD     ?         ;User defined value
GV_COLUMNDEF ends
PGV_COLUMNDEF typedef ptr GV_COLUMNDEF

GV_ROWCOLOR struc
  dBackColor    DWORD     ?         ;-1 = default
  dTextColor    DWORD     ?         ;-1 = default
GV_ROWCOLOR ends
PGV_ROWCOLOR typedef ptr GV_ROWCOLOR

;Notification structure (layout compatible with RAGrid GRIDNOTIFY)
GV_NOTIFY struc
  nmhdr         NMHDR     <>
  dCol          DWORD     ?         ;Column
  dRow          DWORD     ?         ;Row
  hEditor       HANDLE    ?         ;In-place editor or image list
  pData         POINTER   ?         ;-> Data
  dCancel       DWORD     ?         ;Set to TRUE to cancel the operation
GV_NOTIFY ends
PGV_NOTIFY typedef ptr GV_NOTIFY

DEF_GRIDVIEW struc
  xCtlID        XWORD     ?         ;Contol ID
  dStyle        DWORD     ?         ;Style
  dExStyle      DWORD     ?         ;Extended style
  pTitle        PSTRING   ?         ;-> Window text
  union
    rect        RECT      {}
    struct
      sdPosX    SDWORD    ?         ;X position
      sdPosY    SDWORD    ?         ;Y position
      dWidth    DWORD     ?         ;Width
      dHeight   DWORD     ?         ;Height
    ends
  ends
DEF_GRIDVIEW ends
PDEF_GRIDVIEW typedef ptr DEF_GRIDVIEW

;Internal column descriptor
GV_ITEM struc
  pText         PSTRINGW  ?
  dData         DWORD     ?
GV_ITEM ends
PGV_ITEM typedef ptr GV_ITEM

GV_COLUMN struc
  dType         DWORD     ?
  dWidth        DWORD     ?
  dHdrAlign     DWORD     ?
  dCellAlign    DWORD     ?
  dTextMax      DWORD     ?
  dSort         DWORD     ?         ;0 = none, 1 = ascending, 2 = descending
  pHdrText      PSTRINGW  ?
  pFormat       PSTRINGW  ?
  hImageList    HANDLE    ?
  xUserData     XWORD     ?
  pItems        PGV_ITEM  ?         ;Combo box items
  dItemCount    DWORD     ?
  dItemLimit    DWORD     ?
  dItemNext     DWORD     ?         ;Data value of the next item
GV_COLUMN ends
PGV_COLUMN typedef ptr GV_COLUMN

GV_ROW struc
  dBackColor    DWORD     ?         ;-1 = default
  dTextColor    DWORD     ?         ;-1 = default
  dFlags        DWORD     ?
  dReserved     DWORD     ?
GV_ROW ends                         ;Followed by the cell slots
PGV_ROW typedef ptr GV_ROW

GV_HIT struc
  dArea         DWORD     ?         ;GVHA_xxx
  dCol          DWORD     ?
  dRow          DWORD     ?
  dPart         DWORD     ?         ;GVHP_xxx
GV_HIT ends
PGV_HIT typedef ptr GV_HIT

GVHA_NONE               equ   0
GVHA_HEADER             equ   1
GVHA_CELL               equ   2
GVHP_NONE               equ   0
GVHP_SEPARATOR          equ   1
GVHP_BUTTON             equ   2
GVHP_CHECK              equ   3

;BeginEdit actions
GVEA_EDIT               equ   0
GVEA_BUTTON             equ   1

;Private message to end the in-place editing asynchronously
GVM_ENDEDIT_ASYNC       equ   WM_USER + 200   ;wParam = GVEF_xxx, lParam = edit serial
GVEF_CANCEL             equ   BIT00
GVEF_NEXT               equ   BIT01
GVEF_PREV               equ   BIT02


; --------------------------------------------------------------------------------------------------
; Object:     GridView
; Purpose:    Grid control with header, typed cells and in-place editing.

Object GridView, GridViewID, Window
  VirtualMethod     Dispatch,           HWND, DWORD, WPARAM, LPARAM
  RedefineMethod    Done
  RedefineMethod    Init,               POINTER, HWND, PDEF_GRIDVIEW
  VirtualMethod     InitRes,            HWND
  StaticMethod      Startup
  RedefineMethod    WndProc,            DWORD, WPARAM, LPARAM

  ;Data
  VirtualMethod     AddColumn,          PGV_COLUMNDEF
  VirtualMethod     InsertRow,          DWORD, POINTER
  VirtualMethod     DeleteRow,          DWORD
  VirtualMethod     MoveRow,            DWORD, DWORD
  VirtualMethod     DeleteAllRows
  VirtualMethod     DeleteAllColumns
  VirtualMethod     GetCellData,        DWORD, DWORD, POINTER
  VirtualMethod     SetCellData,        DWORD, DWORD, POINTER
  VirtualMethod     UpdateCell,         DWORD, DWORD, POINTER
  VirtualMethod     GetCellText,        DWORD, DWORD, POINTER, DWORD
  VirtualMethod     ComboAddString,     DWORD, POINTER
  VirtualMethod     ComboClear,         DWORD
  VirtualMethod     ComboFindString,    DWORD, POINTER
  VirtualMethod     Sort,               DWORD, DWORD
  VirtualMethod     SetColumnWidth,     DWORD, DWORD

  ;Selection and editing
  VirtualMethod     SetCurSel,          DWORD, DWORD
  VirtualMethod     EnsureVisible,      DWORD, DWORD
  VirtualMethod     BeginEdit,          DWORD, DWORD, DWORD
  VirtualMethod     EndEdit,            DWORD
  VirtualMethod     GetCellRect,        DWORD, DWORD, PRECT

  ;Appearance
  VirtualMethod     SetColorScheme,     DWORD
  VirtualMethod     SetColor,           DWORD, DWORD

  ;Internal
  StaticMethod      CloseThemes
  StaticMethod      DrawCell,           HDC, PGV_COLUMN, PGV_ROW, DWORD, PRECT
  StaticMethod      FreeColumn,         PGV_COLUMN
  StaticMethod      FreeRow,            PGV_ROW
  StaticMethod      HitTest,            SDWORD, SDWORD, PGV_HIT
  StaticMethod      Invalidate
  StaticMethod      LoadColors
  StaticMethod      OnGridMessage,      DWORD, WPARAM, LPARAM
  StaticMethod      OpenThemes
  StaticMethod      Paint
  StaticMethod      SetScrollX,         SDWORD
  StaticMethod      SetTopRow,          SDWORD
  StaticMethod      SortRows
  StaticMethod      UpdateMetrics
  StaticMethod      UpdateScrollBars

  ;Events
  VirtualEvent      OnCaptureChanged,   WM_CAPTURECHANGED
  VirtualEvent      OnChar,             WM_CHAR
  VirtualEvent      OnCommand,          WM_COMMAND
  VirtualEvent      OnCreate,           WM_CREATE
  VirtualEvent      OnCtlColor,         WM_CTLCOLOREDIT, WM_CTLCOLORLISTBOX
  VirtualEvent      OnDestroy,          WM_DESTROY
  VirtualEvent      OnDpiChanged,       WM_DPICHANGED_AFTERPARENT
  VirtualEvent      OnEndEditAsync,     GVM_ENDEDIT_ASYNC
  VirtualEvent      OnEraseBkgnd,       WM_ERASEBKGND
  VirtualEvent      OnFocus,            WM_SETFOCUS, WM_KILLFOCUS
  VirtualEvent      OnGetDlgCode,       WM_GETDLGCODE
  VirtualEvent      OnGetFont,          WM_GETFONT
  VirtualEvent      OnHScroll,          WM_HSCROLL
  VirtualEvent      OnKeyDown,          WM_KEYDOWN
  VirtualEvent      OnLButtonDblClk,    WM_LBUTTONDBLCLK
  VirtualEvent      OnLButtonDown,      WM_LBUTTONDOWN
  RedefineMethod    OnLButtonUp,        WPARAM, LPARAM
  RedefineMethod    OnMouseMove,        WPARAM, LPARAM
  VirtualEvent      OnMouseWheel,       WM_MOUSEWHEEL
  VirtualEvent      OnNCDestroy,        WM_NCDESTROY
  VirtualEvent      OnPaint,            WM_PAINT
  VirtualEvent      OnSetCursor,        WM_SETCURSOR
  VirtualEvent      OnSetFont,          WM_SETFONT
  RedefineMethod    OnSize,             WPARAM, LPARAM
  RedefineMethod    OnSysColorChange,   WPARAM, LPARAM
  RedefineMethod    OnThemeChanged,     WPARAM, LPARAM
  VirtualEvent      OnVScroll,          WM_VSCROLL

  DefineVariable    dFlags,             DWORD,      0     ;GVWF_xxx
  DefineVariable    hParent,            HWND,       0
  DefineVariable    dStyle,             DWORD,      0     ;GVS_xxx

  DefineVariable    pCols,              PGV_COLUMN, NULL  ;-> GV_COLUMN array
  DefineVariable    dColCount,          DWORD,      0
  DefineVariable    dColLimit,          DWORD,      0
  DefineVariable    pRows,              POINTER,    NULL  ;-> PGV_ROW array
  DefineVariable    dRowCount,          DWORD,      0
  DefineVariable    dRowLimit,          DWORD,      0

  DefineVariable    dCurCol,            DWORD,      0
  DefineVariable    dCurRow,            DWORD,      0
  DefineVariable    dTopRow,            DWORD,      0
  DefineVariable    dVisRows,           DWORD,      1     ;Completely visible rows
  DefineVariable    dScrollX,           DWORD,      0
  DefineVariable    dTotalWidth,        DWORD,      0     ;Sum of the column widths
  DefineVariable    ClientSize,         POINT,      {}
  DefineVariable    dInScrollUpdate,    DWORD,      FALSE
  DefineVariable    dSortCol,           DWORD,      0
  DefineVariable    dSortDir,           DWORD,      0

  DefineVariable    dDpi,               DWORD,      96
  DefineVariable    dHdrHeight,         DWORD,      0     ;0 = automatic
  DefineVariable    dRowHeight,         DWORD,      0     ;0 = automatic
  DefineVariable    dHdrHeightUse,      DWORD,      20
  DefineVariable    dRowHeightUse,      DWORD,      20
  DefineVariable    dFontHeight,        DWORD,      16
  DefineVariable    dPadding,           DWORD,      4
  DefineVariable    dSizeTol,           DWORD,      4
  DefineVariable    hFont,              HFONT,      0     ;Font set by WM_SETFONT (not owned)
  DefineVariable    hOwnFont,           HFONT,      0     ;Default font (owned)
  DefineVariable    hMemDC,             HDC,        0
  DefineVariable    hMemBmp,            HBITMAP,    0
  DefineVariable    hPrvBmp,            HBITMAP,    0
  DefineVariable    MemSize,            POINT,      {}

  DefineVariable    dScheme,            DWORD,      GVCS_SYSTEM
  DefineVariable    Colors,             GV_COLORS,  {}
  DefineVariable    UserColors,         GV_COLORS,  {}
  DefineVariable    dUserColors,        DWORD,      0     ;Bit mask of the colors set by the user
  DefineVariable    hBackBrush,         HBRUSH,     0
  DefineVariable    hThemeBtn,          HANDLE,     0
  DefineVariable    dDarkApplied,       DWORD,      FALSE

  DefineVariable    hEditor,            HWND,       0     ;In-place editor
  DefineVariable    dEditCol,           DWORD,      0
  DefineVariable    dEditRow,           DWORD,      0
  DefineVariable    dEditType,          DWORD,      0
  DefineVariable    dEditSerial,        DWORD,      0
  DefineVariable    dInEndEdit,         DWORD,      FALSE

  DefineVariable    dSizeCol,           DWORD,      -1    ;Column being resized
  DefineVariable    sdSizeStartX,       SDWORD,     0
  DefineVariable    dSizeStartW,        DWORD,      0
ObjectEnd


; ==================================================================================================

if IMPLEMENT

; --------------------------------------------------------------------------------------------------
; Dynamically loaded functions (shared by all instances, set once by GridView.Startup).

GvGetDpiForWindowProc       typedef proto :HWND
PGvGetDpiForWindowProc      typedef ptr GvGetDpiForWindowProc
GvOpenThemeDataProc         typedef proto :HWND, :POINTER
PGvOpenThemeDataProc        typedef ptr GvOpenThemeDataProc
GvOpenThemeDataForDpiProc   typedef proto :HWND, :POINTER, :DWORD
PGvOpenThemeDataForDpiProc  typedef ptr GvOpenThemeDataForDpiProc
GvCloseThemeDataProc        typedef proto :HANDLE
PGvCloseThemeDataProc       typedef ptr GvCloseThemeDataProc
GvDrawThemeBackgroundProc   typedef proto :HANDLE, :HDC, :SDWORD, :SDWORD, :POINTER, :POINTER
PGvDrawThemeBackgroundProc  typedef ptr GvDrawThemeBackgroundProc
GvGetThemePartSizeProc      typedef proto :HANDLE, :HDC, :SDWORD, :SDWORD, :POINTER, :DWORD, :POINTER
PGvGetThemePartSizeProc     typedef ptr GvGetThemePartSizeProc
GvSetWindowThemeProc        typedef proto :HWND, :POINTER, :POINTER
PGvSetWindowThemeProc       typedef ptr GvSetWindowThemeProc

;Theme parts and states (vsstyle.inc)
GV_BP_PUSHBUTTON            equ   1
GV_BP_CHECKBOX              equ   3
GV_PBS_NORMAL               equ   1
GV_CBS_UNCHECKEDNORMAL      equ   1
GV_CBS_CHECKEDNORMAL        equ   5
GV_TS_TRUE                  equ   1

.data?
GvApi_pGetDpiForWindow      PGvGetDpiForWindowProc      ?
GvApi_pOpenThemeData        PGvOpenThemeDataProc        ?
GvApi_pOpenThemeDataForDpi  PGvOpenThemeDataForDpiProc  ?
GvApi_pCloseThemeData       PGvCloseThemeDataProc       ?
GvApi_pDrawThemeBackground  PGvDrawThemeBackgroundProc  ?
GvApi_pGetThemePartSize     PGvGetThemePartSizeProc     ?
GvApi_pSetWindowTheme       PGvSetWindowThemeProc       ?

;GetModuleHandleA, LoadLibraryA and GetProcAddress expect ANSI strings in any build.
.const
szGvUser32                  db "user32.dll", 0
szGvUxTheme                 db "uxtheme.dll", 0
szGvGetDpiForWindow         db "GetDpiForWindow", 0
szGvOpenThemeData           db "OpenThemeData", 0
szGvOpenThemeDataForDpi     db "OpenThemeDataForDpi", 0
szGvCloseThemeData          db "CloseThemeData", 0
szGvDrawThemeBackground     db "DrawThemeBackground", 0
szGvGetThemePartSize        db "GetThemePartSize", 0
szGvSetWindowTheme          db "SetWindowTheme", 0

align 2
wszGvButton                 dw 'B','U','T','T','O','N', 0
wszGvEdit                   dw 'E','d','i','t', 0
wszGvComboBox               dw 'C','o','m','b','o','B','o','x', 0
wszGvHotKey                 dw 'm','s','c','t','l','s','_','h','o','t','k','e','y','3','2', 0
wszGvDarkExplorer           dw 'D','a','r','k','M','o','d','e','_','E','x','p','l','o','r','e','r', 0
wszGvDarkCFD                dw 'D','a','r','k','M','o','d','e','_','C','F','D', 0
wszGvEllipsis               dw '.','.','.', 0
wszGvCtrl                   dw 'C','t','r','l',' ','+',' ', 0
wszGvShift                  dw 'S','h','i','f','t',' ','+',' ', 0
wszGvAlt                    dw 'A','l','t',' ','+',' ', 0
wszGvEmpty                  dw 0

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  GvGetDpi
; Purpose:    Return the DPI of a window.
; Arguments:  Arg1: Window HANDLE.
; Return:     eax = DPI.

GvGetDpi proc hWnd:HWND
  local hDC:HDC, dDpi:DWORD

  mov xax, GvApi_pGetDpiForWindow
  .if xax != NULL
    invoke GvApi_pGetDpiForWindow, hWnd
    .if eax != 0
      ret
    .endif
  .endif
  mov hDC, $invoke(GetDC, NULL)
  invoke GetDeviceCaps, hDC, LOGPIXELSY
  mov dDpi, eax
  invoke ReleaseDC, NULL, hDC
  mov eax, dDpi
  .if eax == 0
    mov eax, 96
  .endif
  ret
GvGetDpi endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvBlend
; Purpose:    Mix two colors.
; Arguments:  Arg1: COLORREF 1.
;             Arg2: COLORREF 2.
;             Arg3: Weight of color 2 [0..256].
; Return:     eax = COLORREF.

GvBlend proc uses xbx dColor1:DWORD, dColor2:DWORD, dWeight:DWORD
  xor ebx, ebx
  xor ecx, ecx
  .while ecx < 24
    mov eax, dColor1
    shr eax, cl
    and eax, 0FFh
    mov edx, dColor2
    shr edx, cl
    and edx, 0FFh
    sub edx, eax
    imul edx, dWeight
    sar edx, 8
    add eax, edx
    and eax, 0FFh
    shl eax, cl
    or ebx, eax
    add ecx, 8
  .endw
  mov eax, ebx
  ret
GvBlend endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvFillRect
; Purpose:    Fill a rectangle with a solid color.
; Arguments:  Arg1: DC HANDLE.
;             Arg2: -> RECT.
;             Arg3: COLORREF.
; Return:     Nothing.

GvFillRect proc hDC:HDC, pRect:PRECT, dColor:DWORD
  invoke SetDCBrushColor, hDC, dColor
  invoke GetStockObject, DC_BRUSH
  invoke FillRect, hDC, pRect, xax
  ret
GvFillRect endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvFillBox
; Purpose:    Fill a rectangle given by its coordinates with a solid color.
; Arguments:  Arg1: DC HANDLE.
;             Arg2-5: left, top, right, bottom.
;             Arg6: COLORREF.
; Return:     Nothing.

GvFillBox proc hDC:HDC, sdLeft:SDWORD, sdTop:SDWORD, sdRight:SDWORD, sdBottom:SDWORD, dColor:DWORD
  local Rct:RECT

  m2m Rct.left, sdLeft, eax
  m2m Rct.top, sdTop, eax
  m2m Rct.right, sdRight, eax
  m2m Rct.bottom, sdBottom, eax
  invoke GvFillRect, hDC, addr Rct, dColor
  ret
GvFillBox endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvFrameRect
; Purpose:    Draw a rectangular frame.
; Arguments:  Arg1: DC HANDLE.
;             Arg2: -> RECT.
;             Arg3: COLORREF.
;             Arg4: Thickness.
; Return:     Nothing.

GvFrameRect proc uses xbx hDC:HDC, pRect:PRECT, dColor:DWORD, dThickness:DWORD
  local sdL:SDWORD, sdT:SDWORD, sdR:SDWORD, sdB:SDWORD, sdTmp:SDWORD

  mov xbx, pRect
  m2m sdL, [xbx].RECT.left, eax
  m2m sdT, [xbx].RECT.top, eax
  m2m sdR, [xbx].RECT.right, eax
  m2m sdB, [xbx].RECT.bottom, eax
  ;Top
  mov eax, sdT
  add eax, dThickness
  mov sdTmp, eax
  invoke GvFillBox, hDC, sdL, sdT, sdR, sdTmp, dColor
  ;Bottom
  mov eax, sdB
  sub eax, dThickness
  mov sdTmp, eax
  invoke GvFillBox, hDC, sdL, sdTmp, sdR, sdB, dColor
  ;Left
  mov eax, sdL
  add eax, dThickness
  mov sdTmp, eax
  invoke GvFillBox, hDC, sdL, sdT, sdTmp, sdB, dColor
  ;Right
  mov eax, sdR
  sub eax, dThickness
  mov sdTmp, eax
  invoke GvFillBox, hDC, sdTmp, sdT, sdR, sdB, dColor
  ret
GvFrameRect endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvIsTextCell
; Purpose:    Check if a column holds strings.
; Arguments:  Arg1: -> GV_COLUMN.
; Return:     eax = TRUE if the cells hold strings.

GvIsTextCell proc pCol:PGV_COLUMN
  mov xcx, pCol
  mov eax, [xcx].GV_COLUMN.dType
  .if eax == GVCT_EDITTEXT || eax == GVCT_BUTTON || eax == GVCT_EDITBUTTON || \
      eax == GVCT_EDITCOMBOBOX
    mov eax, TRUE
  .elseif eax == GVCT_USER && [xcx].GV_COLUMN.dTextMax == 0
    mov eax, TRUE
  .else
    xor eax, eax
  .endif
  ret
GvIsTextCell endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvIsBlobCell
; Purpose:    Check if a column holds fixed size user data.
; Arguments:  Arg1: -> GV_COLUMN.
; Return:     eax = TRUE if the cells hold fixed size user data.

GvIsBlobCell proc pCol:PGV_COLUMN
  mov xcx, pCol
  xor eax, eax
  .if [xcx].GV_COLUMN.dType == GVCT_USER && [xcx].GV_COLUMN.dTextMax != 0
    mov eax, TRUE
  .endif
  ret
GvIsBlobCell endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvStrNewT
; Purpose:    Create a new WIDE string from a string of the target type.
; Arguments:  Arg1: -> Target string or NULL.
; Return:     xax -> New WIDE string or NULL if the string is NULL or empty.

GvStrNewT proc pString:POINTER
  mov xax, pString
  .if xax != NULL
    if TARGET_STR_TYPE eq STR_TYPE_ANSI
      .if BYTE ptr [xax] == 0
        xor eax, eax
      .else
        invoke StrA2NewStrW, xax
      .endif
    else
      .if WORD ptr [xax] == 0
        xor eax, eax
      .else
        invoke StrNewW, xax
      .endif
    endif
  .endif
  ret
GvStrNewT endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvStrToT
; Purpose:    Copy a WIDE string to a buffer of the target string type.
; Arguments:  Arg1: -> Destination buffer.
;             Arg2: -> WIDE string or NULL.
;             Arg3: Buffer size in characters (including the ZTC).
; Return:     Nothing.

GvStrToT proc pDest:POINTER, pStringW:POINTER, dChars:DWORD
  mov xax, pDest
  .if xax != NULL && dChars != 0
    if TARGET_STR_TYPE eq STR_TYPE_ANSI
      mov BYTE ptr [xax], 0
      .if pStringW != NULL
        invoke WideCharToMultiByte, CP_ACP, 0, pStringW, -1, pDest, dChars, NULL, NULL
        .if eax == 0
          mov xax, pDest
          mov ecx, dChars
          mov BYTE ptr [xax + xcx - 1], 0
        .endif
      .endif
    else
      mov WORD ptr [xax], 0
      .if pStringW != NULL
        mov eax, dChars
        dec eax
        invoke StrCCopyW, pDest, pStringW, eax
      .endif
    endif
  .endif
  ret
GvStrToT endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvStrFromT
; Purpose:    Copy a string of the target type to a WIDE buffer.
; Arguments:  Arg1: -> Destination WIDE buffer.
;             Arg2: -> Target string or NULL.
;             Arg3: Buffer size in characters (including the ZTC).
; Return:     Nothing.

GvStrFromT proc pDestW:POINTER, pString:POINTER, dChars:DWORD
  mov xax, pDestW
  .if xax != NULL && dChars != 0
    mov WORD ptr [xax], 0
    .if pString != NULL
      if TARGET_STR_TYPE eq STR_TYPE_ANSI
        invoke MultiByteToWideChar, CP_ACP, 0, pString, -1, pDestW, dChars
        .if eax == 0
          mov xax, pDestW
          mov ecx, dChars
          mov WORD ptr [xax + 2*xcx - 2], 0
        .endif
      else
        mov eax, dChars
        dec eax
        invoke StrCCopyW, pDestW, pString, eax
      endif
    .endif
  .endif
  ret
GvStrFromT endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvParseLongW
; Purpose:    Convert a decimal WIDE string to a signed value.
; Arguments:  Arg1: -> WIDE string.
; Return:     eax = Value.

GvParseLongW proc uses xbx pStringW:POINTER
  mov xcx, pStringW
  xor eax, eax
  xor ebx, ebx                                          ;Sign flag
  .while WORD ptr [xcx] == ' '
    add xcx, 2
  .endw
  .if WORD ptr [xcx] == '-'
    mov ebx, 1
    add xcx, 2
  .elseif WORD ptr [xcx] == '+'
    add xcx, 2
  .endif
  .while TRUE
    movzx edx, WORD ptr [xcx]
    .break .if edx < '0' || edx > '9'
    imul eax, 10
    sub edx, '0'
    add eax, edx
    add xcx, 2
  .endw
  .if ebx != 0
    neg eax
  .endif
  ret
GvParseLongW endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvHotKeyText
; Purpose:    Build the text of a hot key value.
; Arguments:  Arg1: Hot key value (HKM_GETHOTKEY).
;             Arg2: -> WIDE buffer.
;             Arg3: Buffer size in characters.
; Return:     Nothing.

GvHotKeyText proc uses xbx xdi dValue:DWORD, pBufferW:POINTER, dChars:DWORD
  local dScan:DWORD

  mov xdi, pBufferW
  mov WORD ptr [xdi], 0
  mov ebx, dValue
  .if bl == 0
    ret
  .endif
  .if bh & HOTKEYF_CONTROL
    invoke lstrcatW, xdi, offset wszGvCtrl
  .endif
  .if bh & HOTKEYF_SHIFT
    invoke lstrcatW, xdi, offset wszGvShift
  .endif
  .if bh & HOTKEYF_ALT
    invoke lstrcatW, xdi, offset wszGvAlt
  .endif
  movzx eax, bl
  invoke MapVirtualKeyW, eax, MAPVK_VK_TO_VSC
  shl eax, 16
  .if bh & HOTKEYF_EXT
    or eax, 1 shl 24
  .endif
  mov dScan, eax
  invoke lstrlenW, xdi
  lea xdi, [xdi + 2*xax]
  mov ecx, dChars
  sub ecx, eax
  mov eax, ecx
  .if sdword ptr eax > 1
    invoke GetKeyNameTextW, dScan, xdi, eax
  .endif
  ret
GvHotKeyText endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvGrowArray
; Purpose:    Make sure that an array can hold a number of items.
; Arguments:  Arg1: -> Variable holding the array POINTER.
;             Arg2: -> Variable holding the allocated item count.
;             Arg3: Needed item count.
;             Arg4: Item size in BYTEs.
; Return:     eax = TRUE if succeeded.

GvGrowArray proc uses xbx xdi ppArray:POINTER, pdLimit:POINTER, dNeeded:DWORD, dItemSize:DWORD
  local dNewLimit:DWORD

  mov xbx, pdLimit
  mov eax, dNeeded
  .if eax <= DWORD ptr [xbx]
    mov eax, TRUE
    ret
  .endif
  mov eax, DWORD ptr [xbx]
  shl eax, 1
  .if eax < 16
    mov eax, 16
  .endif
  .if eax < dNeeded
    mov eax, dNeeded
  .endif
  mov dNewLimit, eax
  mul dItemSize                                         ;eax = BYTEs, xax zero extended
  mov xdi, xax
  mov xcx, ppArray
  mov xax, [xcx]
  .if xax == NULL
    MemAlloc xdi, MEM_INIT_ZERO
  .else
    MemReAlloc xax, xdi, MEM_INIT_ZERO
  .endif
  .if xax == NULL
    xor eax, eax
    ret
  .endif
  mov xcx, ppArray
  mov [xcx], xax
  m2m DWORD ptr [xbx], dNewLimit, eax
  mov eax, TRUE
  ret
GvGrowArray endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvItemTextByData
; Purpose:    Find the text of a combo box item by its data value.
; Arguments:  Arg1: -> GV_COLUMN.
;             Arg2: Data value.
; Return:     xax -> WIDE string or NULL.

GvItemTextByData proc pCol:PGV_COLUMN, dData:DWORD
  mov xcx, pCol
  mov edx, [xcx].GV_COLUMN.dItemCount
  mov xcx, [xcx].GV_COLUMN.pItems
  mov eax, dData
  .while edx != 0
    .if [xcx].GV_ITEM.dData == eax
      mov xax, [xcx].GV_ITEM.pText
      ret
    .endif
    add xcx, sizeof(GV_ITEM)
    dec edx
  .endw
  xor eax, eax
  ret
GvItemTextByData endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvCompareW
; Purpose:    Case insensitive comparison of 2 WIDE strings (NULL = empty).
; Arguments:  Arg1: -> WIDE string 1.
;             Arg2: -> WIDE string 2.
; Return:     eax = <0, 0 or >0.

GvCompareW proc pString1:POINTER, pString2:POINTER
  .if pString1 == NULL
    c2m pString1, offset wszGvEmpty, xax
  .endif
  .if pString2 == NULL
    c2m pString2, offset wszGvEmpty, xax
  .endif
  invoke CompareStringW, LOCALE_USER_DEFAULT, NORM_IGNORECASE, pString1, -1, pString2, -1
  sub eax, 2                                            ;CSTR_EQUAL = 2
  ret
GvCompareW endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvNotify
; Purpose:    Send a GridView notification to the parent window.
; Arguments:  Arg1: -> GridView instance.
;             Arg2: -> GV_NOTIFY (filled here, read back by the caller).
;             Arg3: Notification code GVN_xxx.
;             Arg4: Column.
;             Arg5: Row.
;             Arg6: -> Data.
; Return:     eax = dCancel.

GvNotify proc uses xbx xdi pGridView:POINTER, pNotify:PGV_NOTIFY, dCode:DWORD, dCol:DWORD, \
                           dRow:DWORD, pData:POINTER
  mov xbx, pGridView
  mov xdi, pNotify
  m2m [xdi].GV_NOTIFY.nmhdr.hwndFrom, [xbx].$Obj(GridView).hWnd, xax
  invoke GetDlgCtrlID, [xbx].$Obj(GridView).hWnd
  mov [xdi].GV_NOTIFY.nmhdr.idFrom, xax
  m2m [xdi].GV_NOTIFY.nmhdr.code, dCode, eax
  m2m [xdi].GV_NOTIFY.dCol, dCol, eax
  m2m [xdi].GV_NOTIFY.dRow, dRow, eax
  m2z [xdi].GV_NOTIFY.hEditor
  m2m [xdi].GV_NOTIFY.pData, pData, xax
  m2z [xdi].GV_NOTIFY.dCancel
  mov xax, [xbx].$Obj(GridView).hParent
  .if xax != 0
    invoke SendMessage, xax, WM_NOTIFY, [xdi].GV_NOTIFY.nmhdr.idFrom, xdi
  .endif
  mov eax, [xdi].GV_NOTIFY.dCancel
  ret
GvNotify endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvCompareRows
; Purpose:    Compare 2 rows using the sort column and direction of the GridView.
; Arguments:  Arg1: -> GridView instance.
;             Arg2: -> GV_ROW 1.
;             Arg3: -> GV_ROW 2.
; Return:     eax = <0, 0 or >0.

GvCompareRows proc uses xbx xdi xsi pGridView:POINTER, pRow1:PGV_ROW, pRow2:PGV_ROW
  local pText1:POINTER, pText2:POINTER

  mov xsi, pGridView
  mov eax, [xsi].$Obj(GridView).dSortCol
  mov ecx, sizeof(GV_COLUMN)
  mul ecx
  mov xbx, [xsi].$Obj(GridView).pCols
  add xbx, xax                                          ;xbx -> GV_COLUMN
  mov eax, [xsi].$Obj(GridView).dSortCol
  lea xdi, [sizeof(GV_ROW) + sizeof(POINTER)*xax]       ;xdi = slot offset
  mov xcx, pRow1
  mov xdx, pRow2
  mov xax, [xcx + xdi]
  mov pText1, xax
  mov xax, [xdx + xdi]
  mov pText2, xax

  invoke GvIsTextCell, xbx
  .if eax != FALSE
    invoke GvCompareW, pText1, pText2
  .elseif [xbx].GV_COLUMN.dType == GVCT_COMBOBOX
    invoke GvItemTextByData, xbx, DWORD ptr pText1
    mov pText1, xax
    invoke GvItemTextByData, xbx, DWORD ptr pText2
    invoke GvCompareW, pText1, xax
  .else
    invoke GvIsBlobCell, xbx
    .if eax != FALSE
      xor eax, eax
    .else
      mov eax, DWORD ptr pText1
      mov ecx, DWORD ptr pText2
      .if sdword ptr eax < sdword ptr ecx
        mov eax, -1
      .elseif eax == ecx
        xor eax, eax
      .else
        mov eax, 1
      .endif
    .endif
  .endif
  .if [xsi].$Obj(GridView).dSortDir == 2
    neg eax
  .endif
  ret
GvCompareRows endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GvEditorProc
; Purpose:    Subclass procedure of the in-place editors.
; Arguments:  Standard SUBCLASSPROC arguments. dwRefData -> GridView instance.
; Return:     Depends on the message.

GvEditorProc proc hWnd:HWND, uMsg:DWORD, wParam:WPARAM, lParam:LPARAM, \
                  uIdSubclass:UINT_PTR, dwRefData:DWORD_PTR
  local dEndFlags:DWORD

  mov eax, uMsg
  .if eax == WM_GETDLGCODE
    invoke DefSubclassProc, hWnd, uMsg, wParam, lParam
    or eax, DLGC_WANTALLKEYS
    ret

  .elseif eax == WM_KEYDOWN
    mov xax, wParam
    .if eax == VK_RETURN || eax == VK_ESCAPE || eax == VK_TAB
      mov xcx, dwRefData
      mov edx, [xcx].$Obj(GridView).dEditType
      .if eax != VK_TAB && (edx == GVCT_COMBOBOX || edx == GVCT_EDITCOMBOBOX)
        invoke SendMessageW, [xcx].$Obj(GridView).hEditor, CB_GETDROPPEDSTATE, 0, 0
        .if eax != FALSE
          jmp @@Default                                 ;Let the combo box close its list
        .endif
        mov xax, wParam
      .endif
      .if eax == VK_ESCAPE
        mov dEndFlags, GVEF_CANCEL
      .elseif eax == VK_TAB
        invoke GetKeyState, VK_SHIFT
        .if sword ptr ax < 0
          mov dEndFlags, GVEF_PREV
        .else
          mov dEndFlags, GVEF_NEXT
        .endif
      .else
        mov dEndFlags, 0
      .endif
      mov xax, dwRefData
      invoke PostMessage, [xax].$Obj(GridView).hWnd, GVM_ENDEDIT_ASYNC, dEndFlags, \
                          [xax].$Obj(GridView).dEditSerial
      xor eax, eax
      ret
    .endif

  .elseif eax == WM_CHAR
    mov xax, wParam
    .if eax == VK_RETURN || eax == VK_ESCAPE || eax == VK_TAB
      xor eax, eax                                      ;No beep
      ret
    .endif

  .elseif eax == WM_KILLFOCUS
    mov xcx, dwRefData
    mov xdx, [xcx].$Obj(GridView).hEditor
    mov xax, wParam
    .if xdx != 0 && xax != xdx
      invoke IsChild, xdx, wParam
      .if eax == FALSE
        mov xax, dwRefData
        invoke PostMessage, [xax].$Obj(GridView).hWnd, GVM_ENDEDIT_ASYNC, 0, \
                            [xax].$Obj(GridView).dEditSerial
      .endif
    .endif

  .elseif eax == WM_NCDESTROY
    invoke RemoveWindowSubclass, hWnd, offset GvEditorProc, uIdSubclass
  .endif

@@Default:
  invoke DefSubclassProc, hWnd, uMsg, wParam, lParam
  ret
GvEditorProc endp

; --------------------------------------------------------------------------------------------------
; Method:     GridView.AddColumn
; Purpose:    Add a column. Columns can only be added as long as the grid has no rows.
; Arguments:  Arg1: -> GV_COLUMNDEF.
; Return:     eax = Column index or -1 if failed.

Method GridView.AddColumn, uses xbx xdi xsi, pColDef:PGV_COLUMNDEF
  SetObject xsi
  .if [xsi].dRowCount != 0 || pColDef == NULL
    mov eax, -1
    ExitMethod
  .endif
  mov eax, [xsi].dColCount
  inc eax
  invoke GvGrowArray, addr [xsi].pCols, addr [xsi].dColLimit, eax, sizeof(GV_COLUMN)
  .if eax == FALSE
    mov eax, -1
    ExitMethod
  .endif
  mov eax, [xsi].dColCount
  mov ecx, sizeof(GV_COLUMN)
  mul ecx
  mov xdi, [xsi].pCols
  add xdi, xax                                          ;xdi -> new GV_COLUMN
  invoke MemZero, xdi, sizeof(GV_COLUMN)
  mov xbx, pColDef
  m2m [xdi].GV_COLUMN.dWidth, [xbx].GV_COLUMNDEF.dWidth, eax
  m2m [xdi].GV_COLUMN.dHdrAlign, [xbx].GV_COLUMNDEF.dHdrAlign, eax
  m2m [xdi].GV_COLUMN.dCellAlign, [xbx].GV_COLUMNDEF.dCellAlign, eax
  m2m [xdi].GV_COLUMN.hImageList, [xbx].GV_COLUMNDEF.hImageList, xax
  m2m [xdi].GV_COLUMN.xUserData, [xbx].GV_COLUMNDEF.xUserData, xax
  mov eax, [xbx].GV_COLUMNDEF.dType
  mov [xdi].GV_COLUMN.dType, eax
  mov ecx, [xbx].GV_COLUMNDEF.dTextMax
  .if eax == GVCT_EDITTEXT || eax == GVCT_EDITBUTTON || eax == GVCT_EDITCOMBOBOX
    .if ecx == 0 || ecx > GV_BUFFER_CHARS - 1
      mov ecx, GV_BUFFER_CHARS - 1
    .endif
  .elseif eax == GVCT_EDITLONG
    .if ecx == 0 || ecx > 11
      mov ecx, 11
    .endif
  .endif
  mov [xdi].GV_COLUMN.dTextMax, ecx
  mov eax, [xbx].GV_COLUMNDEF.dHdrFlag
  .if eax > 2
    xor eax, eax
  .endif
  mov [xdi].GV_COLUMN.dSort, eax
  invoke GvStrNewT, [xbx].GV_COLUMNDEF.pHdrText
  mov [xdi].GV_COLUMN.pHdrText, xax
  invoke GvStrNewT, [xbx].GV_COLUMNDEF.pFormat
  mov [xdi].GV_COLUMN.pFormat, xax

  mov eax, [xdi].GV_COLUMN.dWidth
  add [xsi].dTotalWidth, eax
  mov ebx, [xsi].dColCount
  inc [xsi].dColCount
  OCall xsi.UpdateScrollBars
  OCall xsi.Invalidate
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.BeginEdit
; Purpose:    Start the editing of a cell.
;             Check box, button and image cells execute their action instead.
; Arguments:  Arg1: Column.
;             Arg2: Row.
;             Arg3: GVEA_EDIT or GVEA_BUTTON (edit button cell: click the button).
; Return:     xax = In-place editor HANDLE or zero.

Method GridView.BeginEdit, uses xbx xdi xsi, dCol:DWORD, dRow:DWORD, dAction:DWORD
  local Notify:GV_NOTIFY, Rct:RECT, pRow:PGV_ROW, xSlot:XWORD
  local cBuffer[GV_BUFFER_CHARS]:CHR, wBuffer[GV_BUFFER_CHARS]:CHRW
  local dWndStyle:DWORD, pClass:POINTER, dHeight:DWORD, dCount:DWORD, dItemHeight:DWORD
  local hEdit:HWND, CBI:COMBOBOXINFO, xItemText:XWORD

  SetObject xsi
  .if [xsi].hEditor != 0
    OCall xsi.EndEdit, FALSE
  .endif
  .if [xsi].dRowCount == 0
    xor eax, eax
    ExitMethod
  .endif
  mov eax, dCol
  mov ecx, dRow
  .if eax != [xsi].dCurCol || ecx != [xsi].dCurRow
    OCall xsi.SetCurSel, dCol, dRow
    .if eax == FALSE
      xor eax, eax
      ExitMethod
    .endif
  .endif
  ;The selection may have been redirected by GVN_BEFORESELCHANGE
  m2m dCol, [xsi].dCurCol, eax
  m2m dRow, [xsi].dCurRow, eax
  mov eax, dCol
  .if eax >= [xsi].dColCount
    xor eax, eax
    ExitMethod
  .endif
  mov ecx, sizeof(GV_COLUMN)
  mul ecx
  mov xbx, [xsi].pCols
  add xbx, xax                                          ;xbx -> GV_COLUMN
  .if [xbx].GV_COLUMN.dWidth == 0                       ;Hidden column
    xor eax, eax
    ExitMethod
  .endif
  OCall xsi.EnsureVisible, dCol, dRow

  OCall xsi.GetCellData, dRow, dCol, addr cBuffer
  invoke GvNotify, xsi, addr Notify, GVN_BEFOREEDIT, dCol, dRow, addr cBuffer
  .if eax != FALSE
    xor eax, eax
    ExitMethod
  .endif

  mov eax, [xbx].GV_COLUMN.dType
  .if eax == GVCT_CHECKBOX
    invoke GvNotify, xsi, addr Notify, GVN_CHECKCLICK, dCol, dRow, addr cBuffer
    .if eax == FALSE
      OCall xsi.GetCellData, dRow, dCol, addr cBuffer
      mov eax, DWORD ptr cBuffer
      and eax, 1
      xor eax, 1
      mov DWORD ptr cBuffer, eax
      invoke GvNotify, xsi, addr Notify, GVN_AFTEREDIT, dCol, dRow, addr cBuffer
      .if eax == FALSE
        OCall xsi.UpdateCell, dRow, dCol, addr cBuffer
      .endif
    .endif
    xor eax, eax
    ExitMethod

  .elseif eax == GVCT_IMAGE
    lea xdi, Notify
    m2m [xdi].GV_NOTIFY.nmhdr.hwndFrom, [xsi].hWnd, xax
    invoke GetDlgCtrlID, [xsi].hWnd
    mov [xdi].GV_NOTIFY.nmhdr.idFrom, xax
    mov [xdi].GV_NOTIFY.nmhdr.code, GVN_IMAGECLICK
    m2m [xdi].GV_NOTIFY.dCol, dCol, eax
    m2m [xdi].GV_NOTIFY.dRow, dRow, eax
    m2m [xdi].GV_NOTIFY.hEditor, [xbx].GV_COLUMN.hImageList, xax
    lea xax, cBuffer
    mov [xdi].GV_NOTIFY.pData, xax
    m2z [xdi].GV_NOTIFY.dCancel
    .if [xsi].hParent != 0
      invoke SendMessage, [xsi].hParent, WM_NOTIFY, [xdi].GV_NOTIFY.nmhdr.idFrom, xdi
    .endif
    xor eax, eax
    ExitMethod

  .elseif eax == GVCT_BUTTON || (eax == GVCT_EDITBUTTON && dAction == GVEA_BUTTON)
    invoke GvNotify, xsi, addr Notify, GVN_BUTTONCLICK, dCol, dRow, addr cBuffer
    .if eax == FALSE
      invoke GvNotify, xsi, addr Notify, GVN_AFTEREDIT, dCol, dRow, addr cBuffer
      .if eax == FALSE
        OCall xsi.UpdateCell, dRow, dCol, addr cBuffer
      .endif
    .endif
    xor eax, eax
    ExitMethod

  .elseif eax == GVCT_DATE || eax == GVCT_TIME || eax == GVCT_USER
    xor eax, eax                                        ;Not editable
    ExitMethod
  .endif

  ;--- In-place editor -------------------------------------------------------------------------
  m2m [xsi].dEditCol, dCol, eax
  m2m [xsi].dEditRow, dRow, eax
  m2m [xsi].dEditType, [xbx].GV_COLUMN.dType, eax
  inc [xsi].dEditSerial
  OCall xsi.GetCellRect, dCol, dRow, addr Rct

  mov eax, [xbx].GV_COLUMN.dType
  mov dWndStyle, WS_CHILD or WS_CLIPSIBLINGS
  .if eax == GVCT_COMBOBOX || eax == GVCT_EDITCOMBOBOX
    c2m pClass, offset wszGvComboBox, xax
    .if eax == GVCT_COMBOBOX
      or dWndStyle, CBS_DROPDOWNLIST or WS_VSCROLL
    .else
      or dWndStyle, CBS_DROPDOWN or CBS_AUTOHSCROLL or WS_VSCROLL
    .endif
    ;Height of the drop down list: up to 10 items
    mov eax, [xbx].GV_COLUMN.dItemCount
    .if eax > 10
      mov eax, 10
    .elseif eax == 0
      mov eax, 1
    .endif
    mul [xsi].dFontHeight
    add eax, [xsi].dRowHeightUse
    add eax, 8
    mov Rct.bottom, eax                                 ;Rct.bottom = height incl. list
  .elseif eax == GVCT_HOTKEY
    c2m pClass, offset wszGvHotKey, xax
    mov eax, Rct.top
    sub Rct.bottom, eax                                 ;Rct.bottom = height
  .else
    c2m pClass, offset wszGvEdit, xax
    or dWndStyle, ES_AUTOHSCROLL
    mov eax, [xbx].GV_COLUMN.dCellAlign
    .if eax == GVA_CENTER
      or dWndStyle, ES_CENTER
    .elseif eax == GVA_RIGHT || [xbx].GV_COLUMN.dType == GVCT_EDITLONG
      or dWndStyle, ES_RIGHT
    .endif
    .if [xbx].GV_COLUMN.dType == GVCT_EDITBUTTON
      mov eax, [xsi].dRowHeightUse
      sub Rct.right, eax
    .endif
    ;Vertically centered, the height of the text
    mov eax, Rct.bottom
    sub eax, Rct.top
    mov ecx, [xsi].dFontHeight
    add ecx, 2
    .if ecx < eax
      sub eax, ecx
      shr eax, 1
      add Rct.top, eax
      mov eax, ecx
    .endif
    mov Rct.bottom, eax                                 ;Rct.bottom = height
    inc Rct.left
  .endif
  mov eax, Rct.left
  sub Rct.right, eax                                    ;Rct.right = width
  .if sdword ptr Rct.right < 8
    mov Rct.right, 8
  .endif

  invoke CreateWindowExW, 0, pClass, NULL, dWndStyle, Rct.left, Rct.top, Rct.right, Rct.bottom, \
                          [xsi].hWnd, 1, hInstance, NULL
  .if xax == 0
    xor eax, eax
    ExitMethod
  .endif
  mov [xsi].hEditor, xax
  mov hEdit, xax
  mov xax, [xsi].hFont
  .if xax == 0
    mov xax, [xsi].hOwnFont
  .endif
  invoke SendMessageW, hEdit, WM_SETFONT, xax, FALSE
  .if [xsi].dScheme == GVCS_DARK
    mov xax, GvApi_pSetWindowTheme
    .if xax != NULL
      .if [xbx].GV_COLUMN.dType == GVCT_COMBOBOX || [xbx].GV_COLUMN.dType == GVCT_EDITCOMBOBOX
        invoke GvApi_pSetWindowTheme, hEdit, offset wszGvDarkCFD, NULL
      .else
        invoke GvApi_pSetWindowTheme, hEdit, offset wszGvDarkExplorer, NULL
      .endif
    .endif
  .endif

  ;Content
  mov ecx, dRow
  mov xdx, [xsi].pRows
  mov xax, [xdx + sizeof(POINTER)*xcx]
  mov pRow, xax
  mov ecx, dCol
  mov xax, [xax + sizeof(GV_ROW) + sizeof(POINTER)*xcx]
  mov xSlot, xax

  mov eax, [xbx].GV_COLUMN.dType
  .if eax == GVCT_EDITTEXT || eax == GVCT_EDITBUTTON
    mov xax, xSlot
    .if xax == NULL
      mov xax, offset wszGvEmpty
    .endif
    invoke SetWindowTextW, hEdit, xax
    invoke SendMessageW, hEdit, EM_LIMITTEXT, [xbx].GV_COLUMN.dTextMax, 0
    invoke SendMessageW, hEdit, EM_SETSEL, 0, -1
  .elseif eax == GVCT_EDITLONG
    invoke sdword2decW, addr wBuffer, DWORD ptr xSlot
    invoke SetWindowTextW, hEdit, addr wBuffer
    invoke SendMessageW, hEdit, EM_LIMITTEXT, [xbx].GV_COLUMN.dTextMax, 0
    invoke SendMessageW, hEdit, EM_SETSEL, 0, -1
  .elseif eax == GVCT_HOTKEY
    invoke SendMessageW, hEdit, HKM_SETHOTKEY, xSlot, 0
  .elseif eax == GVCT_COMBOBOX || eax == GVCT_EDITCOMBOBOX
    mov edi, [xbx].GV_COLUMN.dItemCount
    mov dCount, 0
    .while dCount < edi
      mov eax, dCount
      mov ecx, sizeof(GV_ITEM)
      mul ecx
      add xax, [xbx].GV_COLUMN.pItems
      mov xcx, [xax].GV_ITEM.pText
      .if xcx == NULL
        mov xcx, offset wszGvEmpty
      .endif
      mov xItemText, xcx
      invoke SendMessageW, hEdit, CB_ADDSTRING, 0, xItemText
      mov dItemHeight, eax                              ;Index
      mov eax, dCount
      mov ecx, sizeof(GV_ITEM)
      mul ecx
      add xax, [xbx].GV_COLUMN.pItems
      mov eax, [xax].GV_ITEM.dData
      invoke SendMessageW, hEdit, CB_SETITEMDATA, dItemHeight, xax
      inc dCount
    .endw
    .if [xbx].GV_COLUMN.dType == GVCT_COMBOBOX
      ;Select the item with the data value of the cell
      mov dCount, 0
      .while dCount < edi
        mov eax, dCount
        mov ecx, sizeof(GV_ITEM)
        mul ecx
        add xax, [xbx].GV_COLUMN.pItems
        mov ecx, [xax].GV_ITEM.dData
        .if ecx == DWORD ptr xSlot
          invoke SendMessageW, hEdit, CB_SETCURSEL, dCount, 0
          .break
        .endif
        inc dCount
      .endw
    .else
      mov xax, xSlot
      .if xax == NULL
        mov xax, offset wszGvEmpty
      .endif
      invoke SetWindowTextW, hEdit, xax
      invoke SendMessageW, hEdit, CB_LIMITTEXT, [xbx].GV_COLUMN.dTextMax, 0
      invoke SendMessageW, hEdit, CB_SETEDITSEL, 0, 0FFFF0000h    ;Select all
      ;Subclass the edit control of the combo box too
      mov CBI.cbSize, sizeof(COMBOBOXINFO)
      invoke GetComboBoxInfo, hEdit, addr CBI
      .if eax != FALSE && CBI.hwndItem != 0
        invoke SetWindowSubclass, CBI.hwndItem, offset GvEditorProc, 2, xsi
      .endif
    .endif
  .endif

  invoke SetWindowSubclass, hEdit, offset GvEditorProc, 1, xsi
  invoke ShowWindow, hEdit, SW_SHOW
  invoke SetFocus, hEdit
  .if [xbx].GV_COLUMN.dType == GVCT_COMBOBOX
    invoke SendMessageW, hEdit, CB_SHOWDROPDOWN, TRUE, 0
  .endif
  mov xax, hEdit
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.CloseThemes
; Purpose:    Close the theme handles.
; Arguments:  None.
; Return:     Nothing.

Method GridView.CloseThemes, uses xsi
  SetObject xsi
  .if [xsi].hThemeBtn != 0
    mov xax, GvApi_pCloseThemeData
    .if xax != NULL
      invoke GvApi_pCloseThemeData, [xsi].hThemeBtn
    .endif
    m2z [xsi].hThemeBtn
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.ComboAddString
; Purpose:    Add an item to the list of a combo box or edit combo box column.
; Arguments:  Arg1: Column.
;             Arg2: -> String (target type).
; Return:     eax = Item index or -1 if failed.

Method GridView.ComboAddString, uses xbx xdi xsi, dCol:DWORD, pString:POINTER
  local pTextW:POINTER, dIndex:DWORD

  SetObject xsi
  mov eax, dCol
  .if eax >= [xsi].dColCount
    mov eax, -1
    ExitMethod
  .endif
  mov ecx, sizeof(GV_COLUMN)
  mul ecx
  mov xbx, [xsi].pCols
  add xbx, xax
  .if [xbx].GV_COLUMN.dType != GVCT_COMBOBOX && [xbx].GV_COLUMN.dType != GVCT_EDITCOMBOBOX
    mov eax, -1
    ExitMethod
  .endif
  mov eax, [xbx].GV_COLUMN.dItemCount
  inc eax
  invoke GvGrowArray, addr [xbx].GV_COLUMN.pItems, addr [xbx].GV_COLUMN.dItemLimit, eax, \
                      sizeof(GV_ITEM)
  .if eax == FALSE
    mov eax, -1
    ExitMethod
  .endif
  invoke GvStrNewT, pString
  mov pTextW, xax
  ;Sorted insertion position
  mov dIndex, 0
  mov eax, dIndex
  .while eax < [xbx].GV_COLUMN.dItemCount
    mov ecx, sizeof(GV_ITEM)
    mul ecx
    add xax, [xbx].GV_COLUMN.pItems
    invoke GvCompareW, pTextW, [xax].GV_ITEM.pText
    .break .if sdword ptr eax < 0
    inc dIndex
    mov eax, dIndex
  .endw
  ;Make room
  mov eax, dIndex
  mov ecx, sizeof(GV_ITEM)
  mul ecx
  mov xdi, [xbx].GV_COLUMN.pItems
  add xdi, xax                                          ;xdi -> insertion position
  mov eax, [xbx].GV_COLUMN.dItemCount
  sub eax, dIndex
  mov ecx, sizeof(GV_ITEM)
  mul ecx
  .if eax != 0
    lea xcx, [xdi + sizeof(GV_ITEM)]
    invoke MemShift, xcx, xdi, eax
  .endif
  m2m [xdi].GV_ITEM.pText, pTextW, xax
  m2m [xdi].GV_ITEM.dData, [xbx].GV_COLUMN.dItemNext, eax
  inc [xbx].GV_COLUMN.dItemNext
  inc [xbx].GV_COLUMN.dItemCount
  OCall xsi.Invalidate
  mov eax, dIndex
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.ComboClear
; Purpose:    Remove all items of the list of a combo box or edit combo box column.
; Arguments:  Arg1: Column.
; Return:     Nothing.

Method GridView.ComboClear, uses xbx xdi xsi, dCol:DWORD
  SetObject xsi
  mov eax, dCol
  .if eax < [xsi].dColCount
    mov ecx, sizeof(GV_COLUMN)
    mul ecx
    mov xbx, [xsi].pCols
    add xbx, xax
    mov edi, [xbx].GV_COLUMN.dItemCount
    .while edi != 0
      dec edi
      mov eax, edi
      mov ecx, sizeof(GV_ITEM)
      mul ecx
      add xax, [xbx].GV_COLUMN.pItems
      invoke StrDispose, [xax].GV_ITEM.pText
    .endw
    m2z [xbx].GV_COLUMN.dItemCount
    m2z [xbx].GV_COLUMN.dItemNext
    OCall xsi.Invalidate
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.ComboFindString
; Purpose:    Find an item of the list of a combo box or edit combo box column (case insensitive).
; Arguments:  Arg1: Column.
;             Arg2: -> String (target type).
; Return:     eax = Item index or -1 if not found.

Method GridView.ComboFindString, uses xbx xdi xsi, dCol:DWORD, pString:POINTER
  local wBuffer[GV_BUFFER_CHARS]:CHRW

  SetObject xsi
  mov eax, dCol
  .if eax < [xsi].dColCount
    mov ecx, sizeof(GV_COLUMN)
    mul ecx
    mov xbx, [xsi].pCols
    add xbx, xax
    invoke GvStrFromT, addr wBuffer, pString, lengthof(wBuffer)
    xor edi, edi
    .while edi < [xbx].GV_COLUMN.dItemCount
      mov eax, edi
      mov ecx, sizeof(GV_ITEM)
      mul ecx
      add xax, [xbx].GV_COLUMN.pItems
      invoke GvCompareW, addr wBuffer, [xax].GV_ITEM.pText
      .if eax == 0
        mov eax, edi
        ExitMethod
      .endif
      inc edi
    .endw
  .endif
  mov eax, -1
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.DeleteAllColumns
; Purpose:    Delete all rows and columns.
; Arguments:  None.
; Return:     Nothing.

Method GridView.DeleteAllColumns, uses xbx xsi
  SetObject xsi
  OCall xsi.DeleteAllRows
  mov ebx, [xsi].dColCount
  .while ebx != 0
    dec ebx
    mov eax, ebx
    mov ecx, sizeof(GV_COLUMN)
    mul ecx
    add xax, [xsi].pCols
    OCall xsi.FreeColumn, xax
  .endw
  m2z [xsi].dColCount
  m2z [xsi].dCurCol
  m2z [xsi].dTotalWidth
  m2z [xsi].dScrollX
  OCall xsi.UpdateScrollBars
  OCall xsi.Invalidate
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.DeleteAllRows
; Purpose:    Delete all rows.
; Arguments:  None.
; Return:     Nothing.

Method GridView.DeleteAllRows, uses xbx xsi
  SetObject xsi
  .if [xsi].hEditor != 0
    OCall xsi.EndEdit, TRUE
  .endif
  mov ebx, [xsi].dRowCount
  .while ebx != 0
    dec ebx
    mov xax, [xsi].pRows
    OCall xsi.FreeRow, POINTER ptr [xax + sizeof(POINTER)*xbx]
  .endw
  m2z [xsi].dRowCount
  m2z [xsi].dCurRow
  m2z [xsi].dTopRow
  OCall xsi.UpdateScrollBars
  OCall xsi.Invalidate
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.DeleteRow
; Purpose:    Delete a row.
; Arguments:  Arg1: Row.
; Return:     Nothing.

Method GridView.DeleteRow, uses xbx xdi xsi, dRow:DWORD
  SetObject xsi
  mov ebx, dRow
  .if ebx < [xsi].dRowCount
    .if [xsi].hEditor != 0
      OCall xsi.EndEdit, TRUE
    .endif
    mov xdi, [xsi].pRows
    OCall xsi.FreeRow, POINTER ptr [xdi + sizeof(POINTER)*xbx]
    mov eax, [xsi].dRowCount
    sub eax, ebx
    dec eax
    .if eax != 0
      shl eax, $Log2(sizeof(POINTER))
      lea xcx, [xdi + sizeof(POINTER)*xbx]
      lea xdx, [xcx + sizeof(POINTER)]
      invoke MemShift, xcx, xdx, eax
    .endif
    dec [xsi].dRowCount
    mov eax, [xsi].dCurRow
    .if eax > ebx
      dec [xsi].dCurRow
    .endif
    mov eax, [xsi].dRowCount
    .if eax == 0
      m2z [xsi].dCurRow
    .elseif [xsi].dCurRow >= eax
      dec eax
      mov [xsi].dCurRow, eax
    .endif
    OCall xsi.UpdateScrollBars
    OCall xsi.Invalidate
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.Dispatch
; Purpose:    Dispatching of window messages.
; Arguments:  Arg1: Window handle.
;             Arg2: Message identifier.
;             Arg3: First message parameter.
;             Arg4: Second message parameter.
; Return:     eax = This value is the result of the message processing and depends on the message.

Method GridView.Dispatch, uses xsi, hWnd:HWND, uMsg:DWORD, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov eax, uMsg
  .if eax >= GVM_FIRST && eax <= GVM_LAST
    OCall xsi.OnGridMessage, uMsg, wParam, lParam
  .else
    DispatchEvent <DefWindowProc, hWnd>                 ;xsi -> Object instance
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.Done
; Purpose:    Finalize the GridView object.
; Arguments:  None.
; Return:     Nothing.

Method GridView.Done, uses xsi
  SetObject xsi
  OCall xsi.DeleteAllColumns
  .if [xsi].pCols != NULL
    MemFree [xsi].pCols
    m2z [xsi].pCols
  .endif
  .if [xsi].pRows != NULL
    MemFree [xsi].pRows
    m2z [xsi].pRows
  .endif
  OCall xsi.CloseThemes
  .if [xsi].hMemDC != 0
    invoke SelectObject, [xsi].hMemDC, [xsi].hPrvBmp
    invoke DeleteDC, [xsi].hMemDC
    m2z [xsi].hMemDC
  .endif
  .if [xsi].hMemBmp != 0
    invoke DeleteObject, [xsi].hMemBmp
    m2z [xsi].hMemBmp
  .endif
  .if [xsi].hOwnFont != 0
    invoke DeleteObject, [xsi].hOwnFont
    m2z [xsi].hOwnFont
  .endif
  .if [xsi].hBackBrush != 0
    invoke DeleteObject, [xsi].hBackBrush
    m2z [xsi].hBackBrush
  .endif
  .if [xsi].hWnd != 0
    invoke SetWindowLongPtr, [xsi].hWnd, GWLP_USERDATA, NULL
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.DrawCell
; Purpose:    Draw the content of a cell. Background and text color are already set.
; Arguments:  Arg1: DC HANDLE.
;             Arg2: -> GV_COLUMN.
;             Arg3: -> GV_ROW.
;             Arg4: Column index.
;             Arg5: -> Cell RECT.
; Return:     Nothing.

Method GridView.DrawCell, uses xbx xdi xsi, hDC:HDC, pCol:PGV_COLUMN, pRow:PGV_ROW, \
                                             dCol:DWORD, pRect:PRECT
  local Rct:RECT, BtnRct:RECT, xSlot:XWORD, wBuffer[64]:CHRW, dFormat:DWORD
  local dSize:DWORD, PartSize:POINT, sdX:SDWORD, sdY:SDWORD, dCX:DWORD, dCY:DWORD
  local hPen:HPEN, hPrvPen:HPEN, Pts[3]:POINT, dState:DWORD

  SetObject xsi
  mov xbx, pCol
  mov xcx, pRow
  mov eax, dCol
  mov xax, [xcx + sizeof(GV_ROW) + sizeof(POINTER)*xax]
  mov xSlot, xax
  invoke CopyRect, addr Rct, pRect
  mov eax, [xsi].dPadding
  add Rct.left, eax
  sub Rct.right, eax
  mov eax, [xbx].GV_COLUMN.dCellAlign
  and eax, 3
  or eax, DT_SINGLELINE or DT_VCENTER or DT_NOPREFIX or DT_END_ELLIPSIS
  mov dFormat, eax

  mov eax, [xbx].GV_COLUMN.dType
  .if eax == GVCT_EDITTEXT || eax == GVCT_EDITCOMBOBOX || \
      (eax == GVCT_USER && [xbx].GV_COLUMN.dTextMax == 0)
    .if xSlot != NULL
      invoke DrawTextW, hDC, xSlot, -1, addr Rct, dFormat
    .endif

  .elseif eax == GVCT_EDITLONG || eax == GVCT_DATE || eax == GVCT_TIME
    invoke sdword2decW, addr wBuffer, DWORD ptr xSlot
    invoke DrawTextW, hDC, addr wBuffer, -1, addr Rct, dFormat

  .elseif eax == GVCT_COMBOBOX
    invoke GvItemTextByData, xbx, DWORD ptr xSlot
    .if xax != NULL
      mov xSlot, xax
      invoke DrawTextW, hDC, xSlot, -1, addr Rct, dFormat
    .endif

  .elseif eax == GVCT_HOTKEY
    invoke GvHotKeyText, DWORD ptr xSlot, addr wBuffer, lengthof(wBuffer)
    invoke DrawTextW, hDC, addr wBuffer, -1, addr Rct, dFormat

  .elseif eax == GVCT_CHECKBOX
    ;Box size: 13 pixels at 96 DPI
    invoke MulDiv, 13, [xsi].dDpi, 96
    mov dSize, eax
    mov dCX, eax
    mov dCY, eax
    .if [xsi].hThemeBtn != 0
      mov xax, GvApi_pGetThemePartSize
      .if xax != NULL
        invoke GvApi_pGetThemePartSize, [xsi].hThemeBtn, hDC, GV_BP_CHECKBOX, \
                                        GV_CBS_CHECKEDNORMAL, NULL, GV_TS_TRUE, addr PartSize
        .if eax == S_OK
          m2m dCX, PartSize.x, eax
          m2m dCY, PartSize.y, eax
        .endif
      .endif
    .endif
    mov xdi, pRect
    mov eax, [xdi].RECT.right
    add eax, [xdi].RECT.left
    sub eax, dCX
    sar eax, 1
    mov BtnRct.left, eax
    add eax, dCX
    mov BtnRct.right, eax
    mov eax, [xdi].RECT.bottom
    add eax, [xdi].RECT.top
    sub eax, dCY
    sar eax, 1
    mov BtnRct.top, eax
    add eax, dCY
    mov BtnRct.bottom, eax
    .if [xsi].hThemeBtn != 0
      mov dState, GV_CBS_UNCHECKEDNORMAL
      .if DWORD ptr xSlot & 1
        mov dState, GV_CBS_CHECKEDNORMAL
      .endif
      invoke GvApi_pDrawThemeBackground, [xsi].hThemeBtn, hDC, GV_BP_CHECKBOX, dState, \
                                         addr BtnRct, NULL
    .else
      ;Flat check box drawn with the scheme colors
      invoke GvFillRect, hDC, addr BtnRct, [xsi].Colors.dBack
      invoke MulDiv, 1, [xsi].dDpi, 96
      invoke GvFrameRect, hDC, addr BtnRct, [xsi].Colors.dText, eax
      .if DWORD ptr xSlot & 1
        invoke InflateRect, addr BtnRct, -2, -2
        invoke GvFillRect, hDC, addr BtnRct, [xsi].Colors.dFocus
        ;Check mark
        invoke MulDiv, 2, [xsi].dDpi, 96
        invoke CreatePen, PS_SOLID, eax, [xsi].Colors.dSelText
        mov hPen, xax
        invoke SelectObject, hDC, hPen
        mov hPrvPen, xax
        mov eax, BtnRct.right
        sub eax, BtnRct.left                            ;eax = inner size
        mov ecx, eax
        shr ecx, 2
        mov edx, BtnRct.left
        add edx, ecx
        mov Pts[0*sizeof(POINT)].x, edx
        mov edx, BtnRct.top
        shr eax, 1
        add edx, eax
        mov Pts[0*sizeof(POINT)].y, edx
        mov eax, BtnRct.right
        sub eax, BtnRct.left
        mov ecx, eax
        mov edx, ecx
        shr edx, 1
        sub edx, 1
        add edx, BtnRct.left
        mov Pts[1*sizeof(POINT)].x, edx
        mov edx, BtnRct.bottom
        shr ecx, 2
        sub edx, ecx
        mov Pts[1*sizeof(POINT)].y, edx
        mov edx, BtnRct.right
        shr eax, 3
        sub edx, eax
        sub edx, 1
        mov Pts[2*sizeof(POINT)].x, edx
        mov edx, BtnRct.top
        add edx, eax
        add edx, 1
        mov Pts[2*sizeof(POINT)].y, edx
        invoke Polyline, hDC, addr Pts, 3
        invoke SelectObject, hDC, hPrvPen
        invoke DeleteObject, hPen
      .endif
    .endif

  .elseif eax == GVCT_BUTTON || eax == GVCT_EDITBUTTON
    invoke CopyRect, addr BtnRct, pRect
    .if [xbx].GV_COLUMN.dType == GVCT_EDITBUTTON
      mov eax, BtnRct.right
      sub eax, [xsi].dRowHeightUse
      mov BtnRct.left, eax
      mov Rct.right, eax
      .if xSlot != NULL
        invoke DrawTextW, hDC, xSlot, -1, addr Rct, dFormat
      .endif
    .endif
    invoke InflateRect, addr BtnRct, -1, -1
    .if [xsi].hThemeBtn != 0
      invoke GvApi_pDrawThemeBackground, [xsi].hThemeBtn, hDC, GV_BP_PUSHBUTTON, GV_PBS_NORMAL, \
                                         addr BtnRct, NULL
    .else
      invoke GvFillRect, hDC, addr BtnRct, [xsi].Colors.dBtnFace
      invoke GvFrameRect, hDC, addr BtnRct, [xsi].Colors.dHdrLine, 1
    .endif
    invoke GetTextColor, hDC
    mov dSize, eax
    invoke SetTextColor, hDC, [xsi].Colors.dBtnText
    .if [xbx].GV_COLUMN.dType == GVCT_EDITBUTTON
      invoke DrawTextW, hDC, offset wszGvEllipsis, -1, addr BtnRct, \
                        DT_SINGLELINE or DT_VCENTER or DT_CENTER or DT_NOPREFIX
    .elseif xSlot != NULL
      invoke DrawTextW, hDC, xSlot, -1, addr BtnRct, \
                        DT_SINGLELINE or DT_VCENTER or DT_CENTER or DT_NOPREFIX or DT_END_ELLIPSIS
    .endif
    invoke SetTextColor, hDC, dSize

  .elseif eax == GVCT_IMAGE
    .if [xbx].GV_COLUMN.hImageList != 0
      invoke ImageList_GetIconSize, [xbx].GV_COLUMN.hImageList, addr dCX, addr dCY
      mov xdi, pRect
      mov eax, [xdi].RECT.right
      add eax, [xdi].RECT.left
      sub eax, dCX
      sar eax, 1
      mov sdX, eax
      mov eax, [xdi].RECT.bottom
      add eax, [xdi].RECT.top
      sub eax, dCY
      sar eax, 1
      mov sdY, eax
      invoke ImageList_Draw, [xbx].GV_COLUMN.hImageList, DWORD ptr xSlot, hDC, sdX, sdY, \
                             ILD_TRANSPARENT
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.EndEdit
; Purpose:    End the in-place editing.
; Arguments:  Arg1: TRUE to discard the changes.
; Return:     Nothing.

Method GridView.EndEdit, uses xbx xdi xsi, dCancel:DWORD
  local Notify:GV_NOTIFY, hEdit:HWND, dCol:DWORD, dRow:DWORD
  local cBuffer[GV_BUFFER_CHARS]:CHR, wBuffer[GV_BUFFER_CHARS]:CHRW

  SetObject xsi
  .if [xsi].hEditor == 0 || [xsi].dInEndEdit != FALSE
    ExitMethod
  .endif
  mov [xsi].dInEndEdit, TRUE
  m2m hEdit, [xsi].hEditor, xax
  m2m dCol, [xsi].dEditCol, eax
  m2m dRow, [xsi].dEditRow, eax

  ;Read the edited value
  mov DWORD ptr cBuffer, 0
  mov eax, [xsi].dEditType
  .if eax == GVCT_EDITTEXT || eax == GVCT_EDITBUTTON || eax == GVCT_EDITCOMBOBOX
    invoke GetWindowTextW, hEdit, addr wBuffer, lengthof(wBuffer)
    invoke GvStrToT, addr cBuffer, addr wBuffer, lengthof(cBuffer)
  .elseif eax == GVCT_EDITLONG
    invoke GetWindowTextW, hEdit, addr wBuffer, lengthof(wBuffer)
    invoke GvParseLongW, addr wBuffer
    mov DWORD ptr cBuffer, eax
  .elseif eax == GVCT_COMBOBOX
    invoke SendMessageW, hEdit, CB_GETCURSEL, 0, 0
    .if eax == CB_ERR
      mov dCancel, TRUE
    .else
      invoke SendMessageW, hEdit, CB_GETITEMDATA, xax, 0
      mov DWORD ptr cBuffer, eax
    .endif
  .elseif eax == GVCT_HOTKEY
    invoke SendMessageW, hEdit, HKM_GETHOTKEY, 0, 0
    movzx eax, ax
    mov DWORD ptr cBuffer, eax
  .endif

  ;Remove the editor
  m2z [xsi].hEditor
  invoke GetFocus
  .if xax == hEdit
    invoke SetFocus, [xsi].hWnd
  .else
    invoke IsChild, hEdit, xax
    .if eax != FALSE
      invoke SetFocus, [xsi].hWnd
    .endif
  .endif
  invoke DestroyWindow, hEdit

  ;Store the value
  .if dCancel == FALSE
    mov eax, dRow
    .if eax < [xsi].dRowCount
      invoke GvNotify, xsi, addr Notify, GVN_AFTEREDIT, dCol, dRow, addr cBuffer
      .if eax == FALSE
        OCall xsi.UpdateCell, dRow, dCol, addr cBuffer
      .endif
    .endif
  .endif
  mov [xsi].dInEndEdit, FALSE
  OCall xsi.Invalidate
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.EnsureVisible
; Purpose:    Scroll a cell into the visible area.
; Arguments:  Arg1: Column.
;             Arg2: Row.
; Return:     Nothing.

Method GridView.EnsureVisible, uses xbx xsi, dCol:DWORD, dRow:DWORD
  local sdLeft:SDWORD, sdRight:SDWORD

  SetObject xsi
  ;Vertical
  mov eax, dRow
  .if eax < [xsi].dRowCount
    .if eax < [xsi].dTopRow
      OCall xsi.SetTopRow, dRow
    .else
      mov ecx, [xsi].dTopRow
      add ecx, [xsi].dVisRows
      .if eax >= ecx
        sub eax, [xsi].dVisRows
        inc eax
        OCall xsi.SetTopRow, eax
      .endif
    .endif
  .endif
  ;Horizontal
  mov eax, dCol
  .if eax < [xsi].dColCount
    xor edx, edx                                        ;Left position
    xor ebx, ebx
    mov xcx, [xsi].pCols
    .while ebx < dCol
      add edx, [xcx].GV_COLUMN.dWidth
      add xcx, sizeof(GV_COLUMN)
      inc ebx
    .endw
    mov sdLeft, edx
    add edx, [xcx].GV_COLUMN.dWidth
    mov sdRight, edx
    mov eax, sdLeft
    .if eax < [xsi].dScrollX
      OCall xsi.SetScrollX, sdLeft
    .else
      mov eax, sdRight
      sub eax, [xsi].ClientSize.x
      .if sdword ptr eax > sdword ptr [xsi].dScrollX
        .if eax > sdLeft
          mov eax, sdLeft
        .endif
        OCall xsi.SetScrollX, eax
      .endif
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.FreeColumn
; Purpose:    Release the strings and items of a column.
; Arguments:  Arg1: -> GV_COLUMN.
; Return:     Nothing.

Method GridView.FreeColumn, uses xbx xsi, pCol:PGV_COLUMN
  SetObject xsi
  mov xbx, pCol
  .while [xbx].GV_COLUMN.dItemCount != 0
    dec [xbx].GV_COLUMN.dItemCount
    mov eax, [xbx].GV_COLUMN.dItemCount
    mov ecx, sizeof(GV_ITEM)
    mul ecx
    add xax, [xbx].GV_COLUMN.pItems
    invoke StrDispose, [xax].GV_ITEM.pText
  .endw
  .if [xbx].GV_COLUMN.pItems != NULL
    MemFree [xbx].GV_COLUMN.pItems
    m2z [xbx].GV_COLUMN.pItems
  .endif
  m2z [xbx].GV_COLUMN.dItemLimit
  invoke StrDispose, [xbx].GV_COLUMN.pHdrText
  m2z [xbx].GV_COLUMN.pHdrText
  invoke StrDispose, [xbx].GV_COLUMN.pFormat
  m2z [xbx].GV_COLUMN.pFormat
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.FreeRow
; Purpose:    Release a row and the data of its cells.
; Arguments:  Arg1: -> GV_ROW.
; Return:     Nothing.

Method GridView.FreeRow, uses xbx xdi xsi, pRow:PGV_ROW
  local dCol:DWORD

  SetObject xsi
  .if pRow == NULL
    ExitMethod
  .endif
  mov xbx, [xsi].pCols
  mov dCol, 0
  .while TRUE
    mov eax, dCol
    .break .if eax >= [xsi].dColCount
    mov xdi, pRow
    mov xdi, [xdi + sizeof(GV_ROW) + sizeof(POINTER)*xax]
    .if xdi != NULL
      invoke GvIsTextCell, xbx
      .if eax != FALSE
        invoke StrDispose, xdi
      .else
        invoke GvIsBlobCell, xbx
        .if eax != FALSE
          MemFree xdi
        .endif
      .endif
    .endif
    add xbx, sizeof(GV_COLUMN)
    inc dCol
  .endw
  MemFree pRow
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.GetCellData
; Purpose:    Copy the data of a cell to a buffer.
;             Text cells: string of the target type (max. GV_BUFFER_CHARS characters).
;             Fixed size user cells: dTextMax BYTEs. All other cells: DWORD.
; Arguments:  Arg1: Row.
;             Arg2: Column.
;             Arg3: -> Buffer.
; Return:     eax = TRUE if succeeded.

Method GridView.GetCellData, uses xbx xdi xsi, dRow:DWORD, dCol:DWORD, pBuffer:POINTER
  SetObject xsi
  mov eax, dRow
  mov ecx, dCol
  .if eax >= [xsi].dRowCount || ecx >= [xsi].dColCount || pBuffer == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov xdx, [xsi].pRows
  mov xdx, [xdx + sizeof(POINTER)*xax]
  mov xdi, [xdx + sizeof(GV_ROW) + sizeof(POINTER)*xcx]  ;xdi = slot
  mov eax, ecx
  mov ecx, sizeof(GV_COLUMN)
  mul ecx
  mov xbx, [xsi].pCols
  add xbx, xax
  invoke GvIsTextCell, xbx
  .if eax != FALSE
    invoke GvStrToT, pBuffer, xdi, GV_BUFFER_CHARS
  .else
    invoke GvIsBlobCell, xbx
    .if eax != FALSE
      .if xdi != NULL
        invoke MemClone, pBuffer, xdi, [xbx].GV_COLUMN.dTextMax
      .else
        invoke MemZero, pBuffer, [xbx].GV_COLUMN.dTextMax
      .endif
    .else
      mov xax, pBuffer
      mov DWORD ptr [xax], edi
    .endif
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.GetCellRect
; Purpose:    Return the rectangle of a cell in client coordinates.
; Arguments:  Arg1: Column.
;             Arg2: Row.
;             Arg3: -> RECT.
; Return:     eax = TRUE if succeeded.

Method GridView.GetCellRect, uses xbx xdi xsi, dCol:DWORD, dRow:DWORD, pRect:PRECT
  SetObject xsi
  mov eax, dCol
  .if eax >= [xsi].dColCount || pRect == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov xdi, pRect
  xor edx, edx
  xor ebx, ebx
  mov xcx, [xsi].pCols
  .while ebx < dCol
    add edx, [xcx].GV_COLUMN.dWidth
    add xcx, sizeof(GV_COLUMN)
    inc ebx
  .endw
  sub edx, [xsi].dScrollX
  mov [xdi].RECT.left, edx
  add edx, [xcx].GV_COLUMN.dWidth
  mov [xdi].RECT.right, edx
  mov eax, dRow
  sub eax, [xsi].dTopRow
  imul eax, [xsi].dRowHeightUse
  add eax, [xsi].dHdrHeightUse
  mov [xdi].RECT.top, eax
  add eax, [xsi].dRowHeightUse
  mov [xdi].RECT.bottom, eax
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.GetCellText
; Purpose:    Return the displayed text of a cell.
; Arguments:  Arg1: Row.
;             Arg2: Column.
;             Arg3: -> Buffer (target type).
;             Arg4: Buffer size in characters.
; Return:     eax = TRUE if succeeded.

Method GridView.GetCellText, uses xbx xdi xsi, dRow:DWORD, dCol:DWORD, pBuffer:POINTER, \
                                                dChars:DWORD
  local wBuffer[64]:CHRW

  SetObject xsi
  mov eax, dRow
  mov ecx, dCol
  .if eax >= [xsi].dRowCount || ecx >= [xsi].dColCount || pBuffer == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov xdx, [xsi].pRows
  mov xdx, [xdx + sizeof(POINTER)*xax]
  mov xdi, [xdx + sizeof(GV_ROW) + sizeof(POINTER)*xcx]  ;xdi = slot
  mov eax, ecx
  mov ecx, sizeof(GV_COLUMN)
  mul ecx
  mov xbx, [xsi].pCols
  add xbx, xax
  invoke GvIsTextCell, xbx
  .if eax != FALSE
    invoke GvStrToT, pBuffer, xdi, dChars
  .else
    mov eax, [xbx].GV_COLUMN.dType
    .if eax == GVCT_COMBOBOX
      invoke GvItemTextByData, xbx, edi
      invoke GvStrToT, pBuffer, xax, dChars
    .elseif eax == GVCT_HOTKEY
      invoke GvHotKeyText, edi, addr wBuffer, lengthof(wBuffer)
      invoke GvStrToT, pBuffer, addr wBuffer, dChars
    .elseif eax == GVCT_USER
      invoke GvStrToT, pBuffer, NULL, dChars
    .else
      invoke sdword2decW, addr wBuffer, edi
      invoke GvStrToT, pBuffer, addr wBuffer, dChars
    .endif
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.HitTest
; Purpose:    Find the element at a client position.
; Arguments:  Arg1: X.
;             Arg2: Y.
;             Arg3: -> GV_HIT.
; Return:     eax = Area GVHA_xxx.

Method GridView.HitTest, uses xbx xdi xsi, sdX:SDWORD, sdY:SDWORD, pHit:PGV_HIT
  local sdPos:SDWORD, sdColLeft:SDWORD, sdColRight:SDWORD, dSepCol:DWORD, dDiff:DWORD
  local dCheck:DWORD

  SetObject xsi
  mov xdi, pHit
  mov [xdi].GV_HIT.dArea, GVHA_NONE
  mov [xdi].GV_HIT.dCol, -1
  mov [xdi].GV_HIT.dRow, -1
  mov [xdi].GV_HIT.dPart, GVHP_NONE
  mov dSepCol, -1
  mov eax, sdX
  add eax, [xsi].dScrollX
  mov sdX, eax                                          ;Grid coordinate
  m2z sdPos
  mov xbx, [xsi].pCols
  xor ecx, ecx
  .while ecx < [xsi].dColCount
    mov edx, [xbx].GV_COLUMN.dWidth
    .if edx != 0
      mov eax, sdPos
      add edx, eax                                      ;edx = right edge
      ;Separator
      mov eax, sdX
      sub eax, edx
      .if sdword ptr eax < 0
        neg eax
      .endif
      .if eax <= [xsi].dSizeTol
        mov dSepCol, ecx
      .endif
      mov eax, sdX
      .if sdword ptr eax >= sdPos && sdword ptr eax < sdword ptr edx
        mov [xdi].GV_HIT.dCol, ecx
        m2m sdColLeft, sdPos, eax
        mov sdColRight, edx
      .endif
      mov sdPos, edx
    .endif
    add xbx, sizeof(GV_COLUMN)
    inc ecx
  .endw

  mov eax, sdY
  .if sdword ptr eax < 0
    ;Nothing
  .elseif eax < [xsi].dHdrHeightUse
    mov [xdi].GV_HIT.dArea, GVHA_HEADER
    .if dSepCol != -1
      m2m [xdi].GV_HIT.dCol, dSepCol, eax
      mov [xdi].GV_HIT.dPart, GVHP_SEPARATOR
    .endif
  .else
    sub eax, [xsi].dHdrHeightUse
    xor edx, edx
    div [xsi].dRowHeightUse
    add eax, [xsi].dTopRow
    .if eax < [xsi].dRowCount && [xdi].GV_HIT.dCol != -1
      mov [xdi].GV_HIT.dRow, eax
      mov [xdi].GV_HIT.dArea, GVHA_CELL
      mov eax, [xdi].GV_HIT.dCol
      mov ecx, sizeof(GV_COLUMN)
      mul ecx
      mov xbx, [xsi].pCols
      add xbx, xax
      mov eax, [xbx].GV_COLUMN.dType
      .if eax == GVCT_EDITBUTTON
        mov eax, sdColRight
        sub eax, [xsi].dRowHeightUse
        .if sdword ptr sdX >= eax
          mov [xdi].GV_HIT.dPart, GVHP_BUTTON
        .endif
      .elseif eax == GVCT_BUTTON
        mov [xdi].GV_HIT.dPart, GVHP_BUTTON
      .elseif eax == GVCT_CHECKBOX
        invoke MulDiv, 16, [xsi].dDpi, 96
        mov dCheck, eax                                 ;Generous hit box
        mov eax, sdColLeft
        add eax, sdColRight
        sar eax, 1                                      ;Center
        mov ecx, sdX
        sub ecx, eax
        .if sdword ptr ecx < 0
          neg ecx
        .endif
        mov eax, dCheck
        shr eax, 1
        .if ecx <= eax
          mov [xdi].GV_HIT.dPart, GVHP_CHECK
        .endif
      .endif
    .endif
  .endif
  mov eax, [xdi].GV_HIT.dArea
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.Init
; Purpose:    Initialize the GridView object.
; Arguments:  Arg1: -> Owner object.
;             Arg2: Parent window HANDLE.
;             Arg3: -> Definition structure.
; Return:     Nothing.

Method GridView.Init, uses xbx xsi, pOwner:POINTER, hParent:HWND, pDefStruc:PDEF_GRIDVIEW
  SetObject xsi
  m2m [xsi].hParent, hParent, xax
  mov xbx, pDefStruc
  assume xbx:PDEF_GRIDVIEW
  mov eax, [xbx].dStyle
  or eax, WS_CHILD or WS_VISIBLE
  invoke CreateWindowEx, [xbx].dExStyle, offset(szGridViewClass), [xbx].pTitle, \
                         eax, [xbx].sdPosX, [xbx].sdPosY, [xbx].dWidth, [xbx].dHeight, \
                         hParent, [xbx].xCtlID, hInstance, pSelf
  assume xbx:NOTHING
  ACall xsi.Init, pOwner, xax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.InitRes
; Purpose:    Initialize the GridView object from a resource.
; Arguments:  Arg1: GridView window handle.
; Return:     Nothing.
; Note:       WM_GETOBJECTINSTANCE may fail if the dialog has not processed WM_INITDIALOG yet.

Method GridView.InitRes, uses xsi, hWnd:HWND
  SetObject xsi
  invoke GetParent, hWnd
  mov [xsi].hParent, xax
  .if xax != 0
    invoke SendMessage, xax, WM_GETOBJECTINSTANCE, 0, 0 ;Get instance POINTER of the parent object
  .endif
  ACall xsi.Init, xax, hWnd
  BitSet [xsi].dFlags, GVWF_RESOURCE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.Invalidate
; Purpose:    Invalidate the client area (if the window exists).
; Arguments:  None.
; Return:     Nothing.

Method GridView.Invalidate, uses xsi
  SetObject xsi
  .if [xsi].hWnd != 0
    invoke InvalidateRect, [xsi].hWnd, NULL, FALSE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.InsertRow
; Purpose:    Insert a row.
; Arguments:  Arg1: Row index. -1 or an index >= row count appends the row.
;             Arg2: -> Row data or NULL: one POINTER sized slot per column. Text cells: -> string
;                   (target type) or NULL. Fixed size user cells: -> data if dTextMax > 4,
;                   otherwise the data itself. All other cells: DWORD value.
; Return:     eax = Row index or -1 if failed.

Method GridView.InsertRow, uses xbx xdi xsi, dIndex:DWORD, pRowData:POINTER
  local pRow:PGV_ROW, dCol:DWORD, pSlot:POINTER, pBlob:POINTER

  SetObject xsi
  .if [xsi].dColCount == 0
    mov eax, -1
    ExitMethod
  .endif
  mov eax, [xsi].dRowCount
  inc eax
  invoke GvGrowArray, addr [xsi].pRows, addr [xsi].dRowLimit, eax, sizeof(POINTER)
  .if eax == FALSE
    mov eax, -1
    ExitMethod
  .endif
  mov eax, [xsi].dColCount
  shl eax, $Log2(sizeof(POINTER))
  add eax, sizeof(GV_ROW)
  MemAlloc xax, MEM_INIT_ZERO
  .if xax == NULL
    mov eax, -1
    ExitMethod
  .endif
  mov pRow, xax
  mov [xax].GV_ROW.dBackColor, -1
  mov [xax].GV_ROW.dTextColor, -1

  .if pRowData != NULL
    mov xbx, [xsi].pCols
    mov dCol, 0
    .while TRUE
      mov eax, dCol
      .break .if eax >= [xsi].dColCount
      mov xcx, pRowData
      lea xcx, [xcx + sizeof(POINTER)*xax]
      mov pSlot, xcx                                    ;-> caller slot
      mov xdi, pRow
      lea xdi, [xdi + sizeof(GV_ROW) + sizeof(POINTER)*xax]   ;-> row slot
      invoke GvIsTextCell, xbx
      .if eax != FALSE
        mov xcx, pSlot
        invoke GvStrNewT, POINTER ptr [xcx]
        mov [xdi], xax
      .else
        invoke GvIsBlobCell, xbx
        .if eax != FALSE
          mov eax, [xbx].GV_COLUMN.dTextMax
          MemAlloc xax, MEM_INIT_ZERO
          .if xax != NULL
            mov [xdi], xax
            mov pBlob, xax
            mov xcx, pSlot
            .if [xbx].GV_COLUMN.dTextMax > 4
              mov xcx, [xcx]                            ;The slot holds a pointer to the data
            .endif
            mov xax, xcx
            .if xax != NULL
              invoke MemClone, pBlob, xax, [xbx].GV_COLUMN.dTextMax
            .endif
          .endif
        .else
          mov xcx, pSlot
          mov eax, DWORD ptr [xcx]
          mov [xdi], xax                                ;Zero extended
        .endif
      .endif
      add xbx, sizeof(GV_COLUMN)
      inc dCol
    .endw
  .endif

  ;Insert the row pointer
  mov eax, dIndex
  .if eax > [xsi].dRowCount
    mov eax, [xsi].dRowCount
  .endif
  mov dIndex, eax
  mov xdi, [xsi].pRows
  lea xdi, [xdi + sizeof(POINTER)*xax]
  mov ecx, [xsi].dRowCount
  sub ecx, eax
  .if ecx != 0
    shl ecx, $Log2(sizeof(POINTER))
    mov eax, ecx
    lea xdx, [xdi + sizeof(POINTER)]
    invoke MemShift, xdx, xdi, eax
  .endif
  m2m POINTER ptr [xdi], pRow, xax
  mov eax, dIndex
  .if [xsi].dRowCount != 0 && eax <= [xsi].dCurRow
    inc [xsi].dCurRow
  .endif
  inc [xsi].dRowCount
  OCall xsi.UpdateScrollBars
  OCall xsi.Invalidate
  mov eax, dIndex
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.LoadColors
; Purpose:    Load the colors of the active scheme and apply the user colors.
; Arguments:  None.
; Return:     Nothing.

Method GridView.LoadColors, uses xbx xdi xsi
  SetObject xsi
  lea xdi, [xsi].Colors
  .if [xsi].dScheme == GVCS_DARK
    mov [xdi].GV_COLORS.dBack,    $RGB( 32,  32,  32)
    mov [xdi].GV_COLORS.dText,    $RGB(224, 224, 224)
    mov [xdi].GV_COLORS.dGrid,    $RGB( 60,  60,  60)
    mov [xdi].GV_COLORS.dHdrBack, $RGB( 43,  43,  43)
    mov [xdi].GV_COLORS.dHdrText, $RGB(224, 224, 224)
    mov [xdi].GV_COLORS.dHdrLine, $RGB( 80,  80,  80)
    mov [xdi].GV_COLORS.dSelBack, $RGB(  0,  84, 153)
    mov [xdi].GV_COLORS.dSelText, $RGB(255, 255, 255)
    mov [xdi].GV_COLORS.dFocus,   $RGB( 96, 170, 255)
    mov [xdi].GV_COLORS.dBtnFace, $RGB( 58,  58,  58)
    mov [xdi].GV_COLORS.dBtnText, $RGB(224, 224, 224)
  .elseif [xsi].dScheme == GVCS_LIGHT
    mov [xdi].GV_COLORS.dBack,    $RGB(255, 255, 255)
    mov [xdi].GV_COLORS.dText,    $RGB(  0,   0,   0)
    mov [xdi].GV_COLORS.dGrid,    $RGB(225, 225, 225)
    mov [xdi].GV_COLORS.dHdrBack, $RGB(243, 243, 243)
    mov [xdi].GV_COLORS.dHdrText, $RGB(  0,   0,   0)
    mov [xdi].GV_COLORS.dHdrLine, $RGB(200, 200, 200)
    mov [xdi].GV_COLORS.dSelBack, $RGB(204, 232, 255)
    mov [xdi].GV_COLORS.dSelText, $RGB(  0,   0,   0)
    mov [xdi].GV_COLORS.dFocus,   $RGB(  0, 120, 215)
    mov [xdi].GV_COLORS.dBtnFace, $RGB(225, 225, 225)
    mov [xdi].GV_COLORS.dBtnText, $RGB(  0,   0,   0)
  .else
    invoke GetSysColor, COLOR_WINDOW
    mov [xdi].GV_COLORS.dBack, eax
    invoke GetSysColor, COLOR_WINDOWTEXT
    mov [xdi].GV_COLORS.dText, eax
    invoke GvBlend, [xdi].GV_COLORS.dBack, eax, 40
    mov [xdi].GV_COLORS.dGrid, eax
    invoke GetSysColor, COLOR_BTNFACE
    mov [xdi].GV_COLORS.dHdrBack, eax
    mov [xdi].GV_COLORS.dBtnFace, eax
    invoke GetSysColor, COLOR_BTNTEXT
    mov [xdi].GV_COLORS.dHdrText, eax
    mov [xdi].GV_COLORS.dBtnText, eax
    invoke GetSysColor, COLOR_BTNSHADOW
    mov [xdi].GV_COLORS.dHdrLine, eax
    invoke GetSysColor, COLOR_HIGHLIGHT
    mov [xdi].GV_COLORS.dSelBack, eax
    mov [xdi].GV_COLORS.dFocus, eax
    invoke GetSysColor, COLOR_HIGHLIGHTTEXT
    mov [xdi].GV_COLORS.dSelText, eax
  .endif

  ;User colors
  xor ebx, ebx
  .while ebx < GVC_COUNT
    bt [xsi].dUserColors, ebx
    .if CARRY?
      lea xcx, [xsi].UserColors
      mov eax, [xcx + 4*xbx]
      lea xcx, [xsi].Colors
      mov [xcx + 4*xbx], eax
    .endif
    inc ebx
  .endw

  .if [xsi].hBackBrush != 0
    invoke DeleteObject, [xsi].hBackBrush
  .endif
  invoke CreateSolidBrush, [xsi].Colors.dBack
  mov [xsi].hBackBrush, xax

  ;Dark scroll bars
  ;SetWindowTheme sends WM_THEMECHANGED synchronously and OnThemeChanged calls LoadColors again.
  ;It is only called when the state changes, and the flag is set before the call, otherwise the
  ;recursion never ends (stack overflow).
  mov xax, GvApi_pSetWindowTheme
  .if xax != NULL && [xsi].hWnd != 0
    .if [xsi].dScheme == GVCS_DARK
      .if [xsi].dDarkApplied == FALSE
        mov [xsi].dDarkApplied, TRUE
        invoke GvApi_pSetWindowTheme, [xsi].hWnd, offset wszGvDarkExplorer, NULL
      .endif
    .elseif [xsi].dDarkApplied != FALSE
      mov [xsi].dDarkApplied, FALSE
      invoke GvApi_pSetWindowTheme, [xsi].hWnd, NULL, NULL
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.MoveRow
; Purpose:    Move a row.
; Arguments:  Arg1: Source row.
;             Arg2: Destination row.
; Return:     Nothing.

Method GridView.MoveRow, uses xbx xdi xsi, dFrom:DWORD, dTo:DWORD
  local pRow:PGV_ROW

  SetObject xsi
  mov eax, dFrom
  mov ecx, dTo
  mov edx, [xsi].dRowCount
  .if eax < edx && ecx < edx && eax != ecx
    .if [xsi].hEditor != 0
      OCall xsi.EndEdit, FALSE
    .endif
    mov xdi, [xsi].pRows
    mov eax, dFrom
    m2m pRow, [xdi + sizeof(POINTER)*xax], xcx
    mov ecx, dTo
    .if eax < ecx
      ;Shift the rows in between up
      lea xbx, [xdi + sizeof(POINTER)*xax]                ;xbx -> from
      sub ecx, eax
      shl ecx, $Log2(sizeof(POINTER))
      mov eax, ecx
      lea xdx, [xbx + sizeof(POINTER)]
      invoke MemShift, xbx, xdx, eax
    .else
      ;Shift the rows in between down
      lea xbx, [xdi + sizeof(POINTER)*xcx]                ;xbx -> to
      sub eax, ecx
      shl eax, $Log2(sizeof(POINTER))
      lea xdx, [xbx + sizeof(POINTER)]
      invoke MemShift, xdx, xbx, eax
    .endif
    mov eax, dTo
    m2m POINTER ptr [xdi + sizeof(POINTER)*xax], pRow, xcx
    OCall xsi.Invalidate
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnCaptureChanged
; Purpose:    Event procedure for WM_CAPTURECHANGED message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnCaptureChanged, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov [xsi].dSizeCol, -1
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnChar
; Purpose:    Event procedure for WM_CHAR message. A printable character starts the editing of
;             a text or number cell and is passed to the editor.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnChar, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local wChar:CHRW, cChar:CHRA

  SetObject xsi
  mov xax, wParam
  .if eax >= 32 && [xsi].dRowCount != 0 && [xsi].hEditor == 0
    mov eax, [xsi].dCurCol
    .if eax < [xsi].dColCount
      mov ecx, sizeof(GV_COLUMN)
      mul ecx
      mov xbx, [xsi].pCols
      add xbx, xax
      mov eax, [xbx].GV_COLUMN.dType
      .if eax == GVCT_EDITTEXT || eax == GVCT_EDITLONG || eax == GVCT_EDITBUTTON || \
          eax == GVCT_EDITCOMBOBOX
        mov xax, wParam
        if TARGET_STR_TYPE eq STR_TYPE_ANSI
          mov cChar, al
          mov wChar, 0
          invoke MultiByteToWideChar, CP_ACP, 0, addr cChar, 1, addr wChar, 1
        else
          mov wChar, ax
        endif
        OCall xsi.BeginEdit, [xsi].dCurCol, [xsi].dCurRow, GVEA_EDIT
        .if xax != 0
          mov xbx, xax
          .if [xsi].dEditType == GVCT_EDITCOMBOBOX
            invoke SendMessageW, xbx, CB_SETEDITSEL, 0, 0FFFF0000h  ;Select all
          .endif
          movzx eax, wChar
          invoke SendMessageW, xbx, WM_CHAR, xax, lParam
        .endif
      .endif
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnCommand
; Purpose:    Event procedure for WM_COMMAND message (notifications of the in-place editor).
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnCommand, uses xsi, wParam:WPARAM, lParam:LPARAM
  local Notify:GV_NOTIFY

  SetObject xsi
  mov xax, lParam
  .if xax != 0 && xax == [xsi].hEditor
    mov xax, wParam
    shr eax, 16
    .if eax == CBN_SELENDOK
      invoke PostMessage, [xsi].hWnd, GVM_ENDEDIT_ASYNC, 0, [xsi].dEditSerial
    .elseif eax == CBN_SELENDCANCEL && [xsi].dEditType == GVCT_COMBOBOX
      invoke PostMessage, [xsi].hWnd, GVM_ENDEDIT_ASYNC, GVEF_CANCEL, [xsi].dEditSerial
    .elseif eax == EN_CHANGE || eax == CBN_EDITCHANGE
      invoke GvNotify, xsi, addr Notify, GVN_EDITCHANGE, [xsi].dEditCol, [xsi].dEditRow, NULL
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnCreate
; Purpose:    Event procedure for WM_CREATE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnCreate, uses xsi, wParam:WPARAM, lParam:LPARAM
  local CRect:RECT

  SetObject xsi
  .if [xsi].hParent == 0
    invoke GetParent, [xsi].hWnd
    mov [xsi].hParent, xax
  .endif
  invoke GetWindowLong, [xsi].hWnd, GWL_STYLE
  and eax, 0FFFFh
  mov [xsi].dStyle, eax
  invoke GvGetDpi, [xsi].hWnd
  mov [xsi].dDpi, eax
  invoke CreateCompatibleDC, NULL
  mov [xsi].hMemDC, xax
  OCall xsi.LoadColors
  OCall xsi.OpenThemes
  OCall xsi.UpdateMetrics
  invoke GetClientRect, [xsi].hWnd, addr CRect
  m2m [xsi].ClientSize.x, CRect.right, eax
  m2m [xsi].ClientSize.y, CRect.bottom, eax
  OCall xsi.UpdateScrollBars
  xor eax, eax                                          ;Continue window creation
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnCtlColor
; Purpose:    Event procedure for WM_CTLCOLOREDIT and WM_CTLCOLORLISTBOX messages.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     xax = Brush HANDLE.

Method GridView.OnCtlColor, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  invoke SetTextColor, wParam, [xsi].Colors.dText
  invoke SetBkColor, wParam, [xsi].Colors.dBack
  mov xax, [xsi].hBackBrush
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnDestroy
; Purpose:    Event procedure for WM_DESTROY message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnDestroy, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if [xsi].hEditor != 0
    OCall xsi.EndEdit, TRUE
  .endif
  OCall xsi.CloseThemes
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnDpiChanged
; Purpose:    Event procedure for WM_DPICHANGED_AFTERPARENT message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnDpiChanged, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  local dOldDpi:DWORD

  SetObject xsi
  m2m dOldDpi, [xsi].dDpi, eax
  invoke GvGetDpi, [xsi].hWnd
  .if eax != dOldDpi
    mov [xsi].dDpi, eax
    .if [xsi].hEditor != 0
      OCall xsi.EndEdit, FALSE
    .endif
    ;Rescale the widths and heights
    mov xdi, [xsi].pCols
    xor ebx, ebx
    m2z [xsi].dTotalWidth
    .while ebx < [xsi].dColCount
      invoke MulDiv, [xdi].GV_COLUMN.dWidth, [xsi].dDpi, dOldDpi
      mov [xdi].GV_COLUMN.dWidth, eax
      add [xsi].dTotalWidth, eax
      add xdi, sizeof(GV_COLUMN)
      inc ebx
    .endw
    invoke MulDiv, [xsi].dHdrHeight, [xsi].dDpi, dOldDpi
    mov [xsi].dHdrHeight, eax
    invoke MulDiv, [xsi].dRowHeight, [xsi].dDpi, dOldDpi
    mov [xsi].dRowHeight, eax
    m2z [xsi].dScrollX
    ;A default font follows the DPI
    .if [xsi].hOwnFont != 0
      invoke DeleteObject, [xsi].hOwnFont
      m2z [xsi].hOwnFont
    .endif
    OCall xsi.OpenThemes
    OCall xsi.UpdateMetrics
    OCall xsi.UpdateScrollBars
    OCall xsi.Invalidate
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnEndEditAsync
; Purpose:    Event procedure for GVM_ENDEDIT_ASYNC message.
; Arguments:  Arg1: GVEF_xxx flags.
;             Arg2: Edit serial number.
; Return:     eax = Zero.

Method GridView.OnEndEditAsync, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, lParam
  .if [xsi].hEditor != 0 && eax == [xsi].dEditSerial
    mov xbx, wParam
    mov eax, ebx
    and eax, GVEF_CANCEL
    OCall xsi.EndEdit, eax
    .if ebx & GVEF_NEXT
      invoke SendMessage, [xsi].hWnd, WM_KEYDOWN, VK_TAB, 0
    .elseif ebx & GVEF_PREV
      invoke SendMessage, [xsi].hWnd, WM_KEYDOWN, VK_LEFT, 0
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnEraseBkgnd
; Purpose:    Event procedure for WM_ERASEBKGND message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = TRUE (the background is painted in WM_PAINT).

Method GridView.OnEraseBkgnd,, wParam:WPARAM, lParam:LPARAM
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnFocus
; Purpose:    Event procedure for WM_SETFOCUS and WM_KILLFOCUS messages.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnFocus, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  OCall xsi.Invalidate
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnGetDlgCode
; Purpose:    Event procedure for WM_GETDLGCODE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = DLGC_xxx.

Method GridView.OnGetDlgCode,, wParam:WPARAM, lParam:LPARAM
  mov eax, DLGC_WANTARROWS or DLGC_WANTCHARS or DLGC_WANTALLKEYS
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnGetFont
; Purpose:    Event procedure for WM_GETFONT message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     xax = Font HANDLE.

Method GridView.OnGetFont, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, [xsi].hFont
  .if xax == 0
    mov xax, [xsi].hOwnFont
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnGridMessage
; Purpose:    Process the GVM_xxx messages.
; Arguments:  Arg1: Message identifier.
;             Arg2: First message parameter.
;             Arg3: Second message parameter.
; Return:     xax = Depends on the message.

Method GridView.OnGridMessage, uses xbx xdi xsi, uMsg:DWORD, wParam:WPARAM, lParam:LPARAM
  local dRow:DWORD, dCol:DWORD

  SetObject xsi
  mov xax, wParam                                       ;Split row:col
  mov ecx, eax
  shr eax, 16
  mov dRow, eax
  movzx ecx, cx
  mov dCol, ecx

  mov eax, uMsg
  .if eax == GVM_ADDCOL
    OCall xsi.AddColumn, lParam
  .elseif eax == GVM_ADDROW
    OCall xsi.InsertRow, -1, lParam
  .elseif eax == GVM_INSROW
    OCall xsi.InsertRow, DWORD ptr wParam, lParam
  .elseif eax == GVM_DELROW
    OCall xsi.DeleteRow, DWORD ptr wParam
    xor eax, eax
  .elseif eax == GVM_MOVEROW
    OCall xsi.MoveRow, DWORD ptr wParam, DWORD ptr lParam
    xor eax, eax
  .elseif eax == GVM_COMBOADDSTRING
    OCall xsi.ComboAddString, DWORD ptr wParam, lParam
  .elseif eax == GVM_COMBOCLEAR
    OCall xsi.ComboClear, DWORD ptr wParam
    xor eax, eax
  .elseif eax == GVM_COMBOFINDSTRING
    OCall xsi.ComboFindString, DWORD ptr wParam, lParam
    if TARGET_BITNESS eq 64
      movsxd rax, eax
    endif
  .elseif eax == GVM_GETCURSEL
    mov eax, [xsi].dCurRow
    shl eax, 16
    or eax, [xsi].dCurCol
  .elseif eax == GVM_SETCURSEL
    OCall xsi.SetCurSel, DWORD ptr wParam, DWORD ptr lParam
  .elseif eax == GVM_GETCURCOL
    mov eax, [xsi].dCurCol
  .elseif eax == GVM_SETCURCOL
    OCall xsi.SetCurSel, DWORD ptr wParam, [xsi].dCurRow
  .elseif eax == GVM_GETCURROW
    mov eax, [xsi].dCurRow
  .elseif eax == GVM_SETCURROW
    OCall xsi.SetCurSel, [xsi].dCurCol, DWORD ptr wParam
  .elseif eax == GVM_GETCOLCOUNT
    mov eax, [xsi].dColCount
  .elseif eax == GVM_GETROWCOUNT
    mov eax, [xsi].dRowCount
  .elseif eax == GVM_GETCELLDATA
    OCall xsi.GetCellData, dRow, dCol, lParam
    xor eax, eax
  .elseif eax == GVM_SETCELLDATA
    OCall xsi.UpdateCell, dRow, dCol, lParam
    xor eax, eax
  .elseif eax == GVM_GETCELLRECT
    OCall xsi.GetCellRect, dCol, dRow, lParam
  .elseif eax == GVM_SCROLLCELL
    OCall xsi.EnsureVisible, [xsi].dCurCol, [xsi].dCurRow
    xor eax, eax
  .elseif eax == GVM_GETBACKCOLOR
    mov eax, [xsi].Colors.dBack
  .elseif eax == GVM_SETBACKCOLOR
    OCall xsi.SetColor, GVC_BACK, DWORD ptr wParam
    xor eax, eax
  .elseif eax == GVM_GETGRIDCOLOR
    mov eax, [xsi].Colors.dGrid
  .elseif eax == GVM_SETGRIDCOLOR
    OCall xsi.SetColor, GVC_GRID, DWORD ptr wParam
    xor eax, eax
  .elseif eax == GVM_GETTEXTCOLOR
    mov eax, [xsi].Colors.dText
  .elseif eax == GVM_SETTEXTCOLOR
    OCall xsi.SetColor, GVC_TEXT, DWORD ptr wParam
    xor eax, eax
  .elseif eax == GVM_ENTEREDIT
    OCall xsi.BeginEdit, DWORD ptr wParam, DWORD ptr lParam, GVEA_EDIT
  .elseif eax == GVM_ENDEDIT
    OCall xsi.EndEdit, DWORD ptr lParam
    xor eax, eax
  .elseif eax == GVM_GETCOLWIDTH
    mov eax, DWORD ptr wParam
    .if eax < [xsi].dColCount
      mov ecx, sizeof(GV_COLUMN)
      mul ecx
      add xax, [xsi].pCols
      mov eax, [xax].GV_COLUMN.dWidth
    .else
      xor eax, eax
    .endif
  .elseif eax == GVM_SETCOLWIDTH
    OCall xsi.SetColumnWidth, DWORD ptr wParam, DWORD ptr lParam
    xor eax, eax
  .elseif eax == GVM_GETHDRHEIGHT
    mov eax, [xsi].dHdrHeightUse
  .elseif eax == GVM_SETHDRHEIGHT
    m2m [xsi].dHdrHeight, DWORD ptr lParam, eax
    OCall xsi.UpdateMetrics
    OCall xsi.UpdateScrollBars
    OCall xsi.Invalidate
    xor eax, eax
  .elseif eax == GVM_GETROWHEIGHT
    mov eax, [xsi].dRowHeightUse
  .elseif eax == GVM_SETROWHEIGHT
    m2m [xsi].dRowHeight, DWORD ptr lParam, eax
    OCall xsi.UpdateMetrics
    OCall xsi.UpdateScrollBars
    OCall xsi.Invalidate
    xor eax, eax
  .elseif eax == GVM_RESETCONTENT
    OCall xsi.DeleteAllRows
    xor eax, eax
  .elseif eax == GVM_RESETCOLUMNS
    OCall xsi.DeleteAllColumns
    xor eax, eax
  .elseif eax == GVM_COLUMNSORT
    OCall xsi.Sort, DWORD ptr wParam, DWORD ptr lParam
    xor eax, eax
  .elseif eax == GVM_GETHDRTEXT || eax == GVM_GETCOLFORMAT
    mov edx, DWORD ptr wParam
    .if edx < [xsi].dColCount
      mov ebx, eax
      mov eax, edx
      mov ecx, sizeof(GV_COLUMN)
      mul ecx
      add xax, [xsi].pCols
      .if ebx == GVM_GETHDRTEXT
        mov xax, [xax].GV_COLUMN.pHdrText
      .else
        mov xax, [xax].GV_COLUMN.pFormat
      .endif
      invoke GvStrToT, lParam, xax, GV_BUFFER_CHARS
    .endif
    xor eax, eax
  .elseif eax == GVM_SETHDRTEXT || eax == GVM_SETCOLFORMAT
    mov edx, DWORD ptr wParam
    .if edx < [xsi].dColCount
      mov ebx, eax
      mov eax, edx
      mov ecx, sizeof(GV_COLUMN)
      mul ecx
      mov xdi, [xsi].pCols
      add xdi, xax
      .if ebx == GVM_SETHDRTEXT
        lea xdi, [xdi].GV_COLUMN.pHdrText
      .else
        lea xdi, [xdi].GV_COLUMN.pFormat
      .endif
      invoke StrDispose, POINTER ptr [xdi]
      invoke GvStrNewT, lParam
      mov [xdi], xax
      OCall xsi.Invalidate
    .endif
    xor eax, eax
  .elseif eax == GVM_CELLCONVERT
    OCall xsi.GetCellText, dRow, dCol, lParam, GV_BUFFER_CHARS
    xor eax, eax
  .elseif eax == GVM_GETROWCOLOR || eax == GVM_SETROWCOLOR
    mov edx, DWORD ptr wParam
    .if edx < [xsi].dRowCount && lParam != NULL
      mov xcx, [xsi].pRows
      mov xcx, [xcx + sizeof(POINTER)*xdx]
      mov xdx, lParam
      .if eax == GVM_GETROWCOLOR
        m2m [xdx].GV_ROWCOLOR.dBackColor, [xcx].GV_ROW.dBackColor, eax
        m2m [xdx].GV_ROWCOLOR.dTextColor, [xcx].GV_ROW.dTextColor, eax
      .else
        m2m [xcx].GV_ROW.dBackColor, [xdx].GV_ROWCOLOR.dBackColor, eax
        m2m [xcx].GV_ROW.dTextColor, [xdx].GV_ROWCOLOR.dTextColor, eax
        OCall xsi.Invalidate
      .endif
    .endif
    xor eax, eax
  .elseif eax == GVM_GETCOLDATA
    mov eax, DWORD ptr wParam
    .if eax < [xsi].dColCount && lParam != NULL
      mov ecx, sizeof(GV_COLUMN)
      mul ecx
      mov xbx, [xsi].pCols
      add xbx, xax
      mov xdi, lParam
      invoke MemZero, xdi, sizeof(GV_COLUMNDEF)
      m2m [xdi].GV_COLUMNDEF.dWidth, [xbx].GV_COLUMN.dWidth, eax
      m2m [xdi].GV_COLUMNDEF.dHdrAlign, [xbx].GV_COLUMN.dHdrAlign, eax
      m2m [xdi].GV_COLUMNDEF.dCellAlign, [xbx].GV_COLUMN.dCellAlign, eax
      m2m [xdi].GV_COLUMNDEF.dType, [xbx].GV_COLUMN.dType, eax
      m2m [xdi].GV_COLUMNDEF.dTextMax, [xbx].GV_COLUMN.dTextMax, eax
      m2m [xdi].GV_COLUMNDEF.hImageList, [xbx].GV_COLUMN.hImageList, xax
      m2m [xdi].GV_COLUMNDEF.dHdrFlag, [xbx].GV_COLUMN.dSort, eax
      m2m [xdi].GV_COLUMNDEF.xUserData, [xbx].GV_COLUMN.xUserData, xax
      if TARGET_STR_TYPE eq STR_TYPE_WIDE
        m2m [xdi].GV_COLUMNDEF.pHdrText, [xbx].GV_COLUMN.pHdrText, xax
        m2m [xdi].GV_COLUMNDEF.pFormat, [xbx].GV_COLUMN.pFormat, xax
      endif
    .endif
    xor eax, eax
  .elseif eax == GVM_SETCOLORSCHEME
    OCall xsi.SetColorScheme, DWORD ptr wParam
    xor eax, eax
  .else
    xor eax, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnHScroll
; Purpose:    Event procedure for WM_HSCROLL message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnHScroll, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local ScrInfo:SCROLLINFO

  SetObject xsi
  mov ebx, [xsi].dScrollX
  mov xax, wParam
  movzx eax, ax
  .if eax == SB_LINELEFT
    sub ebx, [xsi].dRowHeightUse
  .elseif eax == SB_LINERIGHT
    add ebx, [xsi].dRowHeightUse
  .elseif eax == SB_PAGELEFT
    sub ebx, [xsi].ClientSize.x
  .elseif eax == SB_PAGERIGHT
    add ebx, [xsi].ClientSize.x
  .elseif eax == SB_LEFT
    xor ebx, ebx
  .elseif eax == SB_RIGHT
    mov ebx, [xsi].dTotalWidth
  .elseif eax == SB_THUMBTRACK || eax == SB_THUMBPOSITION
    mov ScrInfo.cbSize, sizeof(SCROLLINFO)
    mov ScrInfo.fMask, SIF_TRACKPOS
    invoke GetScrollInfo, [xsi].hWnd, SB_HORZ, addr ScrInfo
    mov ebx, ScrInfo.nTrackPos
  .endif
  OCall xsi.SetScrollX, ebx
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnKeyDown
; Purpose:    Event procedure for WM_KEYDOWN message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if processed.

Method GridView.OnKeyDown, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  local dCol:DWORD, dRow:DWORD, dCtrl:DWORD, dShift:DWORD

  SetObject xsi
  .if [xsi].dRowCount == 0 || [xsi].dColCount == 0
    .if wParam == VK_TAB
      invoke GetKeyState, VK_SHIFT
      shr eax, 15
      and eax, 1
      invoke PostMessage, [xsi].hParent, WM_NEXTDLGCTL, eax, 0
      xor eax, eax
      ExitMethod
    .endif
    OCall xsi.DefProc, WM_KEYDOWN, wParam, lParam
    ExitMethod
  .endif
  m2m dCol, [xsi].dCurCol, eax
  m2m dRow, [xsi].dCurRow, eax
  invoke GetKeyState, VK_CONTROL
  shr eax, 15
  and eax, 1
  mov dCtrl, eax
  invoke GetKeyState, VK_SHIFT
  shr eax, 15
  and eax, 1
  mov dShift, eax

  mov xax, wParam
  .if eax == VK_LEFT || (eax == VK_TAB && dShift != 0)
    ;Previous visible column
    mov ebx, dCol
    .while ebx != 0
      dec ebx
      mov eax, ebx
      mov ecx, sizeof(GV_COLUMN)
      mul ecx
      add xax, [xsi].pCols
      .if [xax].GV_COLUMN.dWidth != 0
        mov dCol, ebx
        .break
      .endif
    .endw
    .if wParam == VK_TAB && ebx == 0
      mov eax, dCol
      .if eax == [xsi].dCurCol
        invoke PostMessage, [xsi].hParent, WM_NEXTDLGCTL, 1, 0
        xor eax, eax
        ExitMethod
      .endif
    .endif
  .elseif eax == VK_RIGHT || eax == VK_TAB
    ;Next visible column
    mov ebx, dCol
    xor edi, edi                                        ;Found flag
    .while TRUE
      inc ebx
      .break .if ebx >= [xsi].dColCount
      mov eax, ebx
      mov ecx, sizeof(GV_COLUMN)
      mul ecx
      add xax, [xsi].pCols
      .if [xax].GV_COLUMN.dWidth != 0
        mov dCol, ebx
        inc edi
        .break
      .endif
    .endw
    .if wParam == VK_TAB && edi == 0
      invoke PostMessage, [xsi].hParent, WM_NEXTDLGCTL, 0, 0
      xor eax, eax
      ExitMethod
    .endif
  .elseif eax == VK_UP
    .if dRow != 0
      dec dRow
    .endif
  .elseif eax == VK_DOWN
    mov eax, dRow
    inc eax
    .if eax < [xsi].dRowCount
      mov dRow, eax
    .endif
  .elseif eax == VK_PRIOR
    mov eax, dRow
    sub eax, [xsi].dVisRows
    .if CARRY?
      xor eax, eax
    .endif
    mov dRow, eax
  .elseif eax == VK_NEXT
    mov eax, dRow
    add eax, [xsi].dVisRows
    .if eax >= [xsi].dRowCount
      mov eax, [xsi].dRowCount
      dec eax
    .endif
    mov dRow, eax
  .elseif eax == VK_HOME
    .if dCtrl != 0
      m2z dRow
    .else
      m2z dCol
    .endif
  .elseif eax == VK_END
    .if dCtrl != 0
      mov eax, [xsi].dRowCount
      dec eax
      mov dRow, eax
    .else
      mov eax, [xsi].dColCount
      dec eax
      mov dCol, eax
    .endif
  .elseif eax == VK_F2 || eax == VK_RETURN
    OCall xsi.BeginEdit, dCol, dRow, GVEA_EDIT
    xor eax, eax
    ExitMethod
  .elseif eax == VK_SPACE
    mov eax, dCol
    mov ecx, sizeof(GV_COLUMN)
    mul ecx
    add xax, [xsi].pCols
    mov eax, [xax].GV_COLUMN.dType
    .if eax == GVCT_CHECKBOX || eax == GVCT_BUTTON
      OCall xsi.BeginEdit, dCol, dRow, GVEA_EDIT
    .elseif eax == GVCT_EDITBUTTON
      OCall xsi.BeginEdit, dCol, dRow, GVEA_BUTTON
    .endif
    xor eax, eax
    ExitMethod
  .else
    OCall xsi.DefProc, WM_KEYDOWN, wParam, lParam
    ExitMethod
  .endif

  mov eax, dCol
  mov ecx, dRow
  .if eax != [xsi].dCurCol || ecx != [xsi].dCurRow
    OCall xsi.SetCurSel, dCol, dRow
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnLButtonDblClk
; Purpose:    Event procedure for WM_LBUTTONDBLCLK message. Processed like a button down on the
;             current cell.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnLButtonDblClk, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  OCall xsi.OnLButtonDown, wParam, lParam
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnLButtonDown
; Purpose:    Event procedure for WM_LBUTTONDOWN message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnLButtonDown, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local Hit:GV_HIT, Notify:GV_NOTIFY, sdX:SDWORD, sdY:SDWORD, dWasCurrent:DWORD

  SetObject xsi
  .if [xsi].hEditor != 0
    OCall xsi.EndEdit, FALSE
  .endif
  invoke GetFocus
  .if xax != [xsi].hWnd
    invoke SetFocus, [xsi].hWnd
  .endif
  mov xax, lParam
  movsx ecx, ax
  mov sdX, ecx
  shr eax, 16
  movsx ecx, ax
  mov sdY, ecx
  OCall xsi.HitTest, sdX, sdY, addr Hit
  .if eax == GVHA_HEADER
    .if Hit.dPart == GVHP_SEPARATOR
      .ifBitClr [xsi].dStyle, GVS_NOCOLSIZE
        m2m [xsi].dSizeCol, Hit.dCol, eax
        m2m [xsi].sdSizeStartX, sdX, eax
        mov eax, Hit.dCol
        mov ecx, sizeof(GV_COLUMN)
        mul ecx
        add xax, [xsi].pCols
        m2m [xsi].dSizeStartW, [xax].GV_COLUMN.dWidth, ecx
        invoke SetCapture, [xsi].hWnd
      .endif
    .elseif Hit.dCol != -1
      invoke GvNotify, xsi, addr Notify, GVN_HEADERCLICK, Hit.dCol, [xsi].dCurRow, NULL
    .endif

  .elseif eax == GVHA_CELL
    xor ebx, ebx
    mov eax, Hit.dCol
    mov ecx, Hit.dRow
    .if eax == [xsi].dCurCol && ecx == [xsi].dCurRow
      inc ebx
    .endif
    mov dWasCurrent, ebx
    .if ebx == 0
      OCall xsi.SetCurSel, Hit.dCol, Hit.dRow
      .if eax == FALSE
        xor eax, eax
        ExitMethod
      .endif
    .endif
    ;Only act if the selection was not redirected
    mov eax, Hit.dCol
    mov ecx, Hit.dRow
    .if eax == [xsi].dCurCol && ecx == [xsi].dCurRow
      mov ecx, sizeof(GV_COLUMN)
      mul ecx
      add xax, [xsi].pCols
      mov eax, [xax].GV_COLUMN.dType
      .if eax == GVCT_CHECKBOX
        .if dWasCurrent != FALSE || Hit.dPart == GVHP_CHECK
          OCall xsi.BeginEdit, Hit.dCol, Hit.dRow, GVEA_EDIT
        .endif
      .elseif eax == GVCT_BUTTON
        OCall xsi.BeginEdit, Hit.dCol, Hit.dRow, GVEA_EDIT
      .elseif eax == GVCT_EDITBUTTON && Hit.dPart == GVHP_BUTTON
        OCall xsi.BeginEdit, Hit.dCol, Hit.dRow, GVEA_BUTTON
      .elseif dWasCurrent != FALSE
        OCall xsi.BeginEdit, Hit.dCol, Hit.dRow, GVEA_EDIT
      .endif
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnLButtonUp
; Purpose:    Event procedure for WM_LBUTTONUP message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnLButtonUp, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if [xsi].dSizeCol != -1
    mov [xsi].dSizeCol, -1
    invoke ReleaseCapture
    xor eax, eax
  .else
    ACall xsi.OnLButtonUp, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnMouseMove
; Purpose:    Event procedure for WM_MOUSEMOVE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnMouseMove, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if [xsi].dSizeCol != -1
    mov xax, lParam
    movsx eax, ax
    sub eax, [xsi].sdSizeStartX
    add eax, [xsi].dSizeStartW
    .if sdword ptr eax < 0
      xor eax, eax
    .endif
    OCall xsi.SetColumnWidth, [xsi].dSizeCol, eax
    invoke UpdateWindow, [xsi].hWnd
    xor eax, eax
  .else
    ACall xsi.OnMouseMove, wParam, lParam               ;Non-client area handling
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnMouseWheel
; Purpose:    Event procedure for WM_MOUSEWHEEL message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnMouseWheel, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local dLines:DWORD

  SetObject xsi
  .if [xsi].hEditor != 0
    OCall xsi.EndEdit, FALSE
  .endif
  mov dLines, 3
  invoke SystemParametersInfo, SPI_GETWHEELSCROLLLINES, 0, addr dLines, 0
  .if dLines == WHEEL_PAGESCROLL
    m2m dLines, [xsi].dVisRows, eax
  .endif
  mov xax, wParam
  shr eax, 16
  movsx eax, ax                                         ;Wheel delta
  neg eax
  imul eax, dLines
  cdq
  mov ecx, WHEEL_DELTA
  idiv ecx
  add eax, [xsi].dTopRow
  OCall xsi.SetTopRow, eax
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnNCDestroy
; Purpose:    Event procedure for WM_NCDESTROY message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnNCDestroy, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  invoke SetWindowLongPtr, [xsi].hWnd, GWLP_USERDATA, NULL
  .ifBitSet [xsi].dFlags, GVWF_RESOURCE
    m2z [xsi].hWnd
    Destroy xsi
  .else
    m2z [xsi].hWnd
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnPaint
; Purpose:    Event procedure for WM_PAINT message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnPaint, uses xsi, wParam:WPARAM, lParam:LPARAM
  local PS:PAINTSTRUCT, hDC:HDC

  SetObject xsi
  mov hDC, $invoke(BeginPaint, [xsi].hWnd, addr PS)
  ;Make sure that the memory bitmap is large enough
  mov eax, [xsi].ClientSize.x
  mov ecx, [xsi].ClientSize.y
  .if eax > [xsi].MemSize.x || ecx > [xsi].MemSize.y
    .if [xsi].hMemBmp != 0
      invoke SelectObject, [xsi].hMemDC, [xsi].hPrvBmp
      invoke DeleteObject, [xsi].hMemBmp
    .endif
    mov eax, [xsi].ClientSize.x
    .if eax < [xsi].MemSize.x
      mov eax, [xsi].MemSize.x
    .endif
    mov [xsi].MemSize.x, eax
    mov eax, [xsi].ClientSize.y
    .if eax < [xsi].MemSize.y
      mov eax, [xsi].MemSize.y
    .endif
    mov [xsi].MemSize.y, eax
    invoke CreateCompatibleBitmap, hDC, [xsi].MemSize.x, [xsi].MemSize.y
    mov [xsi].hMemBmp, xax
    invoke SelectObject, [xsi].hMemDC, xax
    mov [xsi].hPrvBmp, xax
  .endif
  .if [xsi].hMemBmp != 0
    OCall xsi.Paint
    invoke BitBlt, hDC, 0, 0, [xsi].ClientSize.x, [xsi].ClientSize.y, [xsi].hMemDC, 0, 0, SRCCOPY
  .endif
  invoke EndPaint, [xsi].hWnd, addr PS
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnSetCursor
; Purpose:    Event procedure for WM_SETCURSOR message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = TRUE if the cursor was set.

Method GridView.OnSetCursor, uses xsi, wParam:WPARAM, lParam:LPARAM
  local Pt:POINT, Hit:GV_HIT

  SetObject xsi
  mov xax, lParam
  .if ax == HTCLIENT
    .ifBitClr [xsi].dStyle, GVS_NOCOLSIZE
      invoke GetCursorPos, addr Pt
      invoke ScreenToClient, [xsi].hWnd, addr Pt
      OCall xsi.HitTest, Pt.x, Pt.y, addr Hit
      .if eax == GVHA_HEADER && Hit.dPart == GVHP_SEPARATOR || [xsi].dSizeCol != -1
        invoke LoadCursor, 0, IDC_SIZEWE
        invoke SetCursor, xax
        mov eax, TRUE
        ExitMethod
      .endif
    .endif
  .endif
  OCall xsi.DefProc, WM_SETCURSOR, wParam, lParam
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnSetFont
; Purpose:    Event procedure for WM_SETFONT message.
; Arguments:  Arg1: Font HANDLE (zero = default font).
;             Arg2: Redraw flag.
; Return:     eax = Zero.

Method GridView.OnSetFont, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  m2m [xsi].hFont, wParam, xax
  .if xax != 0 && [xsi].hOwnFont != 0
    invoke DeleteObject, [xsi].hOwnFont
    m2z [xsi].hOwnFont
  .endif
  OCall xsi.UpdateMetrics
  OCall xsi.UpdateScrollBars
  .if lParam != FALSE
    OCall xsi.Invalidate
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnSize
; Purpose:    Event procedure for WM_SIZE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnSize, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, lParam
  movzx ecx, ax
  mov [xsi].ClientSize.x, ecx
  shr eax, 16
  movzx eax, ax
  mov [xsi].ClientSize.y, eax
  OCall xsi.UpdateScrollBars
  OCall xsi.Invalidate
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnSysColorChange
; Purpose:    Event procedure for WM_SYSCOLORCHANGE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnSysColorChange, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  OCall xsi.LoadColors
  OCall xsi.Invalidate
  ACall xsi.OnSysColorChange, wParam, lParam
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnThemeChanged
; Purpose:    Event procedure for WM_THEMECHANGED message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnThemeChanged, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  OCall xsi.OpenThemes
  OCall xsi.LoadColors
  OCall xsi.Invalidate
  ACall xsi.OnThemeChanged, wParam, lParam
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OnVScroll
; Purpose:    Event procedure for WM_VSCROLL message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method GridView.OnVScroll, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local ScrInfo:SCROLLINFO

  SetObject xsi
  mov ebx, [xsi].dTopRow
  mov xax, wParam
  movzx eax, ax
  .if eax == SB_LINEUP
    dec ebx
  .elseif eax == SB_LINEDOWN
    inc ebx
  .elseif eax == SB_PAGEUP
    sub ebx, [xsi].dVisRows
  .elseif eax == SB_PAGEDOWN
    add ebx, [xsi].dVisRows
  .elseif eax == SB_TOP
    xor ebx, ebx
  .elseif eax == SB_BOTTOM
    mov ebx, [xsi].dRowCount
  .elseif eax == SB_THUMBTRACK || eax == SB_THUMBPOSITION
    mov ScrInfo.cbSize, sizeof(SCROLLINFO)
    mov ScrInfo.fMask, SIF_TRACKPOS
    invoke GetScrollInfo, [xsi].hWnd, SB_VERT, addr ScrInfo
    mov ebx, ScrInfo.nTrackPos
  .endif
  .if [xsi].hEditor != 0
    OCall xsi.EndEdit, FALSE
  .endif
  OCall xsi.SetTopRow, ebx
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.OpenThemes
; Purpose:    Open the theme handles used to draw check boxes and buttons. The dark scheme draws
;             them flat with the scheme colors.
; Arguments:  None.
; Return:     Nothing.

Method GridView.OpenThemes, uses xsi
  SetObject xsi
  OCall xsi.CloseThemes
  .if [xsi].dScheme != GVCS_DARK && [xsi].hWnd != 0
    mov xax, GvApi_pOpenThemeDataForDpi
    .if xax != NULL
      invoke GvApi_pOpenThemeDataForDpi, [xsi].hWnd, offset wszGvButton, [xsi].dDpi
      mov [xsi].hThemeBtn, xax
    .else
      mov xax, GvApi_pOpenThemeData
      .if xax != NULL
        invoke GvApi_pOpenThemeData, [xsi].hWnd, offset wszGvButton
        mov [xsi].hThemeBtn, xax
      .endif
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.Paint
; Purpose:    Draw the complete client area into the memory DC.
; Arguments:  None.
; Return:     Nothing.

Method GridView.Paint, uses xbx xdi xsi
  local hDC:HDC, hPrvFont:HFONT, Rct:RECT, CRect:RECT, dCol:DWORD, dRow:DWORD
  local sdX:SDWORD, sdY:SDWORD, sdRight:SDWORD, dBack:DWORD, dText:DWORD, dSelected:DWORD
  local pRow:PGV_ROW, dThickness:DWORD, sdTmp:SDWORD, Pts[3]:POINT, hPen:HPEN, hPrvPen:HPEN
  local hBrush:HBRUSH, hPrvBrush:HBRUSH, dArrow:DWORD

  SetObject xsi
  m2m hDC, [xsi].hMemDC, xax
  mov xax, [xsi].hFont
  .if xax == 0
    mov xax, [xsi].hOwnFont
  .endif
  invoke SelectObject, hDC, xax
  mov hPrvFont, xax
  invoke SetBkMode, hDC, TRANSPARENT
  m2z CRect.left
  m2z CRect.top
  m2m CRect.right, [xsi].ClientSize.x, eax
  m2m CRect.bottom, [xsi].ClientSize.y, eax
  invoke GvFillRect, hDC, addr CRect, [xsi].Colors.dBack

  ;--- Header ----------------------------------------------------------------------------------
  m2z Rct.top
  m2m Rct.bottom, [xsi].dHdrHeightUse, eax
  invoke GvFillBox, hDC, 0, 0, [xsi].ClientSize.x, [xsi].dHdrHeightUse, [xsi].Colors.dHdrBack
  invoke SetTextColor, hDC, [xsi].Colors.dHdrText
  xor eax, eax
  sub eax, [xsi].dScrollX
  mov sdX, eax
  mov xbx, [xsi].pCols
  m2z dCol
  .while TRUE
    mov eax, dCol
    .break .if eax >= [xsi].dColCount
    mov ecx, [xbx].GV_COLUMN.dWidth
    .if ecx != 0
      mov eax, sdX
      mov Rct.left, eax
      add eax, ecx
      mov Rct.right, eax
      mov edx, Rct.left
      .if sdword ptr eax > 0 && sdword ptr edx < sdword ptr [xsi].ClientSize.x
        ;Separator
        dec eax
        mov sdTmp, eax
        inc eax
        invoke GvFillBox, hDC, sdTmp, 0, Rct.right, [xsi].dHdrHeightUse, [xsi].Colors.dHdrLine
        ;Text
        mov eax, [xsi].dPadding
        add Rct.left, eax
        sub Rct.right, eax
        .if [xbx].GV_COLUMN.dSort != 0
          invoke MulDiv, 9, [xsi].dDpi, 96
          mov dArrow, eax
          add eax, 2
          sub Rct.right, eax
        .endif
        .if [xbx].GV_COLUMN.pHdrText != NULL
          mov eax, [xbx].GV_COLUMN.dHdrAlign
          and eax, 3
          or eax, DT_SINGLELINE or DT_VCENTER or DT_NOPREFIX or DT_END_ELLIPSIS
          invoke DrawTextW, hDC, [xbx].GV_COLUMN.pHdrText, -1, addr Rct, eax
        .endif
        ;Sort arrow
        .if [xbx].GV_COLUMN.dSort != 0
          mov eax, sdX
          add eax, [xbx].GV_COLUMN.dWidth
          sub eax, [xsi].dPadding
          sub eax, dArrow
          mov ecx, dArrow
          shr ecx, 1
          mov edx, [xsi].dHdrHeightUse
          shr edx, 1                                    ;Vertical center
          .if [xbx].GV_COLUMN.dSort == 1
            ;Up arrow
            mov Pts[0*sizeof(POINT)].x, eax
            mov Pts[2*sizeof(POINT)].x, eax
            add Pts[2*sizeof(POINT)].x, ecx
            add Pts[2*sizeof(POINT)].x, ecx
            mov Pts[1*sizeof(POINT)].x, eax
            add Pts[1*sizeof(POINT)].x, ecx
            mov eax, edx
            shr ecx, 1
            add eax, ecx
            mov Pts[0*sizeof(POINT)].y, eax
            mov Pts[2*sizeof(POINT)].y, eax
            mov eax, edx
            sub eax, ecx
            mov Pts[1*sizeof(POINT)].y, eax
          .else
            ;Down arrow
            mov Pts[0*sizeof(POINT)].x, eax
            mov Pts[2*sizeof(POINT)].x, eax
            add Pts[2*sizeof(POINT)].x, ecx
            add Pts[2*sizeof(POINT)].x, ecx
            mov Pts[1*sizeof(POINT)].x, eax
            add Pts[1*sizeof(POINT)].x, ecx
            mov eax, edx
            shr ecx, 1
            sub eax, ecx
            mov Pts[0*sizeof(POINT)].y, eax
            mov Pts[2*sizeof(POINT)].y, eax
            mov eax, edx
            add eax, ecx
            mov Pts[1*sizeof(POINT)].y, eax
          .endif
          invoke CreateSolidBrush, [xsi].Colors.dHdrText
          mov hBrush, xax
          invoke SelectObject, hDC, xax
          mov hPrvBrush, xax
          invoke GetStockObject, NULL_PEN
          invoke SelectObject, hDC, xax
          mov hPrvPen, xax
          invoke Polygon, hDC, addr Pts, 3
          invoke SelectObject, hDC, hPrvPen
          invoke SelectObject, hDC, hPrvBrush
          invoke DeleteObject, hBrush
        .endif
      .endif
      mov eax, [xbx].GV_COLUMN.dWidth
      add sdX, eax
    .endif
    add xbx, sizeof(GV_COLUMN)
    inc dCol
  .endw
  ;Header bottom line
  mov eax, [xsi].dHdrHeightUse
  dec eax
  mov sdTmp, eax
  invoke GvFillBox, hDC, 0, sdTmp, [xsi].ClientSize.x, [xsi].dHdrHeightUse, [xsi].Colors.dHdrLine

  ;--- Rows ------------------------------------------------------------------------------------
  xor eax, eax
  sub eax, [xsi].dScrollX
  mov sdRight, eax
  mov eax, [xsi].dTotalWidth
  add sdRight, eax                                      ;Right end of the cells
  m2m sdY, [xsi].dHdrHeightUse, eax
  m2m dRow, [xsi].dTopRow, eax
  .while TRUE
    mov eax, dRow
    .break .if eax >= [xsi].dRowCount
    mov eax, sdY
    .break .if sdword ptr eax >= sdword ptr [xsi].ClientSize.y
    mov xcx, [xsi].pRows
    mov eax, dRow
    mov xax, [xcx + sizeof(POINTER)*xax]
    mov pRow, xax
    ;Row colors
    mov ecx, [xax].GV_ROW.dBackColor
    .if ecx == -1
      mov ecx, [xsi].Colors.dBack
    .endif
    mov dBack, ecx
    mov ecx, [xax].GV_ROW.dTextColor
    .if ecx == -1
      mov ecx, [xsi].Colors.dText
    .endif
    mov dText, ecx
    m2z dSelected
    mov eax, dRow
    .if eax == [xsi].dCurRow
      .ifBitClr [xsi].dStyle, GVS_NOSEL
        mov dSelected, TRUE
        m2m dBack, [xsi].Colors.dSelBack, eax
        m2m dText, [xsi].Colors.dSelText, eax
      .endif
    .endif
    xor eax, eax
    sub eax, [xsi].dScrollX
    mov Rct.left, eax
    m2m Rct.top, sdY, eax
    add eax, [xsi].dRowHeightUse
    mov Rct.bottom, eax
    m2m Rct.right, sdRight, eax
    invoke GvFillRect, hDC, addr Rct, dBack
    invoke SetTextColor, hDC, dText

    ;Cells
    xor eax, eax
    sub eax, [xsi].dScrollX
    mov sdX, eax
    mov xbx, [xsi].pCols
    m2z dCol
    .while TRUE
      mov eax, dCol
      .break .if eax >= [xsi].dColCount
      mov ecx, [xbx].GV_COLUMN.dWidth
      .if ecx != 0
        mov eax, sdX
        mov Rct.left, eax
        add eax, ecx
        mov Rct.right, eax
        mov edx, Rct.left
        .if sdword ptr eax > 0 && sdword ptr edx < sdword ptr [xsi].ClientSize.x
          OCall xsi.DrawCell, hDC, xbx, pRow, dCol, addr Rct
          invoke SetTextColor, hDC, dText
          .ifBitSet [xsi].dStyle, GVS_VGRIDLINES
            mov eax, Rct.right
            dec eax
            mov sdTmp, eax
            invoke GvFillBox, hDC, sdTmp, Rct.top, Rct.right, Rct.bottom, [xsi].Colors.dGrid
          .endif
        .endif
        mov eax, [xbx].GV_COLUMN.dWidth
        add sdX, eax
      .endif
      add xbx, sizeof(GV_COLUMN)
      inc dCol
    .endw

    .ifBitSet [xsi].dStyle, GVS_HGRIDLINES
      mov eax, Rct.bottom
      dec eax
      mov sdTmp, eax
      xor eax, eax
      sub eax, [xsi].dScrollX
      invoke GvFillBox, hDC, eax, sdTmp, sdRight, Rct.bottom, [xsi].Colors.dGrid
    .endif

    ;Current cell frame
    mov eax, dRow
    .if eax == [xsi].dCurRow
      .ifBitClr [xsi].dStyle, GVS_NOFOCUS
        mov eax, [xsi].dCurCol
        .if eax < [xsi].dColCount
          OCall xsi.GetCellRect, [xsi].dCurCol, dRow, addr Rct
          mov eax, Rct.right
          .if eax != Rct.left
            mov dThickness, 1
            invoke GetFocus
            .if xax == [xsi].hWnd
              mov dThickness, 2
            .endif
            invoke MulDiv, dThickness, [xsi].dDpi, 96
            mov dThickness, eax
            mov eax, [xsi].Colors.dFocus
            .if dSelected != FALSE
              mov eax, [xsi].Colors.dSelText
            .endif
            invoke GvFrameRect, hDC, addr Rct, eax, dThickness
          .endif
        .endif
      .endif
    .endif

    mov eax, [xsi].dRowHeightUse
    add sdY, eax
    inc dRow
  .endw

  ;Grid frame
  .ifBitSet [xsi].dStyle, GVS_GRIDFRAME
    mov eax, sdRight
    dec eax
    mov sdTmp, eax
    invoke GvFillBox, hDC, sdTmp, [xsi].dHdrHeightUse, sdRight, sdY, [xsi].Colors.dGrid
  .endif

  invoke SelectObject, hDC, hPrvFont
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.SetCellData
; Purpose:    Store data in a cell without notifications.
; Arguments:  Arg1: Row.
;             Arg2: Column.
;             Arg3: -> Data or NULL to clear the cell. Text cells: string (target type).
;                   Fixed size user cells: dTextMax BYTEs. All other cells: DWORD.
; Return:     eax = TRUE if succeeded.

Method GridView.SetCellData, uses xbx xdi xsi, dRow:DWORD, dCol:DWORD, pData:POINTER
  SetObject xsi
  mov eax, dRow
  mov ecx, dCol
  .if eax >= [xsi].dRowCount || ecx >= [xsi].dColCount
    xor eax, eax
    ExitMethod
  .endif
  mov xdx, [xsi].pRows
  mov xdx, [xdx + sizeof(POINTER)*xax]
  lea xdi, [xdx + sizeof(GV_ROW) + sizeof(POINTER)*xcx]  ;xdi -> slot
  mov eax, ecx
  mov ecx, sizeof(GV_COLUMN)
  mul ecx
  mov xbx, [xsi].pCols
  add xbx, xax
  invoke GvIsTextCell, xbx
  .if eax != FALSE
    invoke StrDispose, POINTER ptr [xdi]
    invoke GvStrNewT, pData
    mov [xdi], xax
  .else
    invoke GvIsBlobCell, xbx
    .if eax != FALSE
      .if pData == NULL
        .if POINTER ptr [xdi] != NULL
          MemFree POINTER ptr [xdi]
          m2z POINTER ptr [xdi]
        .endif
      .else
        .if POINTER ptr [xdi] == NULL
          mov eax, [xbx].GV_COLUMN.dTextMax
          MemAlloc xax, MEM_INIT_ZERO
          mov [xdi], xax
        .endif
        .if POINTER ptr [xdi] != NULL
          invoke MemClone, POINTER ptr [xdi], pData, [xbx].GV_COLUMN.dTextMax
        .endif
      .endif
    .else
      xor eax, eax
      mov xcx, pData
      .if xcx != NULL
        mov eax, DWORD ptr [xcx]
      .endif
      mov [xdi], xax
    .endif
  .endif
  OCall xsi.Invalidate
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.SetColor
; Purpose:    Set a color. It replaces the color of the scheme until the object is destroyed.
; Arguments:  Arg1: Color index GVC_xxx.
;             Arg2: COLORREF.
; Return:     Nothing.

Method GridView.SetColor, uses xsi, dIndex:DWORD, dColor:DWORD
  SetObject xsi
  mov ecx, dIndex
  .if ecx < GVC_COUNT
    lea xdx, [xsi].UserColors
    m2m DWORD ptr [xdx + 4*xcx], dColor, eax
    bts [xsi].dUserColors, ecx
    OCall xsi.LoadColors
    OCall xsi.Invalidate
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.SetColorScheme
; Purpose:    Select a color scheme.
; Arguments:  Arg1: GVCS_xxx.
; Return:     Nothing.

Method GridView.SetColorScheme, uses xsi, dScheme:DWORD
  SetObject xsi
  .if [xsi].hEditor != 0
    OCall xsi.EndEdit, FALSE
  .endif
  m2m [xsi].dScheme, dScheme, eax
  OCall xsi.LoadColors
  OCall xsi.OpenThemes
  OCall xsi.Invalidate
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.SetColumnWidth
; Purpose:    Set the width of a column.
; Arguments:  Arg1: Column.
;             Arg2: Width in pixels.
; Return:     Nothing.

Method GridView.SetColumnWidth, uses xsi, dCol:DWORD, dWidth:DWORD
  SetObject xsi
  mov eax, dCol
  .if eax < [xsi].dColCount
    .if [xsi].hEditor != 0
      OCall xsi.EndEdit, FALSE
    .endif
    mov eax, dCol
    mov ecx, sizeof(GV_COLUMN)
    mul ecx
    add xax, [xsi].pCols
    mov ecx, [xax].GV_COLUMN.dWidth
    sub [xsi].dTotalWidth, ecx
    mov ecx, dWidth
    mov [xax].GV_COLUMN.dWidth, ecx
    add [xsi].dTotalWidth, ecx
    OCall xsi.UpdateScrollBars
    OCall xsi.Invalidate
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.SetCurSel
; Purpose:    Select a cell. GVN_BEFORESELCHANGE may cancel or redirect the selection.
; Arguments:  Arg1: Column.
;             Arg2: Row.
; Return:     eax = TRUE if the selection was accepted.

Method GridView.SetCurSel, uses xbx xsi, dCol:DWORD, dRow:DWORD
  local Notify:GV_NOTIFY

  SetObject xsi
  mov eax, dCol
  mov ecx, dRow
  .if eax >= [xsi].dColCount || ecx >= [xsi].dRowCount
    xor eax, eax
    ExitMethod
  .endif
  invoke GvNotify, xsi, addr Notify, GVN_BEFORESELCHANGE, dCol, dRow, NULL
  .if eax != FALSE
    xor eax, eax
    ExitMethod
  .endif
  mov eax, Notify.dCol
  mov ecx, Notify.dRow
  .if eax < [xsi].dColCount && ecx < [xsi].dRowCount
    .if eax != [xsi].dCurCol || ecx != [xsi].dCurRow
      .if [xsi].hEditor != 0
        OCall xsi.EndEdit, FALSE
      .endif
      m2m [xsi].dCurCol, Notify.dCol, eax
      m2m [xsi].dCurRow, Notify.dRow, eax
      OCall xsi.Invalidate
    .endif
    OCall xsi.EnsureVisible, [xsi].dCurCol, [xsi].dCurRow
  .endif
  invoke GvNotify, xsi, addr Notify, GVN_AFTERSELCHANGE, [xsi].dCurCol, [xsi].dCurRow, NULL
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.SetScrollX
; Purpose:    Set the horizontal scroll position.
; Arguments:  Arg1: Position in pixels.
; Return:     Nothing.

Method GridView.SetScrollX, uses xsi, sdPos:SDWORD
  SetObject xsi
  mov eax, [xsi].dTotalWidth
  sub eax, [xsi].ClientSize.x
  .if sdword ptr eax < 0
    xor eax, eax
  .endif
  mov ecx, sdPos
  .if sdword ptr ecx > sdword ptr eax
    mov ecx, eax
  .endif
  .if sdword ptr ecx < 0
    xor ecx, ecx
  .endif
  .if ecx != [xsi].dScrollX
    .if [xsi].hEditor != 0
      mov [xsi].dScrollX, ecx
      OCall xsi.EndEdit, FALSE
    .endif
    mov [xsi].dScrollX, ecx
    mov eax, ecx
    invoke SetScrollPos, [xsi].hWnd, SB_HORZ, eax, TRUE
    OCall xsi.Invalidate
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.SetTopRow
; Purpose:    Set the first visible row.
; Arguments:  Arg1: Row.
; Return:     Nothing.

Method GridView.SetTopRow, uses xsi, sdRow:SDWORD
  SetObject xsi
  mov eax, [xsi].dRowCount
  sub eax, [xsi].dVisRows
  .if sdword ptr eax < 0
    xor eax, eax
  .endif
  mov ecx, sdRow
  .if sdword ptr ecx > sdword ptr eax
    mov ecx, eax
  .endif
  .if sdword ptr ecx < 0
    xor ecx, ecx
  .endif
  .if ecx != [xsi].dTopRow
    mov [xsi].dTopRow, ecx
    mov eax, ecx
    invoke SetScrollPos, [xsi].hWnd, SB_VERT, eax, TRUE
    OCall xsi.Invalidate
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.Sort
; Purpose:    Sort the rows by a column.
; Arguments:  Arg1: Column.
;             Arg2: GVSORT_ASCENDING, GVSORT_DESCENDING or GVSORT_INVERT.
; Return:     Nothing.

Method GridView.Sort, uses xbx xdi xsi, dCol:DWORD, dDirection:DWORD
  local pCurRow:PGV_ROW

  SetObject xsi
  mov eax, dCol
  .if eax >= [xsi].dColCount
    ExitMethod
  .endif
  .if [xsi].hEditor != 0
    OCall xsi.EndEdit, FALSE
  .endif
  mov ecx, sizeof(GV_COLUMN)
  mul ecx
  mov xbx, [xsi].pCols
  add xbx, xax
  mov eax, dDirection
  .if eax == GVSORT_DESCENDING
    mov edx, 2
  .elseif eax == GVSORT_INVERT
    mov edx, 1
    .if [xbx].GV_COLUMN.dSort == 1
      mov edx, 2
    .endif
  .else
    mov edx, 1
  .endif
  mov [xsi].dSortDir, edx
  m2m [xsi].dSortCol, dCol, eax
  ;Reset the sort state of the other columns
  mov xdi, [xsi].pCols
  xor ecx, ecx
  .while ecx < [xsi].dColCount
    m2z [xdi].GV_COLUMN.dSort
    add xdi, sizeof(GV_COLUMN)
    inc ecx
  .endw
  m2m [xbx].GV_COLUMN.dSort, [xsi].dSortDir, eax

  ;Remember the current row
  m2z pCurRow
  mov eax, [xsi].dCurRow
  .if eax < [xsi].dRowCount
    mov xcx, [xsi].pRows
    m2m pCurRow, [xcx + sizeof(POINTER)*xax], xdx
  .endif
  OCall xsi.SortRows
  ;Find the current row
  .if pCurRow != NULL
    mov xcx, [xsi].pRows
    mov xdx, pCurRow
    xor eax, eax
    .while eax < [xsi].dRowCount
      .if [xcx + sizeof(POINTER)*xax] == xdx
        mov [xsi].dCurRow, eax
        .break
      .endif
      inc eax
    .endw
  .endif
  OCall xsi.EnsureVisible, [xsi].dCurCol, [xsi].dCurRow
  OCall xsi.Invalidate
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.SortRows
; Purpose:    Stable merge sort of the row pointers using dSortCol and dSortDir.
; Arguments:  None.
; Return:     Nothing.

Method GridView.SortRows, uses xbx xdi xsi
  local pTmp:POINTER, pSrc:POINTER, pDst:POINTER, dCount:DWORD, dWidth:DWORD
  local dIndex:DWORD, dLo:DWORD, dMid:DWORD, dHi:DWORD, dIdxA:DWORD, dIdxB:DWORD, dK:DWORD
  local pRowA:PGV_ROW, pRowB:PGV_ROW

  SetObject xsi
  mov eax, [xsi].dRowCount
  .if eax < 2
    ExitMethod
  .endif
  mov dCount, eax
  shl eax, $Log2(sizeof(POINTER))
  MemAlloc xax
  .if xax == NULL
    ExitMethod
  .endif
  mov pTmp, xax
  mov pDst, xax
  m2m pSrc, [xsi].pRows, xax
  mov dWidth, 1
  .while TRUE
    mov eax, dWidth
    .break .if eax >= dCount
    m2z dIndex
    .while TRUE
      mov eax, dIndex
      .break .if eax >= dCount
      mov dLo, eax
      add eax, dWidth
      .if eax > dCount
        mov eax, dCount
      .endif
      mov dMid, eax
      add eax, dWidth
      .if eax > dCount
        mov eax, dCount
      .endif
      mov dHi, eax
      m2m dIdxA, dLo, eax
      m2m dIdxB, dMid, eax
      m2m dK, dLo, eax
      .while TRUE
        mov eax, dK
        .break .if eax >= dHi
        mov xbx, pSrc
        mov eax, dIdxA
        mov ecx, dIdxB
        .if eax < dMid
          .if ecx >= dHi
            jmp @@TakeA
          .endif
          mov xdx, [xbx + sizeof(POINTER)*xax]
          mov pRowA, xdx
          mov xdx, [xbx + sizeof(POINTER)*xcx]
          mov pRowB, xdx
          invoke GvCompareRows, xsi, pRowA, pRowB
          .if sdword ptr eax <= 0
@@TakeA:
            mov xbx, pSrc
            mov eax, dIdxA
            mov xdx, [xbx + sizeof(POINTER)*xax]
            inc dIdxA
            jmp @@Store
          .endif
        .endif
        mov xbx, pSrc
        mov ecx, dIdxB
        mov xdx, [xbx + sizeof(POINTER)*xcx]
        inc dIdxB
@@Store:
        mov xdi, pDst
        mov eax, dK
        mov [xdi + sizeof(POINTER)*xax], xdx
        inc dK
      .endw
      mov eax, dWidth
      shl eax, 1
      add dIndex, eax
    .endw
    ;Swap source and destination
    mov xax, pSrc
    mov xcx, pDst
    mov pSrc, xcx
    mov pDst, xax
    shl dWidth, 1
  .endw
  mov xax, pSrc
  .if xax != [xsi].pRows
    mov eax, dCount
    shl eax, $Log2(sizeof(POINTER))
    invoke MemClone, [xsi].pRows, pSrc, eax
  .endif
  MemFree pTmp
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.Startup
; Purpose:    Register the GridView window classes and load the optional functions.
; Arguments:  None.
; Return:     Nothing.

Method GridView.Startup
  local WC:WNDCLASSEX, hModule:HMODULE

  mov WC.cbSize, sizeof(WNDCLASSEX)
  mov WC.style, CS_DBLCLKS
  m2m WC.lpfnWndProc, $MethodAddr(GridView.WndProc), xax
  m2z WC.cbClsExtra
  m2z WC.cbWndExtra
  m2m WC.hInstance, hInstance, xax
  m2z WC.hbrBackground
  m2z WC.lpszMenuName
  c2m WC.lpszClassName, offset szGridViewClass, xax
  m2z WC.hIcon
  invoke LoadCursor, 0, IDC_ARROW
  mov WC.hCursor, xax
  m2z WC.hIconSm
  invoke RegisterClassEx, addr WC
  c2m WC.lpszClassName, offset szGridViewAlias, xax
  invoke RegisterClassEx, addr WC

  ;Optional functions
  invoke GetModuleHandleA, offset szGvUser32
  .if xax != 0
    invoke GetProcAddress, xax, offset szGvGetDpiForWindow
    mov GvApi_pGetDpiForWindow, xax
  .endif
  invoke LoadLibraryA, offset szGvUxTheme
  .if xax != 0
    mov hModule, xax
    invoke GetProcAddress, hModule, offset szGvOpenThemeData
    mov GvApi_pOpenThemeData, xax
    invoke GetProcAddress, hModule, offset szGvOpenThemeDataForDpi
    mov GvApi_pOpenThemeDataForDpi, xax
    invoke GetProcAddress, hModule, offset szGvCloseThemeData
    mov GvApi_pCloseThemeData, xax
    invoke GetProcAddress, hModule, offset szGvDrawThemeBackground
    mov GvApi_pDrawThemeBackground, xax
    invoke GetProcAddress, hModule, offset szGvGetThemePartSize
    mov GvApi_pGetThemePartSize, xax
    invoke GetProcAddress, hModule, offset szGvSetWindowTheme
    mov GvApi_pSetWindowTheme, xax
    .if GvApi_pDrawThemeBackground == NULL
      m2z GvApi_pOpenThemeData                          ;Never open a theme that can't be drawn
      m2z GvApi_pOpenThemeDataForDpi
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.UpdateCell
; Purpose:    Store data in a cell with GVN_BEFOREUPDATE and GVN_AFTERUPDATE notifications.
; Arguments:  Arg1: Row.
;             Arg2: Column.
;             Arg3: -> Data or NULL (see SetCellData).
; Return:     eax = TRUE if the cell was updated.

Method GridView.UpdateCell, uses xsi, dRow:DWORD, dCol:DWORD, pData:POINTER
  local Notify:GV_NOTIFY

  SetObject xsi
  mov eax, dRow
  mov ecx, dCol
  .if eax >= [xsi].dRowCount || ecx >= [xsi].dColCount
    xor eax, eax
    ExitMethod
  .endif
  invoke GvNotify, xsi, addr Notify, GVN_BEFOREUPDATE, dCol, dRow, pData
  .if eax != FALSE
    xor eax, eax
    ExitMethod
  .endif
  OCall xsi.SetCellData, dRow, dCol, pData
  invoke GvNotify, xsi, addr Notify, GVN_AFTERUPDATE, dCol, dRow, pData
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.UpdateMetrics
; Purpose:    Calculate the font dependent sizes.
; Arguments:  None.
; Return:     Nothing.

Method GridView.UpdateMetrics, uses xsi
  local NCM:NONCLIENTMETRICSW, hDC:HDC, TM:TEXTMETRICW, hPrvFont:HFONT, dSysDpi:DWORD

  SetObject xsi
  .if [xsi].hFont == 0 && [xsi].hOwnFont == 0
    ;Default font: message font of the system at the DPI of the window
    mov NCM.cbSize, sizeof(NONCLIENTMETRICSW)
    invoke SystemParametersInfoW, SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICSW), addr NCM, 0
    .if eax != FALSE
      mov hDC, $invoke(GetDC, NULL)
      invoke GetDeviceCaps, hDC, LOGPIXELSY
      mov dSysDpi, eax
      invoke ReleaseDC, NULL, hDC
      .if dSysDpi != 0
        invoke MulDiv, NCM.lfMessageFont.lfHeight, [xsi].dDpi, dSysDpi
        mov NCM.lfMessageFont.lfHeight, eax
      .endif
      invoke CreateFontIndirectW, addr NCM.lfMessageFont
      mov [xsi].hOwnFont, xax
    .endif
  .endif

  ;Font height
  invoke GetDC, [xsi].hWnd
  mov hDC, xax
  mov xax, [xsi].hFont
  .if xax == 0
    mov xax, [xsi].hOwnFont
  .endif
  invoke SelectObject, hDC, xax
  mov hPrvFont, xax
  invoke GetTextMetricsW, hDC, addr TM
  invoke SelectObject, hDC, hPrvFont
  invoke ReleaseDC, [xsi].hWnd, hDC
  m2m [xsi].dFontHeight, TM.tmHeight, eax

  invoke MulDiv, 4, [xsi].dDpi, 96
  mov [xsi].dPadding, eax
  mov [xsi].dSizeTol, eax
  mov eax, [xsi].dRowHeight
  .if eax == 0
    invoke MulDiv, 6, [xsi].dDpi, 96
    add eax, [xsi].dFontHeight
  .endif
  mov [xsi].dRowHeightUse, eax
  mov eax, [xsi].dHdrHeight
  .if eax == 0
    invoke MulDiv, 8, [xsi].dDpi, 96
    add eax, [xsi].dFontHeight
  .endif
  mov [xsi].dHdrHeightUse, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.UpdateScrollBars
; Purpose:    Update the visible row count and the scroll bars.
; Arguments:  None.
; Return:     Nothing.

Method GridView.UpdateScrollBars, uses xbx xsi
  local ScrInfo:SCROLLINFO, CRect:RECT, dLoop:DWORD

  SetObject xsi
  .if [xsi].dInScrollUpdate != FALSE || [xsi].hWnd == 0
    ExitMethod
  .endif
  mov [xsi].dInScrollUpdate, TRUE
  mov dLoop, 2                                          ;Scroll bars change the client size
  .while dLoop != 0
    ;Visible rows
    mov eax, [xsi].ClientSize.y
    sub eax, [xsi].dHdrHeightUse
    .if sdword ptr eax <= 0
      mov eax, 1
    .else
      xor edx, edx
      mov ecx, [xsi].dRowHeightUse
      .if ecx == 0
        mov ecx, 1
      .endif
      div ecx
      .if eax == 0
        mov eax, 1
      .endif
    .endif
    mov [xsi].dVisRows, eax

    ;Clamp the positions
    mov eax, [xsi].dRowCount
    sub eax, [xsi].dVisRows
    .if sdword ptr eax < 0
      xor eax, eax
    .endif
    .if [xsi].dTopRow > eax
      mov [xsi].dTopRow, eax
    .endif
    mov eax, [xsi].dTotalWidth
    sub eax, [xsi].ClientSize.x
    .if sdword ptr eax < 0
      xor eax, eax
    .endif
    .if [xsi].dScrollX > eax
      mov [xsi].dScrollX, eax
    .endif

    ;Vertical scroll bar
    mov ScrInfo.cbSize, sizeof(SCROLLINFO)
    mov ScrInfo.fMask, SIF_RANGE or SIF_PAGE or SIF_POS
    m2z ScrInfo.nMin
    mov eax, [xsi].dRowCount
    .if eax == 0
      mov ScrInfo.nMax, 0
      mov ScrInfo.nPage, 1
    .else
      dec eax
      mov ScrInfo.nMax, eax
      m2m ScrInfo.nPage, [xsi].dVisRows, eax
    .endif
    m2m ScrInfo.nPos, [xsi].dTopRow, eax
    invoke SetScrollInfo, [xsi].hWnd, SB_VERT, addr ScrInfo, TRUE

    ;Horizontal scroll bar
    mov eax, [xsi].dTotalWidth
    .if eax == 0
      mov ScrInfo.nMax, 0
      mov ScrInfo.nPage, 1
    .else
      dec eax
      mov ScrInfo.nMax, eax
      mov eax, [xsi].ClientSize.x
      .if eax == 0
        mov eax, 1
      .endif
      mov ScrInfo.nPage, eax
    .endif
    m2m ScrInfo.nPos, [xsi].dScrollX, eax
    invoke SetScrollInfo, [xsi].hWnd, SB_HORZ, addr ScrInfo, TRUE

    ;Client size changed?
    invoke GetClientRect, [xsi].hWnd, addr CRect
    mov eax, CRect.right
    mov ecx, CRect.bottom
    .break .if eax == [xsi].ClientSize.x && ecx == [xsi].ClientSize.y
    mov [xsi].ClientSize.x, eax
    mov [xsi].ClientSize.y, ecx
    dec dLoop
  .endw
  mov [xsi].dInScrollUpdate, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     GridView.WndProc
; Purpose:    Dispatching of window messages.
; Arguments:  Arg1: Message identifier.
;             Arg2: First message parameter.
;             Arg3: Second message parameter.
; Return:     eax = This value is the result of the message processing and depends on the msg ID.
;             Window HANDLE is passed in pSelf (hidden parameter).

Method GridView.WndProc, uses xsi, uMsg:DWORD, wParam:WPARAM, lParam:LPARAM
;  DbgMessage uMsg, "GridView.WndProc"
  .if uMsg == WM_NCCREATE
    mov xax, lParam
    .if [xax].CREATESTRUCT.lpCreateParams == NULL
      ;If lpCreateParams is NULL, then it is a resource call => Create new object instance
      mov xsi, $New(GridView)
      OCall xsi::GridView.InitRes, pSelf
    .else
      ;Init call
      mov xsi, [xax].CREATESTRUCT.lpCreateParams
      mrm [xsi].$Obj(GridView).hWnd, pSelf, xax
    .endif
    invoke SetWindowLongPtr, pSelf, GWLP_USERDATA, xsi
    OCall xsi::GridView.Dispatch, pSelf, uMsg, wParam, lParam
  .else
    invoke GetWindowLongPtr, pSelf, GWLP_USERDATA       ;if GWLP_USERDATA wasn't set,
    .if xax == NULL                                     ;GetWindowLongPtr returns NULL
      invoke DefWindowProc, pSelf, uMsg, wParam, lParam
    .else
      OCall xax::GridView.Dispatch, pSelf, uMsg, wParam, lParam
    .endif
  .endif
MethodEnd

endif
