; ==================================================================================================
; Title:      GridViewControl_Globals.inc
; Author:     G. Friedrich
; Version:    See GridViewControl.asm
; Purpose:    ObjAsm GridView Control Application.
; ==================================================================================================


include GridViewControl_Shared.inc

CStr szIcoName,     "ICON_APP"
%CStr szAppTitle,   "&APP_TITLE"
%CStr szAboutText,  "&ABOUT_TEXT", 13, 10, \
                    "Version &VER_PRODUCTVERSION_STR", 13, 10, \
                    "Designed with ObjAsm", 13, 10, \
                    "(C) &COPYRIGHT", 13, 10, 13, 10, \
                    @CatStr(<!">, %BUILD_DATE_STR, \
                            <  -  Build: >, %BUILD_NUMBER, <->, %ASSEMBLER, <->, \
                            %TARGET_MODE_STR, <->, %TARGET_BITNESS, <!">)

;Per monitor DPI awareness (loaded dynamically)
DPI_AWARENESS_CTX_PER_MONITOR_V2  equ   -4
SetDpiAwarenessCtxProc  typedef proto :POINTER
PSetDpiAwarenessCtxProc typedef ptr SetDpiAwarenessCtxProc

.data?
pSetDpiAwarenessCtx     PSetDpiAwarenessCtxProc   ?

.const
szSetDpiAwarenessCtx    db "SetProcessDpiAwarenessContext", 0

;Column indices of the demo grids
COL_NAME                equ   0
COL_VALUE               equ   1
COL_ACTIVE              equ   2
COL_KIND                equ   3
COL_MODE                equ   4
COL_HOTKEY              equ   5
COL_FILE                equ   6
COL_ACTION              equ   7
COL_COUNT               equ   8

GRID_ID_LEFT            equ   100
GRID_ID_RIGHT           equ   101
