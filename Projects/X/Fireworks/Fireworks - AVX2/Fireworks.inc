; ==================================================================================================
; Title:      Fireworks.inc
; Author:     G. Friedrich
; Version:    1.3.0
; Purpose:    ObjAsm support of Fireworks objects.
; Notes:      Version 1.3.0, December 2026 (Fireworks - AVX2)
;              - Blur: AVX2, 32 bytes per iteration.
;              - Flash: AVX2 and FMA3, 8 light blocks (16 pixels) per iteration.
;             Version 1.2.0, December 2026
;              - Features of Fireworks - GPU: pause (dPaused), explosion at a given position
;                (Launch, executed by FireThread), Init can be called again after Done (resize).
;              - FireShellRecycle: FPU stack leak fixed (4 values loaded, only 2 were unloaded).
;              - FireShell memory is zeroed: all shells start expired instead of with random life.
;             Version 1.1.0, December 2026
;              - Frame pacing: timeBeginPeriod(1), exact Sleep, "Patch" removed, FRAMERATE 60.
;              - FPU initialization moved into FireThread (control word is per thread).
;              - Blur: SSE2, 16 bytes per iteration.
;              - Flash: SSE2/SSE instead of MMX/x87, no emms in loop, invariants hoisted,
;                skipped when the light has faded; returns the Pixelfield to display.
;              - Done: handles and pointers reset (safe against a second call).
;             Version 1.0.0, July 2006
;              - Initial release.
; ==================================================================================================


FRAMERATE       equ   60                    ;Target framerate in frames per second
FireworksID     equ   123456                ;Random number
FWK_OUTOFMEMORY equ   1256987               ;Random number

FWK_Mode  record  FWK_Unused:29 = 0,   \    ;Unused bits
                  FWK_GMode:1 = 0,     \    ;Atmosphere or outer-space
                  FWK_CMode:1 = 0,     \    ;Color shifter
                  FWK_EMode:1 = 0           ;Special effects


; --------------------------------------------------------------------------------------------------
; Object:     Fireworks
; Purpose:    Implement a GDI based firework using AVX2 technology.

Object Fireworks, FireworksID, Primer
  StaticMethod    Blur
  RedefineMethod  Done
  StaticMethod    FireShellExpodeAG,  POINTER
  StaticMethod    FireShellExpodeOS,  POINTER
  StaticMethod    FireShellRecycle,   POINTER, DWORD, DWORD
  StaticMethod    FireShellRender,    POINTER, DWORD
  StaticMethod    FireThread
  StaticMethod    Flash,              DWORD, DWORD, DWORD
  RedefineMethod  Init,               POINTER, HWND, PRECT
  StaticMethod    Launch,             DWORD, DWORD

  DefineVariable  hOutputWnd,         HWND,       0
  DefineVariable  OutputRect,         RECT,       {0, 0, 0, 0}
  DefineVariable  dWidth,             DWORD,      0             ;Must be a multiple of 4
  DefineVariable  dHeight,            DWORD,      0
  DefineVariable  hDC,                HDC,        0
  DefineVariable  hFireThread,        HANDLE,     0
  DefineVariable  dTerminate,         DWORD,      FALSE         ;Thread finalization flag
  DefineVariable  pFireShellsMemory,  POINTER,    NULL          ;FireShell memory block
  DefineVariable  dFireShellCount,    DWORD,      5
  DefineVariable  dFireShellSparks,   DWORD,      200           ;Sparks per FireShell
  DefineVariable  dFireShellSize,     DWORD,      0
  DefineVariable  dMode,              FWK_Mode,   {0, 1, 0, 1}
  DefineVariable  dFrameCount,        DWORD,      0
  DefineVariable  BmpInfo,            BITMAPINFO, {{40, 0, 0, 1, 24, 0, 0, 0, 0, 0, 0}}
  DefineVariable  pPixelMemBlock,     POINTER,    NULL          ;Memory block for both Pixelfields
  DefineVariable  pPixelfield1,       POINTER,    NULL          ;-> Source Pixelfield
  DefineVariable  pPixelfield2,       POINTER,    NULL          ;-> Destination Pixelfield
  DefineVariable  LightPosition,      POINT,      {0, 0}
  DefineVariable  dFlashIntensity,    DWORD,      0
  DefineVariable  r4FlashFactor,      REAL4,      0.92
  DefineVariable  dMaxPower,          DWORD,      5
  DefineVariable  dMinLife,           DWORD,      500
  DefineVariable  dFadeLevel,         DWORD,      1
  DefineVariable  r4Gravity,          REAL4,      0.00024
  DefineVariable  r4XCut,             REAL4,      0.00064
  DefineVariable  dMotion,            DWORD,      16
  DefineVariable  dPaused,            DWORD,      FALSE         ;Set by the owner, read by FireThread
  DefineVariable  dLaunchPending,     DWORD,      FALSE         ;Set by Launch, reset by FireThread
  DefineVariable  LaunchPosition,     POINT,      {0, 0}        ;Pixelfield coordinates

  Embed   RenderWatch,    StopWatch
