; ==================================================================================================
; Title:      ADETest_TextColumns.asm
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ADE unit tests - Tab columns, number checks and string searches (ADE_Helper.inc).
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             The procedures under test are not copied: BUILD_PRE.cmd extracts them from the
;             current ADE sources into ADE_Extract.inc before every build (ExtractAdeCode.ps1).
;             Build:  Make.cmd (debug output to the DebugCenter window).
;                     Set ADE_TEST_LOG=1 before building to write the output to the log file
;                     ADETEST_TEXTCOLUMNS.dbg instead.
;             Run:    The tests run immediately; the process exit code is the number of failed
;                     checks (0 = all passed).
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
TEST_DBG_DEV textequ <WND>                              ;Default: DebugCenter window
ifidn @Environ(ADE_TEST_LOG), <1>
  TEST_DBG_DEV textequ <LOG>                            ;Log file ADETEST_TEXTCOLUMNS.dbg
endif
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU), DEBUG(TEST_DBG_DEV)

;Load or build the following objects
MakeObjects Primer

TEST_GROUP_PROC textequ <TestTextColumnFunctions>

include <..\..\ObjMem Unit Test\Common\TestCommon.inc>  ;Test infrastructure (shared)
include Test_TextColumns.inc                            ;Tests of this group
include <..\..\ObjMem Unit Test\Common\TestRunner.inc>  ;Entry point + summary

end
