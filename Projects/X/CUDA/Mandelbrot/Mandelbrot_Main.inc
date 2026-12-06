; ==================================================================================================
; Title:      Mandelbrot_Main.inc
; Author:     G. Friedrich
; Version:    See Mandelbrot.asm
; Purpose:    ObjAsm CUDA Mandelbrot demo.
; ==================================================================================================


CLSSTYLE        equ   CS_BYTEALIGNWINDOW or CS_BYTEALIGNCLIENT
APPSTYLE        equ   WS_OVERLAPPEDWINDOW
APPEXSTYLE      equ   WS_EX_APPWINDOW

STRIP_ROWS      equ   32                                ;Rows per kernel launch, see Mandelbrot.cu
BLOCK_SIZE      equ   16                                ;Threads per block side
ITER_MIN        equ   32
ITER_MAX_F32    equ   65536
ITER_MAX_F64    equ   16384                             ;FP64 is slow on consumer GPUs

CStr szMandelbrotClass, "OAC_CudaMandelbrot"

; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    SDI application that shows the Mandelbrot set computed by a CUDA kernel.

Object Application,, SdiApp
  RedefineMethod    Done
  RedefineMethod    Init
  RedefineMethod    OnSize,         WPARAM, LPARAM
  StaticMethod      Startup
  VirtualMethod     Render
  VirtualMethod     Reset
  VirtualMethod     ZoomAt,         DWORD, DWORD, REAL8 ;Client x, y, Factor

  VirtualEvent      OnEraseBkgnd,   WM_ERASEBKGND
  VirtualEvent      OnKeyDown,      WM_KEYDOWN
  VirtualEvent      OnLButtonDown,  WM_LBUTTONDOWN
  VirtualEvent      OnMouseWheel,   WM_MOUSEWHEEL
  VirtualEvent      OnPaint,        WM_PAINT
  VirtualEvent      OnRButtonDown,  WM_RBUTTONDOWN

  Embed   Cuda,     CudaContext

  DefineVariable    Dib,            CUDA_DIB,   {}
  DefineVariable    DevImage,       DEVPTR,     0       ;Pixels on the device
  DefineVariable    dDevPixels,     DWORD,      0       ;Allocated device pixels
  DefineVariable    hFuncF32,       CUfunction, 0
  DefineVariable    hFuncF64,       CUfunction, 0
  DefineVariable    r8CenterX,      REAL8,      0.0
  DefineVariable    r8CenterY,      REAL8,      0.0
  DefineVariable    r8Scale,        REAL8,      0.0     ;Complex units per pixel, 0 = not set
  DefineVariable    dMaxIter,       DWORD,      512
  DefineVariable    bDouble,        DWORD,      FALSE
  DefineVariable    bCudaFailed,    DWORD,      FALSE
  DefineVariable    cError,         CHR,        512 dup(0)
ObjectEnd


