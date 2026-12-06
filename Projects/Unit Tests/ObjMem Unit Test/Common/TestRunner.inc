; ==================================================================================================
; Title:      TestRunner.inc
; Author:     G. Friedrich
; Purpose:    Common program entry point for all ObjMem group test projects.
; Version:    See the group project .asm file.
;
; Description:
;   The including project must define TEST_GROUP_PROC (name of the group test procedure) before
;   including this file. The program runs the group tests, outputs a summary and exits with the
;   number of failed checks as process exit code (0 = all passed).
; ==================================================================================================


.code
start proc                                              ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model
  DbgClearAll

  invoke TEST_GROUP_PROC                                ;Run the tests of this group

  DbgLine2
  DbgText "Test summary"
  DbgDec dTestPass, "Passed checks"
  DbgDec dTestFail, "Failed checks"
  DbgDec dTestSkip, "Skipped procedures"
  .if dTestFail == 0
    DbgText "RESULT: ALL PASSED"
  .else
    DbgWarning "RESULT: FAILURES DETECTED"
  .endif

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, dTestFail                         ;Exit code = number of failed checks
start endp
