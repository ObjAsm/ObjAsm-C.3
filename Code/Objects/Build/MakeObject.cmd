REM Called by MakeObjects.cmd, which sets the targets and the tools (OA_SET.cmd)

set /a ObjectIndex+=1
echo Object !ObjectIndex! of !ObjectCount!: %1
call %Assembler% @"%OBJASM_PATH%\Build\Options\OPT_ASM_LIB_!TARGET_BITNESS!.txt" "%OBJASM_PATH%\Code\Objects\%1.asm"
if errorlevel 1 (
  set /a FailedObjects+=1
  echo. --- Error compiling source file ---
  echo. --- Press any key to continue ---
  pause > nul
) else (
  REM Create the .lib file
  call %LibraryCompiler% @"%OBJASM_PATH%\Build\Options\OPT_LIB_%TARGET_MODE%_%TARGET_BITNESS%.txt" %1.obj /OUT:"%TARGET_FOLDER%\%1.lib"
  if not exist "%TARGET_FOLDER%\%1.lib" (
    set /a FailedObjects+=1
    echo. --- Error building the lib file ---
    echo. --- Press any key to continue ---
    pause > nul
  ) else (
    if exist *.obj del *.obj
  )
)
