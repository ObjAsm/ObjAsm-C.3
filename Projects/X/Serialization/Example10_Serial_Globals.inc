; ==================================================================================================
; Title:      Example10_Serial_Globals.inc
; Author:     G. Friedrich
; Version:    See Example10_Serial.asm
; Purpose:    ObjAsm Example Application 10 with serialization.
; ==================================================================================================


include Example10_Serial_Shared.inc

%CStr szAppTitle, "&APP_TITLE"
%CStr szAboutText,"&ABOUT_TEXT", 13, 10, \
                  "Version &VER_PRODUCTVERSION_STR", 13, 10, \
                  "Designed with ObjAsm", 13, 10, \
                  "© &COPYRIGHT", 13, 10, 13, 10, \ 
                  @CatStr(<!">, %BUILD_DATE_STR, \
                          <  -  Build: >, %BUILD_NUMBER, <->, %ASSEMBLER, <->, \
                          %TARGET_MODE_STR, <->, %BUILD_BITNESS, <!">)

DemoApp10ID     equ   5483621
MyClientID      equ   5483622
MyChildID       equ   5483623

;Context file header. Any change of the stored layout must increment CTX_FORMAT.
;  The bitness is part of the version, since pointers and handles are stored with BinWriteX.
CTX_MAGIC       equ   4330314Dh                         ;"M10C" in file byte order
CTX_FORMAT      equ   1
CTX_VERSION     equ   (TARGET_BITNESS shl 16) or CTX_FORMAT

.data
dSetupOption1   DWORD   3     ;None
