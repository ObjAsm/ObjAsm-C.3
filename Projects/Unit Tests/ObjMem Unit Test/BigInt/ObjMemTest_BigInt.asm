; ==================================================================================================
; Title:      ObjMemTest_BigInt.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjMem library unit tests - Extended-precision integer arithmetic.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             Build:  Make.cmd (64 bit WIDE, debug output to the DebugCenter window).
;                     Make.cmd 32A, 32W, 64A or 64W builds the given configuration.
;                     Set OBJMEM_TEST_LOG=1 before building to write the output to the log file
;                     OBJMEMTEST_BIGINT.dbg instead.
;             Run:    The tests run immediately; the process exit code is the number of failed
;                     checks (0 = all passed).
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
TEST_DBG_DEV textequ <WND>                              ;Default: DebugCenter window
ifidn @Environ(OBJMEM_TEST_LOG), <1>
  TEST_DBG_DEV textequ <LOG>                            ;Log file OBJMEMTEST_BIGINT.dbg
endif
;Build configuration: 64 bit WIDE or the one selected by OBJMEM_TEST_CFG, see ..\Common\TestTarget.cmd
TEST_SYSTEM  textequ <WIN64>
TEST_STRINGS textequ <WIDE_STRING>
ifidn @Environ(OBJMEM_TEST_CFG), <32A>
  TEST_SYSTEM  textequ <WIN32>
  TEST_STRINGS textequ <ANSI_STRING>
elseifidn @Environ(OBJMEM_TEST_CFG), <32W>
  TEST_SYSTEM  textequ <WIN32>
elseifidn @Environ(OBJMEM_TEST_CFG), <64A>
  TEST_STRINGS textequ <ANSI_STRING>
endif
if 0                                                    ;Not assembled: default targets for OA_TARGET.cmd
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU), DEBUG(TEST_DBG_DEV)
endif
% SysSetup OOP, TEST_SYSTEM, TEST_STRINGS, CPU(SSE2, FPU), DEBUG(TEST_DBG_DEV)

% include &IncPath&Windows\oleauto.inc
% include &MacPath&BStrings.inc
% include &MacPath&fMath.inc

% includelib &LibPath&Windows\shell32.lib
% includelib &LibPath&Windows\shlwapi.lib
% includelib &LibPath&Windows\OleAut32.lib

;Load or build the following objects
MakeObjects Primer, Stream, WinPrimer
MakeObjects Button, Hyperlink
MakeObjects Window, Dialog, DialogModal, DialogAbout
MakeObjects WinApp, SdiApp

TEST_GROUP_PROC textequ <TestBigIntFunctions>

include ..\Common\TestCommon.inc                        ;Test infrastructure
if TARGET_BITNESS eq 64
  include Test_BigInt.inc                               ;Tests of this group, 64-bit procedures
else
  include Test_BigInt32.inc                             ;Tests of this group, 32-bit procedures
endif
include ..\Common\TestRunner.inc                        ;Entry point + summary

end