ObjectEnd

; ==================================================================================================

if IMPLEMENT

.const
Fireworks_ChemTable DWORD $RGB(000h, 0E0h, 0A0h, 0FFh), \
                          $RGB(000h, 0F0h, 080h, 030h), \
                          $RGB(000h, 0E6h, 0C0h, 080h), \
                          $RGB(000h, 040h, 0B0h, 070h), \
                          $RGB(000h, 0AAh, 0D5h, 080h)
r4Fwk_One   REAL4   1.0
r4Fwk_255   REAL4   255.0

align 32
Fwk_BlockOfs  DWORD   0, 2, 4, 6, 8, 10, 12, 14         ;x offsets of 8 consecutive 2x2 blocks
r4Fwk_One8    REAL4   8 dup(1.0)
r4Fwk_255x8   REAL4   8 dup(255.0)
Fwk_Spread0   BYTE    0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2   ;Light byte of each block
Fwk_Spread1   BYTE    2, 2, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 5, 5   ;  over its 6 bytes
Fwk_Spread2   BYTE    5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7   ;  (2 pixels x 3 bytes)

Spark struc
  r4X       REAL4   ?                       ;Position
  r4Y       REAL4   ?
  r4XVel    REAL4   ?                       ;Velocity
  r4YVel    REAL4   ?
Spark ends

FireShellHeader struc
  Position  POINT   {?, ?}
  dLife     DWORD   ?
  r4Air     REAL4   ?
FireShellHeader ends

;FireShell struc
;  FireShellHeader {}
;  Spark1  Spark   {}                       ;Array of Sparks
;  Spark2  Spark   {}
;  ...
;FireShell ends

externdef dRandomSeed:DWORD                 ;ObjMem32.lib

.code
; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.Blur
; Purpose:    Blur AVX2 algo for 24bit color bitmaps.
; Arguments:  None.
; Return:     Nothing.
; Note:       The algo works byte by byte (channel independent), so 32 bytes are processed per
;             iteration regardless of the 3 byte pixel size. vpmovzxbw widens 16 bytes to 16 words,
;             so no lane crossing is needed until vpackuswb, which vpermq puts back in order.
;             It may write up to 31 bytes beyond the bitmap end and read up to 31 bytes beyond
;             the last neighbour line. Both are covered by the memory allocated in Init
;             (4 bytes per pixel for 3 used, plus 2 extra lines).
;             Only ymm0..ymm5 are used (xmm6..xmm15 are nonvolatile on WIN64).