.code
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
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevImage
  OCall [xsi].Cuda::CudaContext.Done
  invoke DibDestroy, addr [xsi].Dib
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Load the kernels and create the main window.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xsi
  local Rct:RECT

  SetObject xsi
  ACall xsi.Init
  OCall xsi.Reset
  OCall [xsi].Cuda::CudaContext.Init, xsi, 0
  OCall [xsi].Cuda::CudaContext.LoadModule, $OfsCStr("MANDELBROT")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncF32, $OfsCStrA("mandel_f32")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncF64, $OfsCStrA("mandel_f64")
  .if eax != CUDA_SUCCESS
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
  .endif

  mov Rct.left, 0
  mov Rct.top, 0
  mov Rct.right, 1024
  mov Rct.bottom, 640
  invoke AdjustWindowRectEx, addr Rct, APPSTYLE, FALSE, APPEXSTYLE
  mov eax, Rct.right
  sub eax, Rct.left
  mov Rct.right, eax
  mov eax, Rct.bottom
  sub eax, Rct.top
  mov Rct.bottom, eax
  invoke CreateWindowEx, APPEXSTYLE, offset szMandelbrotClass, offset szAppTitle, APPSTYLE, \
                         CW_USEDEFAULT, CW_USEDEFAULT, Rct.right, Rct.bottom, \
                         NULL, NULL, hInstance, pSelf
  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL
  invoke UpdateWindow, [xsi].hWnd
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
; Method:     Application.OnKeyDown
; Purpose:    F = single / double precision, + / - = iterations, Home = start view.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax == 'F'
    xor [xsi].bDouble, TRUE
    .if [xsi].bDouble != FALSE && [xsi].dMaxIter > ITER_MAX_F64
      mov [xsi].dMaxIter, ITER_MAX_F64
    .endif
  .elseif eax == VK_ADD || eax == VK_OEM_PLUS
    mov ecx, ITER_MAX_F32
    .if [xsi].bDouble != FALSE
      mov ecx, ITER_MAX_F64
    .endif
    .if [xsi].dMaxIter < ecx
      shl [xsi].dMaxIter, 1
    .endif
  .elseif eax == VK_SUBTRACT || eax == VK_OEM_MINUS
    .if [xsi].dMaxIter > ITER_MIN
      shr [xsi].dMaxIter, 1
    .endif
  .elseif eax == VK_HOME
    OCall xsi.Reset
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
; Method:     Application.OnLButtonDown
; Purpose:    Zoom in by 2 at the mouse position.
; Arguments:  Arg1: First message parameter.
;             Arg2: Mouse position.
; Return:     eax = Zero.

Method Application.OnLButtonDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  local dPosX:DWORD, dPosY:DWORD

  SetObject xsi
  mov xax, lParam
  movzx ecx, ax
  mov dPosX, ecx
  shr eax, 16
  mov dPosY, eax
  OCall xsi.ZoomAt, dPosX, dPosY, $CReal8(0.5)
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnMouseWheel
; Purpose:    Zoom in or out keeping the point under the mouse in place.
; Arguments:  Arg1: Wheel delta in the high word.
;             Arg2: Mouse position in screen coordinates.
; Return:     eax = Zero.

Method Application.OnMouseWheel, uses xsi, wParam:WPARAM, lParam:LPARAM
  local Pt:POINT

  SetObject xsi
  mov xax, lParam
  movsx ecx, ax
  mov Pt.x, ecx
  sar eax, 16
  movsx eax, ax
  mov Pt.y, eax
  invoke ScreenToClient, [xsi].hWnd, addr Pt
  mov xax, wParam
  shr eax, 16
  .if SWORD ptr ax > 0
    OCall xsi.ZoomAt, Pt.x, Pt.y, $CReal8(0.8)
  .else
    OCall xsi.ZoomAt, Pt.x, Pt.y, $CReal8(1.25)
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnPaint
; Purpose:    Show the image, the help line and a CUDA error if there is one.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method Application.OnPaint, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local PS:PAINTSTRUCT, hDC:HDC, Rct:RECT

  SetObject xsi
  mov hDC, $invoke(BeginPaint, [xsi].hWnd, addr PS)
  invoke GetClientRect, [xsi].hWnd, addr Rct
  .if [xsi].Dib.hDC != 0
    invoke BitBlt, hDC, 0, 0, [xsi].Dib.dWidth, [xsi].Dib.dHeight, [xsi].Dib.hDC, 0, 0, SRCCOPY
  .else
    invoke FillRect, hDC, addr Rct, $invoke(GetStockObject, BLACK_BRUSH)
  .endif
  invoke SetBkMode, hDC, TRANSPARENT
  invoke SelectObject, hDC, $invoke(GetStockObject, DEFAULT_GUI_FONT)
  mov xbx, $OfsCStr("Left click: zoom in   Right click: zoom out   Wheel: zoom   ", \
                    "F: single/double precision   +/-: iterations   Home: start view")
  sub Rct.bottom, 4
  add Rct.left, 9
  add Rct.top, 1
  invoke SetTextColor, hDC, $RGB(0,0,0)
  invoke DrawText, hDC, xbx, -1, addr Rct, DT_LEFT or DT_BOTTOM or DT_SINGLELINE
  sub Rct.left, 1
  sub Rct.top, 1
  sub Rct.bottom, 1
  invoke SetTextColor, hDC, $RGB(255,255,255)
  invoke DrawText, hDC, xbx, -1, addr Rct, DT_LEFT or DT_BOTTOM or DT_SINGLELINE
  .if [xsi].bCudaFailed != FALSE
    invoke GetClientRect, [xsi].hWnd, addr Rct
    invoke SetTextColor, hDC, $RGB(255,96,96)
    invoke DrawText, hDC, addr [xsi].cError, -1, addr Rct, DT_CENTER or DT_VCENTER or DT_WORDBREAK
  .endif
  invoke EndPaint, [xsi].hWnd, addr PS
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnRButtonDown
; Purpose:    Zoom out by 2 at the mouse position.
; Arguments:  Arg1: First message parameter.
;             Arg2: Mouse position.
; Return:     eax = Zero.

