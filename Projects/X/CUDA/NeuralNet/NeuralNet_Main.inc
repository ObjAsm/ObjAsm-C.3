; ==================================================================================================
; Title:      NeuralNet_Main.inc
; Author:     G. Friedrich
; Version:    See NeuralNet.asm
; Purpose:    ObjAsm CUDA neural network demo.
; Notes:      - A 2-32-32-1 perceptron learns to separate two classes of points in the plane.
;               Training (full batch, Adam) and the decision map run on the GPU, see
;               Common\Kernels\NeuralNet.cu.
;             - The training runs in OnIdle, at most one frame every FRAME_MS. Keys 1 to 4 set
;               the steps per frame to 1, 4, 16 or 64, so the learning can be watched or sped up.
; ==================================================================================================


CLSSTYLE          equ   CS_BYTEALIGNWINDOW or CS_BYTEALIGNCLIENT
APPSTYLE          equ   WS_OVERLAPPEDWINDOW
APPEXSTYLE        equ   WS_EX_APPWINDOW

HIDDEN            equ   32                              ;Must match H in NeuralNet.cu
NUM_PARAMS        equ   2*HIDDEN + HIDDEN + HIDDEN*HIDDEN + HIDDEN + HIDDEN + 1
SAMPLES           equ   1024                            ;Multiple of 256
FRAME_MS          equ   16                              ;About 60 frames per second
MAX_EPOCHS        equ   30000
DATA_SETS         equ   3
BLOCK_SIZE        equ   16

CStr szNeuralNetClass, "OAC_CudaNeuralNet"

.const
d511              DWORD   511
r8ViewHeight      REAL8   2.5                           ;World units shown vertically

.data
dRandState        DWORD   20261205

; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    SDI application that trains a small network and shows its decision map.

Object Application,, SdiApp
  RedefineMethod    Done
  RedefineMethod    Init
  RedefineMethod    OnIdle,         XWORD
  RedefineMethod    OnSize,         WPARAM, LPARAM
  StaticMethod      Startup
  VirtualMethod     MakeData
  VirtualMethod     Render
  VirtualMethod     Reset
  VirtualMethod     Train,          DWORD               ;Number of steps

  VirtualEvent      OnEraseBkgnd,   WM_ERASEBKGND
  VirtualEvent      OnKeyDown,      WM_KEYDOWN
  VirtualEvent      OnPaint,        WM_PAINT

  Embed   Cuda,     CudaContext

  DefineVariable    Dib,            CUDA_DIB,   {}      ;Decision map with points, client size
  DefineVariable    DevParams,      DEVPTR,     0
  DefineVariable    DevGrads,       DEVPTR,     0       ;NUM_PARAMS + loss + accuracy
  DefineVariable    DevM,           DEVPTR,     0       ;Adam moments
  DefineVariable    DevV,           DEVPTR,     0
  DefineVariable    DevData,        DEVPTR,     0       ;SAMPLES * (x, y, label)
  DefineVariable    DevStats,       DEVPTR,     0       ;Loss, accuracy
  DefineVariable    DevImage,       DEVPTR,     0
  DefineVariable    dDevPixels,     DWORD,      0
  DefineVariable    hFuncTrain,     CUfunction, 0
  DefineVariable    hFuncAdam,      CUfunction, 0
  DefineVariable    hFuncRender,    CUfunction, 0
  DefineVariable    dDataSet,       DWORD,      0       ;0 = spirals, 1 = circles, 2 = checker board
  DefineVariable    dEpoch,         DWORD,      0
  DefineVariable    dSpeed,         DWORD,      1       ;1 ... 4, 1 shows the learning best
  DefineVariable    dLastFrame,     DWORD,      0       ;GetTickCount of the last frame
  DefineVariable    r4Rate,         REAL4,      0.01    ;Learning rate
  DefineVariable    r8B1t,          REAL8,      1.0     ;beta1^t
  DefineVariable    r8B2t,          REAL8,      1.0     ;beta2^t
  DefineVariable    r4Loss,         REAL4,      0.0     ;Stats of the last step
  DefineVariable    r4Accuracy,     REAL4,      0.0
  DefineVariable    r4EpochMs,      REAL4,      0.0
  DefineVariable    bRunning,       DWORD,      TRUE
  DefineVariable    bCudaFailed,    DWORD,      FALSE
  DefineVariable    r4Data,         REAL4,      3*SAMPLES dup(0.0)
  DefineVariable    r4Params,       REAL4,      NUM_PARAMS dup(0.0)
  DefineVariable    cError,         CHR,        512 dup(0)