Method Fireworks.Blur, uses xbx xdi xsi
  local dByteCount:DWORD

  SetObject xcx
  ;Swap pointers
  mov xdi, [xcx].pPixelfield2
  mov xsi, [xcx].pPixelfield1
  mov [xcx].pPixelfield1, xdi
  mov [xcx].pPixelfield2, xsi

  movd xmm4, [xcx].dFadeLevel
  vpbroadcastw ymm4, xmm4                               ;ymm4 = 16 x fade level (WORD)
  mov eax, [xcx].dWidth
  lea eax, [eax + eax*2]                                ;*3 = scanline byte count
  mov ebx, eax
  imul eax, [xcx].dHeight
  mov dByteCount, eax
  lea edx, [ebx - 3]
  add ebx, 3                                            ;xbx = offset to the pixel below
  neg xdx                                               ;xdx = offset to the pixel above
  xor eax, eax
  sub xsi, 3                                            ;xsi -> left neighbour
  ReleaseObject

  align ALIGN_CODE
  .repeat
    vpmovzxbw ymm0, XMMWORD ptr [xsi]                   ;Left neighbours
    vpmovzxbw ymm1, XMMWORD ptr [xsi + 16]
    vpmovzxbw ymm2, XMMWORD ptr [xsi + 6]               ;Right neighbours
    vpmovzxbw ymm3, XMMWORD ptr [xsi + 22]
    vpaddw ymm0, ymm0, ymm2
    vpaddw ymm1, ymm1, ymm3

    vpmovzxbw ymm2, XMMWORD ptr [xsi + xbx]             ;Neighbours below
    vpmovzxbw ymm3, XMMWORD ptr [xsi + xbx + 16]
    vpaddw ymm0, ymm0, ymm2
    vpaddw ymm1, ymm1, ymm3

    vpmovzxbw ymm2, XMMWORD ptr [xsi + xdx]             ;Neighbours above
    vpmovzxbw ymm3, XMMWORD ptr [xsi + xdx + 16]
    vpaddw ymm0, ymm0, ymm2
    vpaddw ymm1, ymm1, ymm3

    vpsrlw ymm0, ymm0, 2                                ;Neigbours only, i.e. smoky blur
    vpsrlw ymm1, ymm1, 2
    vpsubusw ymm0, ymm0, ymm4                           ;Fade
    vpsubusw ymm1, ymm1, ymm4
    vpackuswb ymm0, ymm0, ymm1                          ;Lanes: 0-7, 16-23, 8-15, 24-31
    vpermq ymm0, ymm0, 0D8h                             ;Bytes 0..31 in order
    vmovdqu YMMWORD ptr [xdi + xax], ymm0
    add xsi, 32
    add eax, 32
  .until eax > dByteCount
  vzeroupper                                            ;Avoid AVX-SSE transition penalties
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.Done
; Purpose:    Finalize the Fireworks object.
; Arguments:  None.
; Return:     Nothing.

Method Fireworks.Done, uses xsi
  SetObject xsi
  .if [xsi].hFireThread != 0
    mov [xsi].dTerminate, TRUE                          ;Set Termination flag
    invoke WaitForSingleObject, [xsi].hFireThread, 1000
    .if eax == WAIT_TIMEOUT
      DbgWarning "Timeout: terminating fireworks thread"
      invoke TerminateThread, [xsi].hFireThread, -1
    .endif
    invoke CloseHandle, [xsi].hFireThread
    mov [xsi].hFireThread, 0
  .endif

  ;Start Housekeeping
  .if [xsi].pPixelMemBlock != NULL
    MemFree [xsi].pPixelMemBlock
    mov [xsi].pPixelMemBlock, NULL
    mov [xsi].pPixelfield1, NULL
    mov [xsi].pPixelfield2, NULL
  .endif
  .if [xsi].pFireShellsMemory != NULL
    MemFree [xsi].pFireShellsMemory
    mov [xsi].pFireShellsMemory, NULL
  .endif
  .if [xsi].hDC != 0
    OCall [xsi].RenderWatch::StopWatch.Done
    invoke ReleaseDC, [xsi].hOutputWnd, [xsi].hDC
    mov [xsi].hDC, 0
  .endif

  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.FireShellExpodeAG
; Purpose:    Explosion effect with Air and Gravity.
; Arguments:  Arg1: -> FireShell.
; Return:     eax = Remaining life.

Method Fireworks.FireShellExpodeAG, uses xdi, pFireShell:POINTER
  SetObject xcx
  mov xdi, pFireShell
  fld [xcx].r4Gravity                                   ;Acceleration due to gravity
  fld [xdi].FireShellHeader.r4Air                       ;Air resistance
  add xdi, sizeof FireShellHeader
  mov eax, [xcx].dFireShellSparks
  dec eax
  shl eax, 4
  add xdi, xax

  align ALIGN_CODE
  .repeat
    fld [xdi].Spark.r4XVel                              ;x velocity
    fmul st(0), st(1)                                   ;Deceleration by air
    fst [xdi].Spark.r4XVel
    fadd [xdi].Spark.r4X                                ;x coordinate
    fstp [xdi].Spark.r4X
    fld [xdi].Spark.r4YVel                              ;y velocity
    fmul st(0), st(1)                                   ;Deceleration by air
    fadd st(0), st(2)                                   ;Gravity
    fst [xdi].Spark.r4YVel
    fadd [xdi].Spark.r4Y                                ;y coordinate
    fstp [xdi].Spark.r4Y
    sub xdi, sizeof(Spark)
    sub xax, sizeof(Spark)
  .until CARRY?
  fUnload 2
  dec [xdi - sizeof FireShellHeader + sizeof(Spark)].FireShellHeader.dLife
  mov eax, [xdi - sizeof FireShellHeader + sizeof(Spark)].FireShellHeader.dLife  ;Return life
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.FireShellExpodeOS
; Purpose:    Explosion effect i Outer Space.
; Arguments:  Arg1: -> FireShell.
; Return:     eax = Remaining life.