Method Application.OnRButtonDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  local dPosX:DWORD, dPosY:DWORD

  SetObject xsi
  mov xax, lParam
  movzx ecx, ax
  mov dPosX, ecx
  shr eax, 16
  mov dPosY, eax
  OCall xsi.ZoomAt, dPosX, dPosY, $CReal8(2.0)
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnSize
; Purpose:    Resize the DIB and the device buffer and render again.
; Arguments:  Arg1: Resize type.
;             Arg2: New client width (low word) and height (high word).
; Return:     eax = Zero.

Method Application.OnSize, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  ACall xsi.OnSize, wParam, lParam
  mov xax, lParam
  movzx ebx, ax                                         ;Width
  shr eax, 16
  mov edi, eax                                          ;Height
  .if ebx != 0 && edi != 0
    mov eax, DWORD ptr [xsi].r8Scale
    or eax, DWORD ptr [xsi].r8Scale[4]
    .if eax == 0
      ;Start view: the range -1.3 ... 1.3 fits vertically
      fld $CReal8(2.6)
      mov [xsi].dDevPixels, edi                         ;Used as temporary DWORD
      fidiv [xsi].dDevPixels
      fstp [xsi].r8Scale
      mov [xsi].dDevPixels, 0
    .endif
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
; Purpose:    Compute the image on the GPU in strips, copy it into the DIB and show it.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local Params[8]:POINTER, dWidth:DWORD, dHeight:DWORD, dRow:DWORD, dGridX:DWORD
  local r8Tmp:REAL8, pNum1:PSTRING, pNum2:PSTRING, pPrec:PSTRING, cTitle[256]:CHR

  SetObject xsi
  .if [xsi].bCudaFailed != FALSE || [xsi].Dib.hDC == 0
    ExitMethod
  .endif
  m2m dWidth, [xsi].Dib.dWidth, eax
  m2m dHeight, [xsi].Dib.dHeight, ecx
  mov eax, dWidth
  add eax, BLOCK_SIZE - 1
  shr eax, 4
  mov dGridX, eax

  lea xax, [xsi].DevImage
  mov Params[0*sizeof(POINTER)], xax
  lea xax, dWidth
  mov Params[1*sizeof(POINTER)], xax
  lea xax, dHeight
  mov Params[2*sizeof(POINTER)], xax
  lea xax, [xsi].r8CenterX
  mov Params[3*sizeof(POINTER)], xax
  lea xax, [xsi].r8CenterY
  mov Params[4*sizeof(POINTER)], xax
  lea xax, [xsi].r8Scale
  mov Params[5*sizeof(POINTER)], xax
  lea xax, [xsi].dMaxIter
  mov Params[6*sizeof(POINTER)], xax
  lea xax, dRow
  mov Params[7*sizeof(POINTER)], xax

  mov xbx, [xsi].hFuncF32
  .if [xsi].bDouble != FALSE
    mov xbx, [xsi].hFuncF64
  .endif

  OCall [xsi].Cuda::CudaContext.TimerStart
  mov dRow, 0
  .repeat
    ;The launch copies the arguments, so dRow can change before the kernel runs
    OCall [xsi].Cuda::CudaContext.Launch, xbx, dGridX, STRIP_ROWS/BLOCK_SIZE, \
                                          BLOCK_SIZE, BLOCK_SIZE, addr Params
    .break .if eax != CUDA_SUCCESS
    add dRow, STRIP_ROWS
    mov eax, dRow
  .until eax >= dHeight
  OCall [xsi].Cuda::CudaContext.TimerStop
  mov eax, dWidth
  mul dHeight
  shl eax, 2
  OCall [xsi].Cuda::CudaContext.CopyToHost, [xsi].Dib.pBits, addr [xsi].DevImage, xax
  .if eax != CUDA_SUCCESS
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
  .else
    ;Title: precision, iterations, GPU time and magnification
    fld [xsi].Cuda.r4ElapsedMs
    fstp r8Tmp
    invoke CudaNum, r8Tmp, 2
    mov pNum1, xax
    fld $CReal8(2.6)
    fidiv dHeight
    fdiv [xsi].r8Scale
    fstp r8Tmp
    invoke CudaNum, r8Tmp, 0
    mov pNum2, xax
    mov xax, $OfsCStr("single")
    .if [xsi].bDouble != FALSE
      mov xax, $OfsCStr("double")
    .endif
    mov pPrec, xax
    invoke wsprintf, addr cTitle, \
           $OfsCStr("CUDA Mandelbrot  -  %s precision, %u iterations, %s ms on the GPU, zoom %s x"), \
           pPrec, [xsi].dMaxIter, pNum1, pNum2
    invoke SetWindowText, [xsi].hWnd, addr cTitle
  .endif
  invoke InvalidateRect, [xsi].hWnd, NULL, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Reset
