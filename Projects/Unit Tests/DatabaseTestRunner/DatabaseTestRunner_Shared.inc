; ==================================================================================================
; Title:      DatabaseTestRunner_Shared.inc
; Author:     G. Friedrich
; Purpose:    Shared definitions for this ObjAsm application.
; Version:    See DatabaseTestRunner.asm

; Description:
;   This file provides project metadata and build information for this application.
;   The definitions here are included by the resource script (.rc) and may also be referenced by
;   the application framework.
;
;   Several values (e.g., BUILD_NUMBER, BUILD_DATE_STR) are automatically updated during the build
;   process by "Inc2RC.cmd" to ensure consistent version tracking across all compiled components.

; ==================================================================================================


;General information
APP_TITLE                     textequ   <Database Test Runner>
ABOUT_TEXT                    textequ   <Database Test Runner>
COPYRIGHT                     textequ   <G. Friedrich   November 2026> 
VER_FILEVERSION               equ       1,0,0,0
VER_FILEVERSION_STR           textequ   <1.0>
VER_PRODUCTVERSION            equ       1,0,0,0
VER_PRODUCTVERSION_STR        equ       <1.0>

;Build information - updated automatically -
BUILD_NUMBER                  equ       18
BUILD_DATE_STR                textequ   <2026-12-02>
BUILD_BITNESS                 equ       64
BUILD_MODE                    equ       DBG

;Menu IDs
IDM_EXIT                      equ       1000
IDM_HELP                      equ       1001
IDM_ABOUT                     equ       1999

IDC_TEXT_ABOUT                equ       100

BUILD_BIN_FORMAT              equ       EXE
BUILD_BIN_SUFFIX_STR          textequ   <>
