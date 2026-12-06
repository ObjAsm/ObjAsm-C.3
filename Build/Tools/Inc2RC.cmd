@echo off
REM Usage: Inc2RC SrcFile DstFile
REM Translates a SrcFile from asm notation to a DstFile in RC notation.
REM Trailing comments are removed. A semicolon inside <...>, "..." or '...' belongs to the value.

setlocal ENABLEEXTENSIONS ENABLEDELAYEDEXPANSION

REM Work in a single byte code page, so that accented characters pass unchanged even when
REM the console uses UTF-8 (chcp 65001). The code page is restored at the end.
for /f "tokens=2 delims=:." %%c in ('chcp') do set /a I2R_CP=%%c
chcp 1252 >nul

echo Inc2RC is converting %1 ...
if not [!LogFile!] == [] (
  echo Inc2RC is converting %1 ...>> !LogFile!
)

if [%~1]==[] (
  echo inc2rc error: missing argument
  chcp !I2R_CP! >nul
  exit /b 1
) else (
  set SrcFile=%~1
  set SrcFileNoExt=!SrcFile:~0,-4!

  if [%~2]==[] (
    set DstFile=!SrcFileNoExt!.tmp
  ) else (
    set DstFile=%~2
  )
  echo //RC-file created by Inc2RC from !SrcFile! on %DATE%, %TIME%> !DstFile!
  echo.>> !DstFile!

  for /f "tokens=1,2,*" %%A in (!SrcFile!) do (
    set Text=%%C
    if defined Text if not "!Text:;=!" == "!Text!" call :StripComment
    if "%%B" == "=" (
      echo #define %%A !Text!>> !DstFile!
    ) else (
      set FirstChar=!Text:~0,1!
      if "!FirstChar!" == "<" (
        set Text=!Text:^<="!
        set Text=!Text:^>="!
        call :Trim !Text! Text
      )
      if "%%B" == "equ" (
        echo #define %%A !Text!>> !DstFile!
      ) else (
        if "%%B" == "textequ" (
          echo #define %%A !Text!>> !DstFile!
        ) else (
          echo Conversion failed:  %%A %%B %%C
          if not [!LogFile!] == [] (
            echo Conversion failed:  %%A %%B %%C>> !LogFile!
          )
        )
      )
    )
  )
)
chcp !I2R_CP! >nul
goto :EOF

:Trim
set %2=%1
goto :EOF

:StripComment
REM Cuts Text at the first semicolon outside of a delimited string and trims it on the right.
set DQuote="
set "Close="
set Pos=0
:StripNext
set "Char=!Text:~%Pos%,1!"
if not defined Char goto :StripCut
if defined Close (
  if "!Char!" == "!Close!" set "Close="
) else (
  if "!Char!" == ";" goto :StripCut
  if "!Char!" == "<" set "Close=>"
  if "!Char!" == "'" set "Close='"
  if "!Char!" == "!DQuote!" set "Close=!DQuote!"
)
set /a Pos+=1
goto :StripNext
:StripCut
set "Text=!Text:~0,%Pos%!"
:StripTrim
if not defined Text goto :EOF
if "!Text:~-1!" == " " set "Text=!Text:~0,-1!" & goto :StripTrim
if "!Text:~-1!" == "	" set "Text=!Text:~0,-1!" & goto :StripTrim
goto :EOF