Method Fireworks.FireShellExpodeOS, uses xdi, pFireShell:POINTER
  SetObject xcx
  mov xdi, pFireShell
  add xdi, sizeof FireShellHeader
  mov eax, [xcx].dFireShellSparks
  dec eax
  shl eax, $Log2(sizeof(Spark))
  add xdi, xax

  align ALIGN_CODE
  .repeat
    fld [xdi].Spark.r4X                                 ;x coordinate
    fadd [xdi].Spark.r4XVel                             ;x velocity
    fstp [xdi].Spark.r4X
    fld [xdi].Spark.r4Y                                 ;y coordinate
    fadd [xdi].Spark.r4YVel                             ;y velocity
    fstp [xdi].Spark.r4Y
    sub xdi, sizeof(Spark)
    sub xax, sizeof(Spark)
  .until CARRY?
  dec [xdi - sizeof FireShellHeader + sizeof(Spark)].FireShellHeader.dLife
  mov eax, [xdi - sizeof FireShellHeader + sizeof(Spark)].FireShellHeader.dLife  ;Return life
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.FireShellRecycle
; Purpose:    Recycle fire shell.
; Arguments:  Arg1: -> FireShell.
;             Arg2: X position.
;             Arg3: Y position.
; Return:     Nothing.

Method Fireworks.FireShellRecycle, uses xbx xdi xsi, pFireShell:POINTER, dx1:DWORD, dy1:DWORD
  local dVar1:DWORD, dVar2:DWORD

  SetObject xsi
  mov xdi, pFireShell
  mov eax, dx1
  mov [xdi].FireShellHeader.Position.x, eax
  mov [xsi].LightPosition.x, eax
  mov eax, dy1
  mov [xdi].FireShellHeader.Position.y, eax
  mov [xsi].LightPosition.y, eax
  mov eax, [xsi].dFlashIntensity                        ;having only one light source
  add eax, 3200                                         ;3200 million jouls...!
  mov [xsi].dFlashIntensity, eax                        ;add if previous lighting not extinguished

  invoke Random32, 20
  inc eax
  imul [xsi].dMinLife
  mov ebx, eax                                          ;Sync explosions by mouse clicks with rest
  mov eax, [xdi].FireShellHeader.dLife                  ;by maintaining minimum delay of dMminLife'
  xor edx, edx
  idiv [xsi].dMinLife
  add edx, ebx
  mov [xdi].FireShellHeader.dLife, edx

  invoke Random32, 30
  add eax, 10
  mov dVar1, eax
  mov dVar2, 10000
  fld1
  fild dVar1
  fidiv dVar2
  fsubp st(1), st(0)
  fstp [xdi].FireShellHeader.r4Air
  add xdi, sizeof FireShellHeader
  fild dy1
  fild dx1
  mov dVar1, 1000
  fild dVar1                                            ;1000 (constant)
  invoke Random32, [xsi].dMaxPower
  inc eax
  mov dVar1, eax
  fild dVar1                                            ;Power
  mov ebx, [xsi].dFireShellSparks
  dec ebx
  shl ebx, 4
  add xdi, xbx

  align ALIGN_CODE                                      ;Cycle trough all Sparks
  .repeat
    invoke Random32, 2000
    mov dVar2, eax
    fild dVar2
    fsub st(0), st(2)
    fdiv st(0), st(2)
    fmul st(0), st(1)
    fstp [xdi].Spark.r4XVel
    fld st(0)
    fmul st(0), st(0)
    fld [xdi].Spark.r4XVel
    fmul st(0), st(0)
    fsubp st(1), st(0)
    fsqrt
    invoke Random32, 2000
    mov dVar2, eax
    fild dVar2
    fsub st(0), st(3)
    fdiv st(0), st(3)
    fmulp st(1), st(0)
    fstp [xdi].Spark.r4YVel
    fld st(2)
    fstp [xdi].Spark.r4X
    fld st(3)
    fstp [xdi].Spark.r4Y
    sub xdi, sizeof(Spark)
    sub xbx, sizeof(Spark)
  .until CARRY?
  fUnload 4                                             ;dy1, dx1, 1000, Power
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.FireShellRender
; Purpose:    Render a fire shell.
; Arguments:  Arg1: -> FireShell.
;             Arg2: Color index value.
; Return:     Nothing.

