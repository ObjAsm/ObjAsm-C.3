REM ================================================================================================
REM Title:    TestTarget.cmd
REM Purpose:  Select the build configuration of an ObjMem group test project.
REM Usage:    Called by the BUILD_PRE.cmd file of each group folder, after OA_TARGET.cmd has read the
REM           default targets (64 bit, WIDE) from the project file.
REM           The configuration is the first of these values found:
REM             - an argument of Make.cmd:             32A, 32W, 64A or 64W
REM             - the environment variable             OBJMEM_TEST_CFG
REM             - none: 64 bit WIDE, output file name without suffix
REM Notes:    ObjMemTest_xxx.asm reads OBJMEM_TEST_CFG to select the matching SysSetup line.
REM ================================================================================================

for %%A in (%*) do (
  for %%C in (32A 32W 64A 64W) do if /i "%%~A" == "%%C" set OBJMEM_TEST_CFG=%%C
)

if defined OBJMEM_TEST_CFG (
  set CfgFound=
  for %%C in (32A 32W 64A 64W) do if /i "!OBJMEM_TEST_CFG!" == "%%C" set CfgFound=%%C
  if not defined CfgFound (
    echo ERROR: invalid OBJMEM_TEST_CFG value: !OBJMEM_TEST_CFG!
    echo ERROR: invalid OBJMEM_TEST_CFG value: !OBJMEM_TEST_CFG!>> !LogFile!
    exit /b 1
  )
  set OBJMEM_TEST_CFG=!CfgFound!
  set TARGET_BITNESS=!CfgFound:~0,2!
  set TARGET_STRING_TYPE=WIDE
  if "!CfgFound:~2,1!" == "A" set TARGET_STRING_TYPE=ANSI
  set TARGET_SUFFIX_STR=_!CfgFound!
  echo.  Test configuration: !CfgFound!
  echo Test configuration: !CfgFound!>> !LogFile!
)
exit /b 0
