; ==================================================================================================
; Title:      ChartXYDecimation_Globals.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm globals for XY chart decimation demonstration program.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================


include ChartXYDecimation_Shared.inc

%CStr szAppTitle, "&APP_TITLE"
%CStr szAboutText,"&ABOUT_TEXT", 13, 10, \
                  "Version &VER_PRODUCTVERSION_STR", 13, 10, \
                  "Designed with ObjAsm", 13, 10, \
                  "© &COPYRIGHT", 13, 10, 13, 10, \
                  @CatStr(<!">, %BUILD_DATE_STR, \
                          <  -  Build: >, %BUILD_NUMBER, <->, %ASSEMBLER, <->, \
                          %TARGET_MODE_STR, <->, %BUILD_BITNESS, <!">)


LINE_POINTS       equ    1000000                        ;Line series points, ascending X
SCATTER_POINTS    equ    100000                         ;Scatter series points, random X
SPIKE_PERIOD      equ    99991                          ;Line points between two spikes
SPIKE_OFFSET      equ    50000                          ;Position of the spike in each period

.data
dRndSeed          DWORD  12345678h                      ;LCG state, shared by all windows
dRndTmp           DWORD  0

.const
r8Rnd             REAL8  9.313225746154785e-10          ;1/2^30
r8Million         REAL8  1000000.0
r8LineStep        REAL8  0.0001                         ;10 kHz sampling => 100 s
r8SlowFreq        REAL8  1.2566370614359172             ;2*pi*0.2 Hz
r8SlowAmp         REAL8  5.0
r8FastFreq        REAL8  18.84955592153876              ;2*pi*3 Hz
r8FastAmp         REAL8  1.0
r8LineNoise       REAL8  0.3
r8Spike           REAL8  12.0
r8ScatterHalfT    REAL8  50.0
r8ScatterNoise    REAL8  1.5