; Purpose:    Start view.
; Arguments:  None.
; Return:     Nothing.

Method Application.Reset, uses xsi
  SetObject xsi
  fld $CReal8(-0.6)
  fstp [xsi].r8CenterX
  fldz
  fstp [xsi].r8CenterY
  .if [xsi].Dib.dHeight != 0
    fld $CReal8(2.6)
    fidiv [xsi].Dib.dHeight
  .else
    fldz
  .endif
  fstp [xsi].r8Scale
  mov [xsi].dMaxIter, 512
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
  c2m WC.lpszClassName, offset szMandelbrotClass, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, $OfsCStr("ICON_APP"))
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_CROSS)
  m2z WC.hIconSm
  invoke RegisterClassEx, addr WC
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ZoomAt
; Purpose:    Change the scale keeping the point under the mouse in place.
; Arguments:  Arg1: Client x.
;             Arg2: Client y.
;             Arg3: Scale factor (< 1 zooms in).
; Return:     Nothing.

Method Application.ZoomAt, uses xsi, dPosX:DWORD, dPosY:DWORD, r8Factor:REAL8
  SetObject xsi
  .if [xsi].Dib.dWidth == 0
    ExitMethod
  .endif
  ;Offset of the mouse from the image center in complex units: d = (p - size / 2) * scale
  ;New center = center + d * (1 - factor)
  fld1
  fsub r8Factor                                         ;1 - f
  fild dPosX
  fild [xsi].Dib.dWidth
  fmul $CReal8(0.5)
  fsubp st(1), st(0)
  fmul [xsi].r8Scale
  fmul st(0), st(1)
  fadd [xsi].r8CenterX
  fstp [xsi].r8CenterX
  fild [xsi].Dib.dHeight
  fmul $CReal8(0.5)
  fild dPosY
  fsubp st(1), st(0)                                    ;Imaginary axis points up
  fmul [xsi].r8Scale
  fmulp st(1), st(0)
  fadd [xsi].r8CenterY
  fstp [xsi].r8CenterY
  fld [xsi].r8Scale
  fmul r8Factor
  fstp [xsi].r8Scale
  OCall xsi.Render
MethodEnd