ObjectEnd


.code
; ==================================================================================================
;    Helpers
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Procedure:  RandU
; Purpose:    Pseudo random number in [0, 1).
; Arguments:  None.
; Return:     st(0) = Number (pushed onto the FPU stack).

RandU proc
  local dBits:DWORD

  mov eax, dRandState
  imul eax, eax, 1664525                                ;Linear congruential generator
  add eax, 1013904223
  mov dRandState, eax
  shr eax, 9
  or eax, 3F800000h                                     ;[1, 2)
  mov dBits, eax
  fld REAL4 ptr dBits
  fld1
  fsubp st(1), st(0)
  ret
RandU endp

; --------------------------------------------------------------------------------------------------
; Procedure:  AddNoise
; Purpose:    Add uniform noise in [-0.03, 0.03) to st(0).
; Arguments:  st(0) = Value.
; Return:     st(0) = Value + noise.

AddNoise proc
  invoke RandU
  fsub $CReal8(0.5)
  fmul $CReal8(0.06)
  faddp st(1), st(0)
  ret
AddNoise endp

; --------------------------------------------------------------------------------------------------
; Procedure:  PolarPoint
; Purpose:    Store a sample at a random angle.
; Arguments:  Arg1: -> Sample (x, y, label).
;             Arg2: Radius.
;             Arg3: Label bits (0 or 1.0).
; Return:     Nothing.

PolarPoint proc pSample:POINTER, r8Radius:REAL8, dLabel:DWORD
  invoke RandU
  fldpi
  fadd st(0), st(0)
  fmulp st(1), st(0)                                    ;Angle
  fsincos                                               ;cos  sin
  mov xax, pSample
  fmul r8Radius
  fstp REAL4 ptr [xax]
  fmul r8Radius
  fstp REAL4 ptr [xax + 4]
  m2m DWORD ptr [xax + 8], dLabel, ecx
  ret
PolarPoint endp


; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  for DevBuffer, <DevParams, DevGrads, DevM, DevV, DevData, DevStats, DevImage>
    OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevBuffer
  endm
  OCall [xsi].Cuda::CudaContext.Done
  invoke DibDestroy, addr [xsi].Dib
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Load the kernels, allocate the buffers, create the window and start training.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xsi
  local Rct:RECT

  SetObject xsi
  ACall xsi.Init
  OCall [xsi].Cuda::CudaContext.Init, xsi, 0
  OCall [xsi].Cuda::CudaContext.LoadModule, $OfsCStr("NEURALNET")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncTrain, $OfsCStrA("train_step")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncAdam, $OfsCStrA("adam_update")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncRender, $OfsCStrA("render_map")
  OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevParams, NUM_PARAMS*sizeof(REAL4)
  OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevGrads, (NUM_PARAMS + 2)*sizeof(REAL4)
  OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevM, NUM_PARAMS*sizeof(REAL4)
  OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevV, NUM_PARAMS*sizeof(REAL4)
  OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevData, 3*SAMPLES*sizeof(REAL4)
  OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevStats, 2*sizeof(REAL4)
  .if eax != CUDA_SUCCESS
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
  .else
    OCall xsi.MakeData
    OCall xsi.Reset
  .endif

  mov Rct.left, 0
  mov Rct.top, 0
  mov Rct.right, 900
  mov Rct.bottom, 720
  invoke AdjustWindowRectEx, addr Rct, APPSTYLE, FALSE, APPEXSTYLE
  mov eax, Rct.right
  sub eax, Rct.left
  mov Rct.right, eax
  mov eax, Rct.bottom
  sub eax, Rct.top
  mov Rct.bottom, eax
  invoke CreateWindowEx, APPEXSTYLE, offset szNeuralNetClass, offset szAppTitle, APPSTYLE, \
                         CW_USEDEFAULT, CW_USEDEFAULT, Rct.right, Rct.bottom, \
                         NULL, NULL, hInstance, pSelf
  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL
  invoke UpdateWindow, [xsi].hWnd
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.MakeData
; Purpose:    Create the samples of the current data set and copy them to the device.
; Arguments:  None.
; Return:     Nothing.