Method Fireworks.FireShellRender, uses xbx xdi xsi, pFireShell:POINTER, dColorIndex:DWORD
  local r4XCut:DWORD, dVar1:DWORD, dVar2:DWORD, dHeight:DWORD, dWidth:DWORD, dFire:DWORD

  SetObject xsi
  mov xdi, pFireShell
  add xdi, sizeof FireShellHeader
  mov ebx, dColorIndex
  dec ebx
  mov xcx, offset Fireworks_ChemTable
  mov xdx, [xsi].pFireShellsMemory                      ;Floats are beautiful, and cheap source of
  add xdx, 32                                           ;the chemical used for multi colored fires
  mov eax, [xsi].dMode
  and eax, mask FWK_CMode
  cmovz xdx, xcx
  mov edx, [xdx + xbx*4]
  mov ecx, [xsi].dFireShellSparks
  dec ecx
  shl ecx, $Log2(sizeof(Spark))
  mov dFire, edx
  m2m dHeight, [xsi].dHeight, eax
  m2m dWidth, [xsi].dWidth, edx
  m2m r4XCut, [xsi].r4XCut, eax
  mov xsi, [xsi].pPixelfield1
  ReleaseObject
  add xdi, xcx

  align ALIGN_CODE
  .repeat
    fld [xdi].Spark.r4XVel
    fabs
    fld r4XCut                                          ;Low cost code for independant burnouts
    fcomip st(0), st(1)
    fistp dVar1
    .if CARRY?
      fld [xdi].Spark.r4X
      fistp dVar1
      fld [xdi].Spark.r4Y
      fistp dVar2
      mov eax, dVar2
      .if eax < dHeight
        mov ebx, dVar1
        .if ebx < dWidth
          imul dWidth
          add eax, ebx
          lea eax, [eax + eax*2]
          mov edx, dFire
          mov [xsi + xax], dx
          shr edx, 16
          mov [xsi + xax + 2], dl
        .endif
      .endif
    .endif
    sub xdi, sizeof(Spark)
    sub xcx, sizeof(Spark)
  .until CARRY?
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.FireThread
; Purpose:    Fireworks generation thread.
; Arguments:  None.
; Return:     Nothing.

Method Fireworks.FireThread, uses xbx xdi xsi
  local dHeight:DWORD, dMotion:DWORD

  SetObject xsi
  finit                                                 ;The FPU control word is per thread,
  fSetPrecision f_PRECISION_24BIT                       ;so it must be set here, not in Init
  invoke timeBeginPeriod, 1                             ;1 ms Sleep resolution
  .if [xsi].dErrorCode == OBJ_OK
    OCall [xsi].RenderWatch::StopWatch.Start
    align ALIGN_CODE
    .repeat
      .if [xsi].dPaused != FALSE
        invoke Sleep, 20
        OCall [xsi].RenderWatch::StopWatch.Reset
        OCall [xsi].RenderWatch::StopWatch.Start
        .continue
      .endif

      .if [xsi].dLaunchPending != FALSE                 ;Launch request from the owner thread
        mov [xsi].dLaunchPending, FALSE
        mov xdi, [xsi].pFireShellsMemory                ;xdi -> shell with the shortest life
        mov xdx, xdi
        mov ebx, [xsi].dFireShellCount
        .repeat
          mov eax, [xdx].FireShellHeader.dLife
          .if SDWORD ptr eax < [xdi].FireShellHeader.dLife
            mov xdi, xdx
          .endif
          mov eax, [xsi].dFireShellSize
          add xdx, xax
          dec ebx
        .until ZERO?
        OCall xsi.FireShellRecycle, xdi, [xsi].LaunchPosition.x, [xsi].LaunchPosition.y
      .endif

      m2m dMotion, [xsi].dMotion, eax
      align ALIGN_CODE
      .repeat
        mov ebx, [xsi].dFireShellCount                  ;ebx = ColorIndex
        mov xdi, [xsi].pFireShellsMemory
        align ALIGN_CODE
        .repeat
          OCall xsi.FireShellRender, xdi, ebx           ;xdi -> FireShell
          .ifBitSet [xsi].dMode, mask FWK_GMode
            OCall xsi.FireShellExpodeAG, xdi
          .else
            OCall xsi.FireShellExpodeOS, xdi
          .endif
          test eax, eax
          .if SIGN?                                     ;Expired?
            mov dHeight, $32($invoke(Random32, [xsi].dHeight))
            mov eax, [xsi].dWidth
            shl eax, 1
            invoke Random32, eax
            mov edx, [xsi].dWidth
            shr edx, 1
            sub eax, edx
            OCall xsi.FireShellRecycle, xdi, eax, dHeight
          .endif
          mov eax, [xsi].dFireShellSize
          add xdi, xax                                  ;Move to next FireShell
          dec ebx
        .until ZERO?
        dec dMotion
      .until ZERO?

      .ifBitSet [xsi].dMode, mask FWK_EMode
        .ifBitSet [xsi].dMode, mask FWK_CMode           ;Switch pre/post blur according to -
          OCall xsi.Blur                                ;current chemical in fire
        .endif
        OCall xsi.Flash, [xsi].LightPosition.x, [xsi].LightPosition.y, [xsi].dFlashIntensity
        mov xdi, xax                                    ;xdi -> Pixelfield to display
        invoke SetDIBitsToDevice, [xsi].hDC, [xsi].OutputRect.left, [xsi].OutputRect.top, \
                                  [xsi].OutputRect.right, [xsi].OutputRect.bottom, \
                                  0, 0, 0, [xsi].dHeight, \
                                  xdi, addr [xsi].BmpInfo, DIB_RGB_COLORS
        .ifBitClr [xsi].dMode, mask FWK_CMode
          OCall xsi.Blur
        .endif
      .else
        invoke SetDIBitsToDevice, [xsi].hDC, [xsi].OutputRect.left, [xsi].OutputRect.top, \
                                  [xsi].OutputRect.right, [xsi].OutputRect.bottom, \
                                  0, 0, 0, [xsi].dHeight, \
                                  [xsi].pPixelfield1, addr [xsi].BmpInfo, DIB_RGB_COLORS
        mov eax, [xsi].dWidth
        lea eax, [eax + eax*2]                          ;24 bit pixels => 3 bytes each
        imul eax, [xsi].dHeight
        invoke MemZero, [xsi].pPixelfield1, eax
      .endif

      inc [xsi].dFrameCount                             ;Count the frames => Caption info

      fild [xsi].dFlashIntensity
      fmul [xsi].r4FlashFactor
      fistp [xsi].dFlashIntensity

      OCall [xsi].RenderWatch::StopWatch.Stop
      OCall [xsi].RenderWatch::StopWatch.GetTime
      mov ecx, 1000/FRAMERATE                           ;1000 / 60 = 16 ms
      sub ecx, eax
      .if SDWORD ptr ecx > 0
        invoke Sleep, ecx                               ;Exact thanks to timeBeginPeriod
