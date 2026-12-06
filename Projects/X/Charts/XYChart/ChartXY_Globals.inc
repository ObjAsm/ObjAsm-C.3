; ==================================================================================================
; Title:      ChartXY_Globals.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm globals for XY chart demonstration program.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


include ChartXY_Shared.inc

%CStr szAppTitle, "&APP_TITLE"
%CStr szAboutText,"&ABOUT_TEXT", 13, 10, \
                  "Version &VER_PRODUCTVERSION_STR", 13, 10, \
                  "Designed with ObjAsm", 13, 10, \
                  "© &COPYRIGHT", 13, 10, 13, 10, \
                  @CatStr(<!">, %BUILD_DATE_STR, \
                          <  -  Build: >, %BUILD_NUMBER, <->, %ASSEMBLER, <->, \
                          %TARGET_MODE_STR, <->, %BUILD_BITNESS, <!">)


CURVE_POINTS      equ    301                            ;Points of the calculated curves, 0.05 s each
MEASURED_POINTS   equ    31                             ;Points of the measurement, 0.5 s each