Method Application.MakeData, uses xbx xdi xsi
  local dIndex:DWORD, r8Radius:REAL8, r8Cos:REAL8, r8Sin:REAL8, r4Tmp:REAL4

  SetObject xsi
  lea xdi, [xsi].r4Data
  xor ebx, ebx
  .if [xsi].dDataSet == 0
    ;Two interleaved spirals with 1.75 turns
    .repeat
      mov dIndex, ebx
      fild dIndex
      fidiv d511                                        ;t = 0 ... 1
      fld st(0)
      fmul $CReal8(0.95)
      fadd $CReal8(0.05)
      fstp r8Radius
      fmul $CReal8(10.995574287564276)                  ;Angle = 3.5 pi t
      fsincos
      fmul r8Radius
      fstp r8Cos
      fmul r8Radius
      fstp r8Sin
      fld r8Cos
      invoke AddNoise
      fstp REAL4 ptr [xdi]
      fld r8Sin
      invoke AddNoise
      fstp REAL4 ptr [xdi + 4]
      mov DWORD ptr [xdi + 8], 0                        ;Class 0
      fld r8Cos
      fchs
      invoke AddNoise
      fstp REAL4 ptr [xdi + 12]
      fld r8Sin
      fchs
      invoke AddNoise
      fstp REAL4 ptr [xdi + 16]
      mov DWORD ptr [xdi + 20], 3F800000h               ;Class 1
      add xdi, 24
      inc ebx
    .until ebx >= SAMPLES/2

  .elseif [xsi].dDataSet == 1
    ;A disc inside a ring
    .repeat
      invoke RandU
      fmul $CReal8(0.45)
      fstp r8Radius
      invoke PolarPoint, xdi, r8Radius, 0
      invoke RandU
      fmul $CReal8(0.35)
      fadd $CReal8(0.65)
      fstp r8Radius
      lea xax, [xdi + 12]
      invoke PolarPoint, xax, r8Radius, 3F800000h
      add xdi, 24
      inc ebx
    .until ebx >= SAMPLES/2

  .else
    ;4 x 4 checker board in [-1, 1)
    .repeat
      invoke RandU
      fadd st(0), st(0)
      fld1
      fsubp st(1), st(0)
      fst REAL4 ptr [xdi]
      fld1
      faddp st(1), st(0)
      fadd st(0), st(0)                                 ;0 ... 4
      fstp r4Tmp
      cvttss2si ecx, r4Tmp
      invoke RandU
      fadd st(0), st(0)
      fld1
      fsubp st(1), st(0)
      fst REAL4 ptr [xdi + 4]
      fld1
      faddp st(1), st(0)
      fadd st(0), st(0)
      fstp r4Tmp
      cvttss2si eax, r4Tmp
      add eax, ecx
      and eax, 1
      neg eax
      and eax, 3F800000h                                ;Label 0 or 1.0
      mov DWORD ptr [xdi + 8], eax
      add xdi, 12
      inc ebx
    .until ebx >= SAMPLES
  .endif
  OCall [xsi].Cuda::CudaContext.CopyToDevice, addr [xsi].DevData, addr [xsi].r4Data, \
                                              3*SAMPLES*sizeof(REAL4)
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnEraseBkgnd
; Purpose:    Avoid flicker: OnPaint covers the whole client area.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = TRUE.

Method Application.OnEraseBkgnd,, wParam:WPARAM, lParam:LPARAM
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnIdle
; Purpose:    Train some steps and show the result.
; Arguments:  Arg1: Number of OnIdle calls since the last message.
; Return:     eax = Non zero to be called again.

Method Application.OnIdle, uses xsi, xCount:XWORD
  SetObject xsi
  .if [xsi].bRunning != FALSE && [xsi].bCudaFailed == FALSE && [xsi].Dib.hDC != 0
    invoke GetTickCount
    mov ecx, eax
    sub ecx, [xsi].dLastFrame
    .if ecx < FRAME_MS
      invoke Sleep, 1                                   ;Too early for the next frame
      mov eax, TRUE
      ExitMethod
    .endif
    mov [xsi].dLastFrame, eax
    mov ecx, [xsi].dSpeed                               ;Steps = 4^(speed - 1)
    dec ecx
    add ecx, ecx
    mov eax, 1
    shl eax, cl
    OCall xsi.Train, eax
    .if [xsi].dEpoch >= MAX_EPOCHS
      mov [xsi].bRunning, FALSE
    .endif
    OCall xsi.Render
    mov eax, [xsi].bRunning
  .else
    xor eax, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnKeyDown
; Purpose:    Space = pause / run, 1 ... 4 = speed, R = new weights, D = next data set,
;             + / - = learning rate, Esc = exit.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax == VK_SPACE
    xor [xsi].bRunning, TRUE
    .if [xsi].dEpoch >= MAX_EPOCHS
      mov [xsi].bRunning, FALSE
    .endif
  .elseif eax >= '1' && eax <= '4'
    sub eax, '0'
    mov [xsi].dSpeed, eax
  .elseif eax == 'R'
    OCall xsi.Reset
    mov [xsi].bRunning, TRUE
  .elseif eax == 'D'
    inc [xsi].dDataSet
    .if [xsi].dDataSet >= DATA_SETS
      mov [xsi].dDataSet, 0
    .endif
    OCall xsi.MakeData
    OCall xsi.Reset
    mov [xsi].bRunning, TRUE
  .elseif eax == VK_ADD || eax == VK_OEM_PLUS
    fld [xsi].r4Rate
    fadd st(0), st(0)
    fcom $CReal8(0.1)
    fnstsw ax
    sahf
    .if CARRY?                                          ;Below 0.1
      fstp [xsi].r4Rate
    .else
      fUnload
    .endif
  .elseif eax == VK_SUBTRACT || eax == VK_OEM_MINUS
    fld [xsi].r4Rate
    fmul $CReal8(0.5)
    fcom $CReal8(0.0004)
    fnstsw ax
    sahf
    .if !CARRY?                                         ;Not below 0.0004
      fstp [xsi].r4Rate
    .else
      fUnload
    .endif
  .elseif eax == VK_ESCAPE
    invoke SendMessage, [xsi].hWnd, WM_CLOSE, 0, 0
    xor eax, eax
    ExitMethod
  .else
    xor eax, eax
    ExitMethod
  .endif
  OCall xsi.Render
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnPaint
; Purpose:    Copy the back buffer to the window.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method Application.OnPaint, uses xsi, wParam:WPARAM, lParam:LPARAM
  local PS:PAINTSTRUCT, hDC:HDC

  SetObject xsi
  mov hDC, $invoke(BeginPaint, [xsi].hWnd, addr PS)
  .if [xsi].Dib.hDC != 0
    invoke BitBlt, hDC, 0, 0, [xsi].Dib.dWidth, [xsi].Dib.dHeight, [xsi].Dib.hDC, 0, 0, SRCCOPY
  .endif
  invoke EndPaint, [xsi].hWnd, addr PS
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnSize
; Purpose:    Resize the back buffer and the device image and draw again.
; Arguments:  Arg1: Resize type.
;             Arg2: New client width (low word) and height (high word).
; Return:     eax = Zero.