;     .else
;       DbgWarning "CPU too slow for target frame rate"
      .endif
      OCall [xsi].RenderWatch::StopWatch.Reset
      OCall [xsi].RenderWatch::StopWatch.Start

    .until [xsi].dTerminate == TRUE
  .endif
  invoke timeEndPeriod, 1
  invoke ExitThread, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.Flash
; Purpose:    Perform a light flash on a specified position.
; Arguments:  Arg1: Light position x.
;             Arg2: Light position y.
;             Arg3: Luminosity.
; Return:     xax -> Pixelfield to display.
;             If the light has faded, nothing is computed and Pixelfield1 is returned.
;             Otherwise Pixelfield1 + light is written to Pixelfield2 and Pixelfield2 is returned.
; Note:       As in the SSE2 version, the light is computed for 2x2 pixel blocks. AVX2 and FMA3
;             compute 8 blocks (16 pixels, 48 bytes per scanline) per iteration: distance, sqrt
;             and curve in 8 floats, then vpshufb spreads each light byte over the 6 bytes of its
;             block. The last chunk of a scanline pair is moved back to end at the right edge, so
;             nothing is written beyond the scanline (dWidth >= 16 is required).
;             Only ymm0..ymm5 are used (xmm6..xmm15 are nonvolatile on WIN64).