Method Application.OnSize, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  ACall xsi.OnSize, wParam, lParam
  mov xax, lParam
  movzx ebx, ax
  shr eax, 16
  mov edi, eax
  .if ebx != 0 && edi != 0
    invoke DibCreate, addr [xsi].Dib, ebx, edi
    mov eax, ebx
    mul edi
    .if eax > [xsi].dDevPixels && [xsi].bCudaFailed == FALSE
      mov [xsi].dDevPixels, eax
      OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevImage
      mov eax, [xsi].dDevPixels
      shl eax, 2
      OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevImage, xax
    .endif
    OCall xsi.Render
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Render
; Purpose:    Compute the decision map on the GPU, draw the samples and the texts over it.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local Params[5]:POINTER, dWidth:DWORD, dHeight:DWORD, dGridX:DWORD, dGridY:DWORD
  local r4Scale:REAL4, r8Tmp:REAL8, hDC:HDC, Rct:RECT, hBrush0:HBRUSH, hBrush1:HBRUSH
  local hOldBrush:HBRUSH, dPosX:DWORD, dPosY:DWORD, dRight:DWORD, dBottom:DWORD
  local pNum1:PSTRING, pNum2:PSTRING, pNum3:PSTRING, pNum4:PSTRING, pName:PSTRING
  local cText[256]:CHR

  SetObject xsi
  .if [xsi].Dib.hDC == 0
    ExitMethod
  .endif
  m2m hDC, [xsi].Dib.hDC, xax
  m2m dWidth, [xsi].Dib.dWidth, eax
  m2m dHeight, [xsi].Dib.dHeight, ecx

  .if [xsi].bCudaFailed == FALSE
    ;render_map(params, out, w, h, scale)
    fld r8ViewHeight
    fidiv dHeight
    fstp r4Scale
    mov eax, dWidth
    add eax, BLOCK_SIZE - 1
    shr eax, 4
    mov dGridX, eax
    mov eax, dHeight
    add eax, BLOCK_SIZE - 1
    shr eax, 4
    mov dGridY, eax
    lea xax, [xsi].DevParams
    mov Params[0*sizeof(POINTER)], xax
    lea xax, [xsi].DevImage
    mov Params[1*sizeof(POINTER)], xax
    lea xax, dWidth
    mov Params[2*sizeof(POINTER)], xax
    lea xax, dHeight
    mov Params[3*sizeof(POINTER)], xax
    lea xax, r4Scale
    mov Params[4*sizeof(POINTER)], xax
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncRender, dGridX, dGridY, \
                                          BLOCK_SIZE, BLOCK_SIZE, addr Params
    mov eax, dWidth
    mul dHeight
    shl eax, 2
    OCall [xsi].Cuda::CudaContext.CopyToHost, [xsi].Dib.pBits, addr [xsi].DevImage, xax
    .if eax != CUDA_SUCCESS
      mov [xsi].bCudaFailed, TRUE
      OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
    .endif
  .endif

  .if [xsi].bCudaFailed != FALSE
    mov Rct.left, 0
    mov Rct.top, 0
    m2m Rct.right, dWidth, eax
    m2m Rct.bottom, dHeight, eax
    invoke FillRect, hDC, addr Rct, $invoke(GetStockObject, BLACK_BRUSH)
    invoke SetBkMode, hDC, TRANSPARENT
    invoke SetTextColor, hDC, $RGB(255,96,96)
    invoke DrawText, hDC, addr [xsi].cError, -1, addr Rct, DT_CENTER or DT_VCENTER or DT_WORDBREAK
    invoke InvalidateRect, [xsi].hWnd, NULL, FALSE
    ExitMethod
  .endif

  ;Samples: screen = center + world * height / r8ViewHeight
  invoke GdiFlush
  mov hBrush0, $invoke(CreateSolidBrush, $RGB(230,110,20))
  mov hBrush1, $invoke(CreateSolidBrush, $RGB(30,90,220))
  invoke SelectObject, hDC, $invoke(GetStockObject, BLACK_PEN)
  invoke SelectObject, hDC, hBrush0
  mov hOldBrush, xax
  lea xdi, [xsi].r4Data
  xor ebx, ebx
  .repeat
    mov xax, hBrush0
    .if DWORD ptr [xdi + 8] != 0
      mov xax, hBrush1
    .endif
    invoke SelectObject, hDC, xax
    fld REAL4 ptr [xdi]
    fimul dHeight
    fdiv r8ViewHeight
    fistp dPosX
    mov eax, dWidth
    shr eax, 1
    add dPosX, eax
    fld REAL4 ptr [xdi + 4]
    fimul dHeight
    fdiv r8ViewHeight
    fistp dPosY
    mov eax, dHeight
    shr eax, 1
    sub eax, dPosY
    mov dPosY, eax
    mov eax, dPosX
    add eax, 4
    mov dRight, eax
    mov eax, dPosY
    add eax, 4
    mov dBottom, eax
    sub dPosX, 3
    sub dPosY, 3
    invoke Ellipse, hDC, dPosX, dPosY, dRight, dBottom
    add xdi, 3*sizeof(REAL4)
    inc ebx
  .until ebx >= SAMPLES
  invoke SelectObject, hDC, hOldBrush
  invoke DeleteObject, hBrush0
  invoke DeleteObject, hBrush1

  ;Status line and help line on dark bars
  mov Rct.left, 0
  mov Rct.top, 0
  m2m Rct.right, dWidth, eax
  mov Rct.bottom, 24
  invoke FillRect, hDC, addr Rct, $invoke(GetStockObject, BLACK_BRUSH)
  m2m Rct.bottom, dHeight, eax
  sub eax, 22
  mov Rct.top, eax
  invoke FillRect, hDC, addr Rct, $invoke(GetStockObject, BLACK_BRUSH)
  invoke SetBkMode, hDC, TRANSPARENT
  invoke SelectObject, hDC, $invoke(GetStockObject, DEFAULT_GUI_FONT)
  invoke SetTextColor, hDC, $RGB(230,230,230)

  fld [xsi].r4Loss
  fstp r8Tmp
  invoke CudaNum, r8Tmp, 4
  mov pNum1, xax
  fld [xsi].r4Accuracy
  fmul $CReal8(100.0)
  fstp r8Tmp
  invoke CudaNum, r8Tmp, 1
  mov pNum2, xax
  fld [xsi].r4EpochMs
  fstp r8Tmp
  invoke CudaNum, r8Tmp, 3
  mov pNum3, xax
  fld [xsi].r4Rate
  fstp r8Tmp
  invoke CudaNum, r8Tmp, 4
  mov pNum4, xax
  mov xax, $OfsCStr("running")
  .if [xsi].bRunning == FALSE
    mov xax, $OfsCStr("paused")
  .endif
  mov pName, xax
  invoke wsprintf, addr cText, \
         $OfsCStr("Epoch %u (%s)    loss %s    accuracy %s %%    %s ms per epoch on the GPU    ", \
                  "learning rate %s    network 2-32-32-1, 1185 weights, 1024 samples"), \
         [xsi].dEpoch, pName, pNum1, pNum2, pNum3, pNum4
  invoke TextOut, hDC, 10, 5, addr cText, $32($invoke(StrLength, addr cText))

  mov xax, $OfsCStr("spirals")
  .if [xsi].dDataSet == 1
    mov xax, $OfsCStr("circles")
  .elseif [xsi].dDataSet == 2
    mov xax, $OfsCStr("checker board")
  .endif
  mov pName, xax
  mov ecx, [xsi].dSpeed
  dec ecx
  add ecx, ecx
  mov eax, 1
  shl eax, cl
  mov dPosX, eax                                        ;Steps per frame
  invoke wsprintf, addr cText, $OfsCStr("Space: pause / run    1-4: speed (steps per frame: %u)    ", \
                                        "R: new weights    D: next data set (%s)    ", \
                                        "+/-: learning rate    Esc: exit"), \
                   dPosX, pName
  mov eax, dHeight
  sub eax, 18
  mov dPosY, eax
  invoke TextOut, hDC, 10, dPosY, addr cText, $32($invoke(StrLength, addr cText))
  invoke GdiFlush
  invoke InvalidateRect, [xsi].hWnd, NULL, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Reset
; Purpose:    New random weights (uniform, scaled per layer) and a fresh Adam state.
; Arguments:  None.
; Return:     Nothing.

Method Application.Reset, uses xbx xdi xsi
  SetObject xsi
  lea xdi, [xsi].r4Params
  xor ebx, ebx
  .repeat
    ;Range per parameter group: W1 2.0, b1 1.0, W2 sqrt(6/64), b2 0, W3 sqrt(6/33), b3 0
    .if ebx < 2*HIDDEN
      invoke RandU
      fsub $CReal8(0.5)
      fmul $CReal8(4.0)
    .elseif ebx < 3*HIDDEN
      invoke RandU
      fsub $CReal8(0.5)
      fmul $CReal8(2.0)
    .elseif ebx < 3*HIDDEN + HIDDEN*HIDDEN
      invoke RandU
      fsub $CReal8(0.5)
      fmul $CReal8(0.6124)
    .elseif ebx < 4*HIDDEN + HIDDEN*HIDDEN
      fldz
    .elseif ebx < 5*HIDDEN + HIDDEN*HIDDEN
      invoke RandU
      fsub $CReal8(0.5)
      fmul $CReal8(0.8528)
    .else
      fldz
    .endif
    fstp REAL4 ptr [xdi + sizeof(REAL4)*xbx]
    inc ebx
  .until ebx >= NUM_PARAMS
  OCall [xsi].Cuda::CudaContext.CopyToDevice, addr [xsi].DevParams, addr [xsi].r4Params, \
                                              NUM_PARAMS*sizeof(REAL4)
  OCall [xsi].Cuda::CudaContext.Fill32, addr [xsi].DevM, 0, NUM_PARAMS
  OCall [xsi].Cuda::CudaContext.Fill32, addr [xsi].DevV, 0, NUM_PARAMS
  OCall [xsi].Cuda::CudaContext.Fill32, addr [xsi].DevGrads, 0, NUM_PARAMS + 2
  mov [xsi].dEpoch, 0
  fld1
  fst [xsi].r8B1t
  fstp [xsi].r8B2t
  mov DWORD ptr [xsi].r4Loss, 0
  mov DWORD ptr [xsi].r4Accuracy, 0
  .if eax != CUDA_SUCCESS
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Startup
; Purpose:    Register the window class.
; Arguments:  None.
; Return:     Nothing.