Method Fireworks.Flash, uses xbx xdi xsi, dx1:DWORD, dy1:DWORD, dLum:DWORD
  local dMx:DWORD, dMy:DWORD, dStride:DWORD, dLastX:DWORD, dy2:DWORD, dRowOfs:DWORD
  local r4Lum2:REAL4, r4InvLum:REAL4, r4Dy2:REAL4

  SetObject xsi
  mov xdi, [xsi].pPixelfield1                           ;Default: display Pixelfield1 directly
  mov eax, dLum
  shr eax, 1                                            ;Flash: dynamic 2D lighting routine
  .if eax >= 2 && [xsi].dWidth >= 16                    ;does not uses any pre-computed data
    mov dLum, eax                                       ;Light radius
    cvtsi2ss xmm0, eax
    movss xmm1, r4Fwk_One
    divss xmm1, xmm0
    movss r4InvLum, xmm1                                ;1/Radius => mul instead of div
    imul eax, eax
    cvtsi2ss xmm0, eax
    movss r4Lum2, xmm0                                  ;Radius^2

    mov eax, [xsi].dWidth
    mov dMx, eax
    sub eax, 16
    mov dLastX, eax                                     ;Start of the last chunk of a scanline
    mov eax, [xsi].dWidth
    lea eax, [eax + eax*2]
    mov dStride, eax                                    ;Scanline byte count
    mov eax, [xsi].dHeight
    dec eax
    mov dMy, eax
    mov xdi, [xsi].pPixelfield2
    mov xsi, [xsi].pPixelfield1
    ReleaseObject

    vbroadcastss ymm4, r4Lum2                           ;ymm4 = Radius^2
    vbroadcastss ymm2, r4InvLum                         ;ymm2 = 1/Radius
    xor eax, eax
    mov dy2, eax
    mov dRowOfs, eax
    align ALIGN_CODE
    .repeat                                             ;2x2 instead of per pixel lighting
      mov eax, dy2
      sub eax, dy1
      imul eax, eax
      cvtsi2ss xmm5, eax
      movss r4Dy2, xmm5
      vbroadcastss ymm5, r4Dy2                          ;ymm5 = dy^2 (row invariant)
      xor ecx, ecx                                      ;ecx = x of the first block of the chunk
      .repeat
        .if SDWORD ptr ecx > dLastX
          mov ecx, dLastX                               ;Overlap instead of overrun
        .endif
        mov eax, ecx
        sub eax, dx1
        vmovd xmm0, eax
        vpbroadcastd ymm0, xmm0
        vpaddd ymm0, ymm0, YMMWORD ptr Fwk_BlockOfs     ;8 x (block x - light x)
        vcvtdq2ps ymm0, ymm0
        vfmadd213ps ymm0, ymm0, ymm5                    ;Distance^2 = dx*dx + dy^2
        vcmpleps ymm1, ymm0, ymm4                       ;Inside the light radius?
        vsqrtps ymm0, ymm0                              ;This code is -nonlinear-
        vfnmadd213ps ymm0, ymm2, YMMWORD ptr r4Fwk_One8 ;1 - Distance/Radius
        vmulps ymm0, ymm0, ymm0                         ;Curve
        vmulps ymm0, ymm0, ymm0                         ;Curve more
        vmulps ymm0, ymm0, YMMWORD ptr r4Fwk_255x8
        vandps ymm0, ymm0, ymm1                         ;0 outside the radius
        vcvtps2dq ymm0, ymm0
        vextracti128 xmm1, ymm0, 1
        vpackusdw xmm0, xmm0, xmm1
        vpackuswb xmm0, xmm0, xmm0                      ;xmm0 = 8 light bytes

        lea eax, [ecx + ecx*2]
        add eax, dRowOfs                                ;xax = offset in upper row
        mov edx, eax
        add edx, dStride                                ;xdx = offset in lower row

        vpshufb xmm1, xmm0, XMMWORD ptr Fwk_Spread0     ;Simply add with saturation
        vpaddusb xmm3, xmm1, XMMWORD ptr [xsi + xax]
        vmovdqu XMMWORD ptr [xdi + xax], xmm3
        vpaddusb xmm3, xmm1, XMMWORD ptr [xsi + xdx]
        vmovdqu XMMWORD ptr [xdi + xdx], xmm3
        vpshufb xmm1, xmm0, XMMWORD ptr Fwk_Spread1
        vpaddusb xmm3, xmm1, XMMWORD ptr [xsi + xax + 16]
        vmovdqu XMMWORD ptr [xdi + xax + 16], xmm3
        vpaddusb xmm3, xmm1, XMMWORD ptr [xsi + xdx + 16]
        vmovdqu XMMWORD ptr [xdi + xdx + 16], xmm3
        vpshufb xmm1, xmm0, XMMWORD ptr Fwk_Spread2
        vpaddusb xmm3, xmm1, XMMWORD ptr [xsi + xax + 32]
        vmovdqu XMMWORD ptr [xdi + xax + 32], xmm3
        vpaddusb xmm3, xmm1, XMMWORD ptr [xsi + xdx + 32]
        vmovdqu XMMWORD ptr [xdi + xdx + 32], xmm3

        add ecx, 16                                     ;Next 8 blocks
      .until ecx >= dMx
      mov eax, dStride
      shl eax, 1
      add dRowOfs, eax                                  ;Next 2 scanlines
      mov eax, dy2
      add eax, 2
      mov dy2, eax
    .until eax > dMy
    vzeroupper                                          ;Avoid AVX-SSE transition penalties
  .endif
  mov xax, xdi
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.Launch
; Purpose:    Request the explosion of the shell with the shortest remaining life at a position.
;             FireThread executes it before the next frame.
; Arguments:  Arg1: X position in the Pixelfield.
;             Arg2: Y position in the Pixelfield.
; Return:     Nothing.

Method Fireworks.Launch,, dx1:DWORD, dy1:DWORD
  SetObject xcx
  m2m [xcx].LaunchPosition.x, dx1, eax
  m2m [xcx].LaunchPosition.y, dy1, eax
  mov [xcx].dLaunchPending, TRUE                        ;Stored last (x86 keeps the store order)
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Fireworks.Init
; Purpose:    Initialize the Fireworks object.
; Arguments:  Arg1: -> Owner object.
;             Arg2: Output window HANDLE.
;             Arg3: -> Output RECT.
; Return:     Nothing.

Method Fireworks.Init, uses xsi, pOwner:POINTER, hOutputWnd:HWND, pOutputRect:PRECT
  local dThreadID:DWORD, dConst:DWORD, dBitmapByteCount:DWORD, dScanLineByteCount:DWORD
                                                        ;FPU setup is done in FireThread

  SetObject xsi
  ACall xsi.Init, pOwner
  mov [xsi].dTerminate, FALSE                           ;Done sets it
  mov dRandomSeed, $32($invoke(GetTickCount))
  m2m [xsi].hOutputWnd, hOutputWnd, xax
  mov [xsi].hDC, $invoke(GetDC, xax)

  mov xdx, pOutputRect
  m2m [xsi].OutputRect.left, [xdx].RECT.left, ecx
  m2m [xsi].OutputRect.top, [xdx].RECT.top, eax

  mov ecx, [xdx].RECT.right
  sub ecx, [xdx].RECT.left
  mov [xsi].OutputRect.right, ecx
  add ecx, 3
  and ecx, 0FFFFFFFCh
  mov [xsi].dWidth, ecx                                 ;Multiple of 4
  mov [xsi].BmpInfo.BITMAPINFO.bmiHeader.biWidth, ecx

  mov eax, [xdx].RECT.bottom
  sub eax, [xdx].RECT.top
  mov [xsi].OutputRect.bottom, eax
  mov [xsi].dHeight, eax
  mov [xsi].BmpInfo.BITMAPINFO.bmiHeader.biHeight, eax
  neg [xsi].BmpInfo.BITMAPINFO.bmiHeader.biHeight       ;Top Down scanline arrangement

  shl ecx, $Log2(sizeof(DWORD))                         ;Adjust to DWORD size
  add eax, 2                                            ;Extra top and bottom lines for Blur algo
  mul ecx
  mov dBitmapByteCount, eax
  mov dScanLineByteCount, ecx
  shl eax, 1                                            ;Allocate 2 pixel fields

  mov [xsi].pPixelMemBlock, $MemAlloc(eax, MEM_INIT_ZERO) ;Get memory for the Pixelfields
  .if eax == NULL
    OCall xsi.ErrorReport, NULL, FWK_OUTOFMEMORY
  .else
    mov edx, dScanLineByteCount
    add xax, xdx                                        ;Move to first scanline
    mov [xsi].pPixelfield1, xax
    mov edx, dBitmapByteCount
    add xax, xdx                                        ;Move to second field
    mov [xsi].pPixelfield2, xax

    mov eax, [xsi].dFireShellSparks
    imul eax, sizeof(Spark)
    add eax, sizeof FireShellHeader
    mov [xsi].dFireShellSize, eax
    imul [xsi].dFireShellCount                          ;Array size = dFireShellCount*dFireShellSize
    mov [xsi].pFireShellsMemory, $MemAlloc(eax, MEM_INIT_ZERO)
    .if eax == NULL
      OCall xsi.ErrorReport, NULL, FWK_OUTOFMEMORY
    .else
      OCall [xsi].RenderWatch::StopWatch.Init, xsi
      mov dConst, 1000
      fild dConst
      fstp [xsi].RenderWatch.r8Resolution
      mov [xsi].hFireThread, $invoke(CreateThread, 0, 4096, $MethodAddr(xsi::Fireworks.FireThread), xsi, 0, addr dThreadID)
    .endif
  .endif
MethodEnd

endif