Method Application.Startup
  local WC:WNDCLASSEX

  mov WC.cbSize, sizeof(WNDCLASSEX)
  mov WC.style, CLSSTYLE
  m2m WC.lpfnWndProc, $MethodAddr(Application.WndProc), xax
  m2z WC.cbClsExtra
  m2z WC.cbWndExtra
  m2m WC.hInstance, hInstance, xax
  m2z WC.hbrBackground
  m2z WC.lpszMenuName
  c2m WC.lpszClassName, offset szNeuralNetClass, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, $OfsCStr("ICON_APP"))
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm
  invoke RegisterClassEx, addr WC
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Train
; Purpose:    Run training steps on the GPU and read loss and accuracy of the last one.
; Arguments:  Arg1: Number of steps.
; Return:     Nothing.

Method Application.Train, uses xbx xsi, dSteps:DWORD
  local TrainParams[4]:POINTER, AdamParams[8]:POINTER, dCount:DWORD
  local r4B1t:REAL4, r4B2t:REAL4, r4Stats[2]:REAL4

  SetObject xsi
  ;train_step(params, grads, data, n)
  mov dCount, SAMPLES
  lea xax, [xsi].DevParams
  mov TrainParams[0*sizeof(POINTER)], xax
  lea xax, [xsi].DevGrads
  mov TrainParams[1*sizeof(POINTER)], xax
  lea xax, [xsi].DevData
  mov TrainParams[2*sizeof(POINTER)], xax
  lea xax, dCount
  mov TrainParams[3*sizeof(POINTER)], xax
  ;adam_update(params, grads, m, v, lr, b1t, b2t, stats)
  lea xax, [xsi].DevParams
  mov AdamParams[0*sizeof(POINTER)], xax
  lea xax, [xsi].DevGrads
  mov AdamParams[1*sizeof(POINTER)], xax
  lea xax, [xsi].DevM
  mov AdamParams[2*sizeof(POINTER)], xax
  lea xax, [xsi].DevV
  mov AdamParams[3*sizeof(POINTER)], xax
  lea xax, [xsi].r4Rate
  mov AdamParams[4*sizeof(POINTER)], xax
  lea xax, r4B1t
  mov AdamParams[5*sizeof(POINTER)], xax
  lea xax, r4B2t
  mov AdamParams[6*sizeof(POINTER)], xax
  lea xax, [xsi].DevStats
  mov AdamParams[7*sizeof(POINTER)], xax

  OCall [xsi].Cuda::CudaContext.TimerStart
  mov ebx, dSteps
  .repeat
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncTrain, SAMPLES/256, 1, 256, 1, \
                                          addr TrainParams
    fld [xsi].r8B1t
    fmul $CReal8(0.9)
    fst [xsi].r8B1t
    fstp r4B1t
    fld [xsi].r8B2t
    fmul $CReal8(0.999)
    fst [xsi].r8B2t
    fstp r4B2t
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncAdam, (NUM_PARAMS + 256)/256, 1, 256, 1, \
                                          addr AdamParams
    inc [xsi].dEpoch
    dec ebx
  .until ZERO?
  OCall [xsi].Cuda::CudaContext.TimerStop
  fld [xsi].Cuda.r4ElapsedMs
  fidiv dSteps
  fstp [xsi].r4EpochMs
  OCall [xsi].Cuda::CudaContext.CopyToHost, addr r4Stats, addr [xsi].DevStats, 2*sizeof(REAL4)
  .if eax == CUDA_SUCCESS
    m2m [xsi].r4Loss, r4Stats[0], eax
    m2m [xsi].r4Accuracy, r4Stats[4], eax
  .else
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
  .endif
MethodEnd
