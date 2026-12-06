; ==================================================================================================
; Title:      ImageFilter_Main.inc
; Author:     G. Friedrich
; Version:    See ImageFilter.asm
; Purpose:    ObjAsm CUDA image filter demo.
; ==================================================================================================


CLSSTYLE        equ   CS_BYTEALIGNWINDOW or CS_BYTEALIGNCLIENT or CS_HREDRAW or CS_VREDRAW
APPSTYLE        equ   WS_OVERLAPPEDWINDOW
APPEXSTYLE      equ   WS_EX_APPWINDOW or WS_EX_ACCEPTFILES

BLOCK_SIZE      equ   16                                ;Threads per block side
LEVEL_MIN       equ   1
LEVEL_MAX       equ   16
LEVEL_DEFAULT   equ   4
MAX_RADIUS      equ   3*LEVEL_MAX                       ;Gaussian blur radius = 3 * level
MAX_PIXELS      equ   64*1024*1024                      ;3 device buffers of 256 MB at most
HELP_HEIGHT     equ   22                                ;Height of the help bar
TEST_WIDTH      equ   1024
TEST_HEIGHT     equ   640

FLT_ORIGINAL    equ   0
FLT_BLUR        equ   1
FLT_SHARPEN     equ   2
FLT_EDGES       equ   3
FLT_EMBOSS      equ   4
FLT_GRAY        equ   5
FLT_INVERT      equ   6
FLT_SEPIA       equ   7
FLT_POSTERIZE   equ   8
FLT_PIXELATE    equ   9

;GDI+ BitmapData (commented out in GdiplusImaging.inc)
CUDA_BMPDATA struc
  dWidth        DWORD     ?
  dHeight       DWORD     ?
  sStride       SDWORD    ?
  dPixelFormat  DWORD     ?
  pScan0        POINTER   ?
  xReserved     XWORD     ?
CUDA_BMPDATA ends

;Copy a DEVPTR (QWORD) using eax
DevCopy macro Dst:req, Src:req
  mov eax, DWORD ptr Src
  mov DWORD ptr Dst, eax
  mov eax, DWORD ptr Src[4]
  mov DWORD ptr Dst[4], eax
endm

;Store the address of a kernel argument in the parameter array
SetParam macro Index:req, Arg:req
  lea xax, Arg
  mov Params[Index*sizeof(POINTER)], xax
endm

CStr szImageFilterClass, "OAC_CudaImageFilter"

.const
CStr szFlt0, "Original"
CStr szFlt1, "Gaussian blur"
CStr szFlt2, "Sharpen"
CStr szFlt3, "Edges (Sobel)"
CStr szFlt4, "Emboss"
CStr szFlt5, "Grayscale"
CStr szFlt6, "Invert"
CStr szFlt7, "Sepia"
CStr szFlt8, "Posterize"
CStr szFlt9, "Pixelate"

FilterNames   POINTER   offset szFlt0, offset szFlt1, offset szFlt2, offset szFlt3, offset szFlt4
              POINTER   offset szFlt5, offset szFlt6, offset szFlt7, offset szFlt8, offset szFlt9
;TRUE if the filter uses the strength level
FilterLevel   BYTE      FALSE, TRUE, TRUE, TRUE, TRUE, FALSE, FALSE, FALSE, TRUE, TRUE

; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    SDI application that filters an image with CUDA kernels.

Object Application,, SdiApp
  RedefineMethod    Done
  RedefineMethod    Init
  RedefineMethod    OnLButtonUp,    WPARAM, LPARAM      ;Must forward to the ancestor
  StaticMethod      Startup
  VirtualMethod     Apply
  VirtualMethod     LoadImageFile,  PSTRING             ;-> File name
  VirtualMethod     MakeTestImage
  VirtualMethod     OpenFile
  VirtualMethod     SetSource,      POINTER, DWORD, DWORD ;-> Heap pixels (taken over), Width, Height

  VirtualEvent      OnDropFiles,    WM_DROPFILES
  VirtualEvent      OnEraseBkgnd,   WM_ERASEBKGND
  VirtualEvent      OnKeyDown,      WM_KEYDOWN
  VirtualEvent      OnLButtonDown,  WM_LBUTTONDOWN
  VirtualEvent      OnPaint,        WM_PAINT

  Embed   Cuda,     CudaContext

  DefineVariable    Dib,            CUDA_DIB,   {}      ;Displayed result, image size
  DefineVariable    DevSrc,         DEVPTR,     0       ;Source image on the device
  DefineVariable    DevDst,         DEVPTR,     0       ;Filter result
  DefineVariable    DevTmp,         DEVPTR,     0       ;Intermediate result (blur)
  DefineVariable    DevWeights,     DEVPTR,     0       ;Gaussian weights (MAX_RADIUS + 1 REAL4)
  DefineVariable    DevCoef,        DEVPTR,     0       ;3x3 convolution coefficients (9 REAL4)
  DefineVariable    hFuncBlur,      CUfunction, 0
  DefineVariable    hFuncConv,      CUfunction, 0
  DefineVariable    hFuncSobel,     CUfunction, 0
  DefineVariable    hFuncPoint,     CUfunction, 0
  DefineVariable    hFuncPixelate,  CUfunction, 0
  DefineVariable    dFilter,        DWORD,      FLT_BLUR
  DefineVariable    dLevel,         DWORD,      LEVEL_DEFAULT
  DefineVariable    bShowOriginal,  DWORD,      FALSE
  DefineVariable    bCudaFailed,    DWORD,      FALSE
  DefineVariable    xGdipToken,     XWORD,      0
  DefineVariable    cImageName,     CHR,        MAX_PATH dup(0)
  DefineVariable    cError,         CHR,        512 dup(0)
ObjectEnd


.code
; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.Apply
; Purpose:    Run the selected filter on the GPU, copy the result into the DIB and show it.
; Arguments:  None.
; Return:     Nothing.

Method Application.Apply, uses xbx xdi xsi
  local Params[8]:POINTER, DevIn:DEVPTR, DevOut:DEVPTR, DevArg:DEVPTR
  local dWidth:DWORD, dHeight:DWORD, dGridX:DWORD, dGridY:DWORD
  local dArg1:DWORD, dArg2:DWORD, dArg3:DWORD, r4Arg:REAL4, dTmp:DWORD
  local r4Coef[9]:REAL4, r4Weights[MAX_RADIUS + 1]:REAL4
  local r8Tmp:REAL8, pNum1:PSTRING, pNum2:PSTRING, pName:PSTRING
  local cLevel[32]:CHR, cTitle[512]:CHR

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
  mov eax, dHeight
  add eax, BLOCK_SIZE - 1
  shr eax, 4
  mov dGridY, eax

  ;Arguments common to all kernels: in, out, width, height
  DevCopy DevIn, [xsi].DevSrc
  DevCopy DevOut, [xsi].DevDst
  SetParam 0, DevIn
  SetParam 1, DevOut
  SetParam 2, dWidth
  SetParam 3, dHeight
  mov [xsi].Cuda.r4ElapsedMs, 0

  mov ebx, [xsi].dFilter
  .if [xsi].bShowOriginal != FALSE
    mov ebx, FLT_ORIGINAL
  .endif

  .if ebx == FLT_ORIGINAL
    DevCopy DevOut, [xsi].DevSrc

  .elseif ebx == FLT_BLUR
    ;Gaussian weights for sigma = level, radius = 3 * sigma, normalized to a sum of 1
    mov eax, [xsi].dLevel
    lea eax, [eax + 2*eax]
    mov dArg1, eax                                      ;Radius
    fild [xsi].dLevel
    fmul st(0), st(0)
    fadd st(0), st(0)                                   ;2 * sigma^2
    fldz                                                ;Sum
    xor edi, edi
    .repeat
      mov dTmp, edi
      fild dTmp
      fmul st(0), st(0)
      fdiv st(0), st(2)
      fchs
      fExpN
      fst r4Weights[sizeof(REAL4)*xdi]
      .if edi != 0
        fadd st(0), st(0)                               ;Both sides
      .endif
      faddp st(1), st(0)
      inc edi
    .until edi > dArg1
    xor edi, edi
    .repeat
      fld r4Weights[sizeof(REAL4)*xdi]
      fdiv st(0), st(1)
      fstp r4Weights[sizeof(REAL4)*xdi]
      inc edi
    .until edi > dArg1
    fUnload 2
    mov eax, dArg1
    inc eax
    shl eax, 2
    OCall [xsi].Cuda::CudaContext.CopyToDevice, addr [xsi].DevWeights, addr r4Weights, xax

    ;blur_pass(in, out, w, h, weights, radius, dx, dy): horizontal into Tmp, vertical into Dst
    DevCopy DevArg, [xsi].DevWeights
    SetParam 4, DevArg
    SetParam 5, dArg1
    SetParam 6, dArg2
    SetParam 7, dArg3
    DevCopy DevOut, [xsi].DevTmp
    mov dArg2, 1
    mov dArg3, 0
    OCall [xsi].Cuda::CudaContext.TimerStart
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncBlur, dGridX, dGridY, \
                                          BLOCK_SIZE, BLOCK_SIZE, addr Params
    ;The launch has copied the arguments, so they can be changed for the second pass
    DevCopy DevIn, [xsi].DevTmp
    DevCopy DevOut, [xsi].DevDst
    mov dArg2, 0
    mov dArg3, 1
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncBlur, dGridX, dGridY, \
                                          BLOCK_SIZE, BLOCK_SIZE, addr Params
    OCall [xsi].Cuda::CudaContext.TimerStop

  .elseif ebx == FLT_SHARPEN || ebx == FLT_EMBOSS
    xor eax, eax
    mov ecx, 9
    lea xdi, r4Coef
    rep stosd
    .if ebx == FLT_SHARPEN
      ;Center 1 + 4a, direct neighbors -a, a = level / 4
      fild [xsi].dLevel
      fmul $CReal8(0.25)
      fld st(0)
      fmul $CReal8(4.0)
      fld1
      faddp st(1), st(0)
      fstp r4Coef[4*sizeof(REAL4)]
      fchs
      fst r4Coef[1*sizeof(REAL4)]
      fst r4Coef[3*sizeof(REAL4)]
      fst r4Coef[5*sizeof(REAL4)]
      fstp r4Coef[7*sizeof(REAL4)]
      mov DWORD ptr r4Arg, 0                            ;Bias 0.0
      mov dArg1, FALSE                                  ;Color
    .else
      ;Relief from the top left to the bottom right, a = level / 2, gray around 128
      fild [xsi].dLevel
      fmul $CReal8(0.5)
      fst r4Coef[5*sizeof(REAL4)]
      fst r4Coef[7*sizeof(REAL4)]
      fst r4Coef[8*sizeof(REAL4)]
      fchs
      fst r4Coef[0*sizeof(REAL4)]
      fst r4Coef[1*sizeof(REAL4)]
      fstp r4Coef[3*sizeof(REAL4)]
      mov DWORD ptr r4Arg, 43000000h                    ;Bias 128.0
      mov dArg1, TRUE                                   ;Gray
    .endif
    OCall [xsi].Cuda::CudaContext.CopyToDevice, addr [xsi].DevCoef, addr r4Coef, 9*sizeof(REAL4)
    ;conv3x3(in, out, w, h, k, bias, gray)
    DevCopy DevArg, [xsi].DevCoef
    SetParam 4, DevArg
    SetParam 5, r4Arg
    SetParam 6, dArg1
    OCall [xsi].Cuda::CudaContext.TimerStart
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncConv, dGridX, dGridY, \
                                          BLOCK_SIZE, BLOCK_SIZE, addr Params
    OCall [xsi].Cuda::CudaContext.TimerStop

  .elseif ebx == FLT_EDGES
    ;sobel(in, out, w, h, gain), gain = level / 4
    fild [xsi].dLevel
    fmul $CReal8(0.25)
    fstp r4Arg
    SetParam 4, r4Arg
    OCall [xsi].Cuda::CudaContext.TimerStart
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncSobel, dGridX, dGridY, \
                                          BLOCK_SIZE, BLOCK_SIZE, addr Params
    OCall [xsi].Cuda::CudaContext.TimerStop

  .elseif ebx == FLT_PIXELATE
    ;pixelate(in, out, w, h, size), size = 4 * level
    mov eax, [xsi].dLevel
    shl eax, 2
    mov dArg1, eax
    SetParam 4, dArg1
    OCall [xsi].Cuda::CudaContext.TimerStart
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncPixelate, dGridX, dGridY, \
                                          BLOCK_SIZE, BLOCK_SIZE, addr Params
    OCall [xsi].Cuda::CudaContext.TimerStop

  .else
    ;point_op(in, out, w, h, mode, amount): 0 = gray, 1 = invert, 2 = sepia, 3 = posterize
    lea eax, [ebx - FLT_GRAY]
    mov dArg1, eax
    mov eax, [xsi].dLevel
    inc eax                                             ;Posterize levels
    mov dTmp, eax
    fild dTmp
    fstp r4Arg
    SetParam 4, dArg1
    SetParam 5, r4Arg
    OCall [xsi].Cuda::CudaContext.TimerStart
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncPoint, dGridX, dGridY, \
                                          BLOCK_SIZE, BLOCK_SIZE, addr Params
    OCall [xsi].Cuda::CudaContext.TimerStop
  .endif

  mov eax, dWidth
  mul dHeight
  shl eax, 2
  OCall [xsi].Cuda::CudaContext.CopyToHost, [xsi].Dib.pBits, addr DevOut, xax
  .if eax != CUDA_SUCCESS
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
    invoke SetWindowText, [xsi].hWnd, offset szAppTitle
  .else
    ;Title: image, size, filter, strength, GPU time and throughput
    lea xax, FilterNames
    mov xax, POINTER ptr [xax + sizeof(POINTER)*xbx]
    mov pName, xax
    mov cLevel, 0
    lea xax, FilterLevel
    .if BYTE ptr [xax + xbx] != FALSE
      invoke wsprintf, addr cLevel, $OfsCStr(", strength %u"), [xsi].dLevel
    .endif
    .if ebx == FLT_ORIGINAL
      invoke wsprintf, addr cTitle, $OfsCStr("CUDA Image Filter  -  %s, %u x %u  -  %s"), \
                       addr [xsi].cImageName, dWidth, dHeight, pName
    .else
      fld [xsi].Cuda.r4ElapsedMs
      fstp r8Tmp
      invoke CudaNum, r8Tmp, 3
      mov pNum1, xax
      ;MPixel/s = pixels / (ms * 1000)
      fild dWidth
      fimul dHeight
      fld [xsi].Cuda.r4ElapsedMs
      fmul $CReal8(1000.0)
      fdivp st(1), st(0)
      fstp r8Tmp
      invoke CudaNum, r8Tmp, 0
      mov pNum2, xax
      invoke wsprintf, addr cTitle, \
             $OfsCStr("CUDA Image Filter  -  %s, %u x %u  -  %s%s  -  %s ms on the GPU, %s MPixel/s"), \
             addr [xsi].cImageName, dWidth, dHeight, pName, addr cLevel, pNum1, pNum2
    .endif
    invoke SetWindowText, [xsi].hWnd, addr cTitle
  .endif
  invoke InvalidateRect, [xsi].hWnd, NULL, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevSrc
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevDst
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevTmp
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevWeights
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevCoef
  OCall [xsi].Cuda::CudaContext.Done
  invoke DibDestroy, addr [xsi].Dib
  .if [xsi].xGdipToken != 0
    invoke GdiplusShutdown, [xsi].xGdipToken
    mov [xsi].xGdipToken, 0
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Load the kernels, create the main window and show the test image.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xsi
  local Rct:RECT, GPSI:GdiplusStartupInput, pArgs:POINTER, dArgCount:DWORD
  local pFileArg:PSTRING

  SetObject xsi
  ACall xsi.Init
  mov GPSI.GdiplusVersion, 1
  mov GPSI.DebugEventCallback, NULL
  mov GPSI.SuppressBackgroundThread, FALSE
  mov GPSI.SuppressExternalCodecs, FALSE
  invoke GdiplusStartup, addr [xsi].xGdipToken, addr GPSI, NULL

  OCall [xsi].Cuda::CudaContext.Init, xsi, 0
  OCall [xsi].Cuda::CudaContext.LoadModule, $OfsCStr("IMAGEFILTER")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncBlur, $OfsCStrA("blur_pass")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncConv, $OfsCStrA("conv3x3")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncSobel, $OfsCStrA("sobel")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncPoint, $OfsCStrA("point_op")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncPixelate, $OfsCStrA("pixelate")
  OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevWeights, (MAX_RADIUS + 1)*sizeof(REAL4)
  OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevCoef, 9*sizeof(REAL4)
  .if eax != CUDA_SUCCESS
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
  .endif

  mov Rct.left, 0
  mov Rct.top, 0
  mov Rct.right, TEST_WIDTH
  mov Rct.bottom, TEST_HEIGHT + HELP_HEIGHT
  invoke AdjustWindowRectEx, addr Rct, APPSTYLE, FALSE, APPEXSTYLE
  mov eax, Rct.right
  sub eax, Rct.left
  mov Rct.right, eax
  mov eax, Rct.bottom
  sub eax, Rct.top
  mov Rct.bottom, eax
  invoke CreateWindowEx, APPEXSTYLE, offset szImageFilterClass, offset szAppTitle, APPSTYLE, \
                         CW_USEDEFAULT, CW_USEDEFAULT, Rct.right, Rct.bottom, \
                         NULL, NULL, hInstance, pSelf
  OCall xsi.MakeTestImage

  ;An image file given on the command line replaces the test image
  invoke GetCommandLineW
  mov pArgs, xax
  invoke CommandLineToArgvW, pArgs, addr dArgCount
  .if xax != NULL
    mov pArgs, xax
    .if dArgCount > 1
      mov xax, pArgs
      mov xax, POINTER ptr [xax + sizeof(POINTER)]
      mov pFileArg, xax                                 ;OCall may use xax itself
      OCall xsi.LoadImageFile, pFileArg
    .endif
    invoke LocalFree, pArgs
  .endif

  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL
  invoke UpdateWindow, [xsi].hWnd
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.LoadImageFile
; Purpose:    Load an image file with GDI+ (BMP, PNG, JPEG, GIF, TIFF, ...) and use it as source.
; Arguments:  Arg1: -> File name.
; Return:     Nothing.

Method Application.LoadImageFile, uses xbx xdi xsi, pFileName:PSTRING
  local pBitmap:POINTER, dWidth:DWORD, dHeight:DWORD, pPixels:POINTER, dStatus:DWORD
  local BmpData:CUDA_BMPDATA, Rct:RECT

  SetObject xsi
  mov pBitmap, NULL
  invoke GdipCreateBitmapFromFile, pFileName, addr pBitmap
  .if eax != 0
    invoke MessageBox, [xsi].hWnd, $OfsCStr("This file cannot be loaded as an image."), \
                       offset szAppTitle, MB_OK or MB_ICONWARNING
    ExitMethod
  .endif
  mov dWidth, 0
  mov dHeight, 0
  invoke GdipGetImageWidth, pBitmap, addr dWidth
  invoke GdipGetImageHeight, pBitmap, addr dHeight
  mov eax, dWidth
  mul dHeight
  .if edx != 0 || eax > MAX_PIXELS || eax == 0
    invoke GdipDisposeImage, pBitmap
    invoke MessageBox, [xsi].hWnd, $OfsCStr("The image is too large (64 MPixel at most)."), \
                       offset szAppTitle, MB_OK or MB_ICONWARNING
    ExitMethod
  .endif
  shl eax, 2
  mov ebx, eax                                          ;$invoke below overwrites eax
  invoke HeapAlloc, $invoke(GetProcessHeap), 0, xbx
  .if xax == NULL
    invoke GdipDisposeImage, pBitmap
    ExitMethod
  .endif
  mov pPixels, xax

  ;Let GDI+ convert the image directly into our buffer
  m2m BmpData.dWidth, dWidth, eax
  m2m BmpData.dHeight, dHeight, ecx
  mov eax, dWidth
  shl eax, 2
  mov BmpData.sStride, eax
  mov BmpData.dPixelFormat, PixelFormat32bppRGB
  m2m BmpData.pScan0, pPixels, xax
  mov BmpData.xReserved, 0
  mov Rct.left, 0
  mov Rct.top, 0
  m2m Rct.right, dWidth, eax                            ;GpRect: X, Y, Width, Height
  m2m Rct.bottom, dHeight, ecx
  invoke GdipBitmapLockBits, pBitmap, addr Rct, ImageLockModeRead or ImageLockModeUserInputBuf, \
                             PixelFormat32bppRGB, addr BmpData
  mov dStatus, eax
  .if eax == 0
    invoke GdipBitmapUnlockBits, pBitmap, addr BmpData
  .endif
  invoke GdipDisposeImage, pBitmap
  .if dStatus != 0
    invoke HeapFree, $invoke(GetProcessHeap), 0, pPixels
    invoke MessageBox, [xsi].hWnd, $OfsCStr("The image cannot be converted."), \
                       offset szAppTitle, MB_OK or MB_ICONWARNING
    ExitMethod
  .endif

  ;Image name = file name without the path
  mov xbx, pFileName
  mov xdi, xbx
  .while CHR ptr [xbx] != 0
    .if CHR ptr [xbx] == '\' || CHR ptr [xbx] == '/'
      lea xdi, [xbx + sizeof(CHR)]
    .endif
    add xbx, sizeof(CHR)
  .endw
  invoke StrCCopy, addr [xsi].cImageName, xdi, MAX_PATH - 1
  OCall xsi.SetSource, pPixels, dWidth, dHeight
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.MakeTestImage
; Purpose:    Draw the default image: gradients, a checker board, colored discs, fine lines and
;             text, so that every filter shows something.
; Arguments:  None.
; Return:     Nothing.

Method Application.MakeTestImage, uses xbx xdi xsi
  local TmpDib:CUDA_DIB, hFont:HFONT, hOldFont:HFONT, hPen:HPEN, hOldPen:HPEN
  local hBrush:HBRUSH, hOldBrush:HBRUSH, dPosX:DWORD, pPixels:POINTER, Rct:RECT

  SetObject xsi
  invoke MemZero, addr TmpDib, sizeof(CUDA_DIB)
  invoke DibCreate, addr TmpDib, TEST_WIDTH, TEST_HEIGHT
  .if eax == FALSE
    ExitMethod
  .endif

  ;Background: red grows to the right, green downwards, blue checker board of 32 pixels
  mov xdi, TmpDib.pBits
  xor ebx, ebx                                          ;Row
  .repeat
    xor ecx, ecx                                        ;Column
    .repeat
      mov eax, ecx
      imul eax, 255
      shr eax, 10                                       ;Red = x * 255 / 1024
      shl eax, 16
      mov edx, ebx
      imul edx, 408
      shr edx, 10                                       ;Green = y * 255 / 640
      shl edx, 8
      or eax, edx
      mov edx, ecx
      xor edx, ebx
      and edx, 32
      .if edx != 0
        or eax, 160
      .else
        or eax, 48
      .endif
      mov [xdi], eax
      add xdi, 4
      inc ecx
    .until ecx >= TEST_WIDTH
    inc ebx
  .until ebx >= TEST_HEIGHT

  ;Discs
  invoke SelectObject, TmpDib.hDC, $invoke(GetStockObject, NULL_PEN)
  mov hOldPen, xax
  mov hBrush, $invoke(CreateSolidBrush, $RGB(230,40,40))
  invoke SelectObject, TmpDib.hDC, hBrush
  mov hOldBrush, xax
  invoke Ellipse, TmpDib.hDC, 600, 60, 800, 260
  invoke SelectObject, TmpDib.hDC, hOldBrush
  invoke DeleteObject, hBrush
  mov hBrush, $invoke(CreateSolidBrush, $RGB(250,220,40))
  invoke SelectObject, TmpDib.hDC, hBrush
  invoke Ellipse, TmpDib.hDC, 720, 150, 920, 350
  invoke SelectObject, TmpDib.hDC, hOldBrush
  invoke DeleteObject, hBrush
  mov hBrush, $invoke(CreateSolidBrush, $RGB(40,90,230))
  invoke SelectObject, TmpDib.hDC, hBrush
  invoke Ellipse, TmpDib.hDC, 600, 240, 800, 440
  invoke SelectObject, TmpDib.hDC, hOldBrush
  invoke DeleteObject, hBrush
  invoke SelectObject, TmpDib.hDC, hOldPen

  ;Fine diagonal lines with growing gaps
  mov hPen, $invoke(CreatePen, PS_SOLID, 1, $RGB(255,255,255))
  invoke SelectObject, TmpDib.hDC, hPen
  mov hOldPen, xax
  mov dPosX, 40
  xor ebx, ebx
  .repeat
    invoke MoveToEx, TmpDib.hDC, dPosX, 420, NULL
    mov eax, dPosX
    add eax, 120
    invoke LineTo, TmpDib.hDC, eax, 600
    inc ebx
    mov eax, ebx
    shr eax, 2
    add eax, 2
    add dPosX, eax
  .until ebx >= 48
  invoke SelectObject, TmpDib.hDC, hOldPen
  invoke DeleteObject, hPen

  ;Text
  invoke CreateFont, 110, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, \
                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, \
                     DEFAULT_PITCH, $OfsCStr("Segoe UI")
  mov hFont, xax
  invoke SelectObject, TmpDib.hDC, hFont
  mov hOldFont, xax
  invoke SetBkMode, TmpDib.hDC, TRANSPARENT
  invoke SetTextColor, TmpDib.hDC, $RGB(255,255,255)
  mov Rct.left, 40
  mov Rct.top, 40
  mov Rct.right, 600
  mov Rct.bottom, 400
  invoke DrawText, TmpDib.hDC, $OfsCStr("ObjAsm", 13, 10, "CUDA"), -1, addr Rct, DT_LEFT
  invoke SelectObject, TmpDib.hDC, hOldFont
  invoke DeleteObject, hFont
  invoke GdiFlush

  ;Hand the pixels over as source image
  invoke HeapAlloc, $invoke(GetProcessHeap), 0, TEST_WIDTH*TEST_HEIGHT*4
  .if xax != NULL
    mov pPixels, xax
    invoke MemClone, pPixels, TmpDib.pBits, TEST_WIDTH*TEST_HEIGHT*4
    invoke StrCCopy, addr [xsi].cImageName, $OfsCStr("Test image"), MAX_PATH - 1
    invoke DibDestroy, addr TmpDib
    OCall xsi.SetSource, pPixels, TEST_WIDTH, TEST_HEIGHT
  .else
    invoke DibDestroy, addr TmpDib
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnDropFiles
; Purpose:    Load the first file dropped on the window.
; Arguments:  Arg1: HDROP.
;             Arg2: Not used.
; Return:     eax = Zero.

Method Application.OnDropFiles, uses xsi, wParam:WPARAM, lParam:LPARAM
  local cPath[MAX_PATH]:CHR

  SetObject xsi
  mov cPath, 0
  invoke DragQueryFile, wParam, 0, addr cPath, MAX_PATH
  invoke DragFinish, wParam
  .if cPath != 0
    OCall xsi.LoadImageFile, addr cPath
  .endif
  xor eax, eax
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
; Purpose:    0..9 = filter, + / - = strength, O = open an image file, Esc = exit.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax >= '0' && eax <= '9'
    sub eax, '0'
    mov [xsi].dFilter, eax
  .elseif eax >= VK_NUMPAD0 && eax <= VK_NUMPAD9
    sub eax, VK_NUMPAD0
    mov [xsi].dFilter, eax
  .elseif eax == VK_ADD || eax == VK_OEM_PLUS
    .if [xsi].dLevel < LEVEL_MAX
      inc [xsi].dLevel
    .endif
  .elseif eax == VK_SUBTRACT || eax == VK_OEM_MINUS
    .if [xsi].dLevel > LEVEL_MIN
      dec [xsi].dLevel
    .endif
  .elseif eax == 'O'
    OCall xsi.OpenFile
    xor eax, eax
    ExitMethod
  .elseif eax == VK_ESCAPE
    invoke SendMessage, [xsi].hWnd, WM_CLOSE, 0, 0
    xor eax, eax
    ExitMethod
  .else
    xor eax, eax
    ExitMethod
  .endif
  OCall xsi.Apply
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnLButtonDown
; Purpose:    Show the original image while the left button is held down.
; Arguments:  Arg1: First message parameter.
;             Arg2: Mouse position.
; Return:     eax = Zero.

Method Application.OnLButtonDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  invoke SetCapture, [xsi].hWnd
  mov [xsi].bShowOriginal, TRUE
  OCall xsi.Apply
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnLButtonUp
; Purpose:    Show the filtered image again. Other button releases go to the ancestor.
; Arguments:  Arg1: First message parameter.
;             Arg2: Mouse position.
; Return:     eax = Zero.

Method Application.OnLButtonUp, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if [xsi].bShowOriginal != FALSE
    invoke ReleaseCapture
    mov [xsi].bShowOriginal, FALSE
    OCall xsi.Apply
    xor eax, eax
  .else
    ACall xsi.OnLButtonUp, wParam, lParam               ;Caption buttons of the Window object
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnPaint
; Purpose:    Show the image scaled to fit (never enlarged), the help bar and a CUDA error.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero.

Method Application.OnPaint, uses xbx xdi xsi, wParam:WPARAM, lParam:LPARAM
  local PS:PAINTSTRUCT, hDC:HDC, Rct:RECT, hBrush:HBRUSH
  local dAreaW:DWORD, dAreaH:DWORD, dDstX:DWORD, dDstY:DWORD, dDstW:DWORD, dDstH:DWORD
  local dRight:DWORD, dBottom:DWORD

  SetObject xsi
  mov hDC, $invoke(BeginPaint, [xsi].hWnd, addr PS)
  invoke GetClientRect, [xsi].hWnd, addr Rct
  m2m dAreaW, Rct.right, eax
  mov eax, Rct.bottom
  sub eax, HELP_HEIGHT
  .if SDWORD ptr eax < 0
    xor eax, eax
  .endif
  mov dAreaH, eax
  mov hBrush, $invoke(CreateSolidBrush, $RGB(40,40,40))

  mov ebx, [xsi].Dib.dWidth
  mov edi, [xsi].Dib.dHeight
  .if [xsi].Dib.hDC != 0 && dAreaW != 0 && dAreaH != 0
    ;Fit: compare the aspect ratios, image w * area h against image h * area w
    mov eax, ebx
    mul dAreaH
    mov ecx, eax
    mov eax, edi
    mul dAreaW
    .if ecx > eax
      m2m dDstW, dAreaW, eax
      invoke MulDiv, edi, dAreaW, ebx
      mov dDstH, eax
    .else
      m2m dDstH, dAreaH, eax
      invoke MulDiv, ebx, dAreaH, edi
      mov dDstW, eax
    .endif
    .if dDstW > ebx                                     ;Never enlarge
      mov dDstW, ebx
      mov dDstH, edi
    .endif
    mov eax, dAreaW
    sub eax, dDstW
    shr eax, 1
    mov dDstX, eax
    mov eax, dAreaH
    sub eax, dDstH
    shr eax, 1
    mov dDstY, eax
    invoke SetStretchBltMode, hDC, HALFTONE
    invoke SetBrushOrgEx, hDC, 0, 0, NULL
    invoke StretchBlt, hDC, dDstX, dDstY, dDstW, dDstH, [xsi].Dib.hDC, 0, 0, ebx, edi, SRCCOPY
    ;Background around the image
    mov eax, dDstX
    add eax, dDstW
    mov dRight, eax
    mov eax, dDstY
    add eax, dDstH
    mov dBottom, eax
    invoke ExcludeClipRect, hDC, dDstX, dDstY, dRight, dBottom
    invoke FillRect, hDC, addr Rct, hBrush
    invoke SelectClipRgn, hDC, NULL
  .else
    invoke FillRect, hDC, addr Rct, hBrush
  .endif
  invoke DeleteObject, hBrush

  ;Help bar
  invoke GetClientRect, [xsi].hWnd, addr Rct
  m2m Rct.top, dAreaH, eax
  invoke FillRect, hDC, addr Rct, $invoke(GetStockObject, BLACK_BRUSH)
  invoke SetBkMode, hDC, TRANSPARENT
  invoke SelectObject, hDC, $invoke(GetStockObject, DEFAULT_GUI_FONT)
  invoke SetTextColor, hDC, $RGB(220,220,220)
  add Rct.left, 8
  invoke DrawText, hDC, $OfsCStr("0: original  1: blur  2: sharpen  3: edges  4: emboss  ", \
                                 "5: gray  6: invert  7: sepia  8: posterize  9: pixelate   ", \
                                 "+/-: strength   Hold left button: original   ", \
                                 "O: open image (or drop a file)"), \
                 -1, addr Rct, DT_LEFT or DT_VCENTER or DT_SINGLELINE
  .if [xsi].bCudaFailed != FALSE
    invoke GetClientRect, [xsi].hWnd, addr Rct
    invoke SetTextColor, hDC, $RGB(255,96,96)
    invoke DrawText, hDC, addr [xsi].cError, -1, addr Rct, DT_CENTER or DT_VCENTER or DT_WORDBREAK
  .endif
  invoke EndPaint, [xsi].hWnd, addr PS
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OpenFile
; Purpose:    Ask for an image file and load it.
; Arguments:  None.
; Return:     Nothing.

Method Application.OpenFile, uses xsi
  local OFN:OPENFILENAME, cPath[MAX_PATH]:CHR

  SetObject xsi
  invoke MemZero, addr OFN, sizeof(OPENFILENAME)
  mov cPath, 0
  mov OFN.lStructSize, sizeof(OPENFILENAME)
  m2m OFN.hwndOwner, [xsi].hWnd, xax
  c2m OFN.lpstrFilter, $OfsCStr("Images", 0, "*.bmp;*.png;*.jpg;*.jpeg;*.gif;*.tif;*.tiff", 0, \
                                "All files", 0, "*.*", 0), xax
  lea xax, cPath
  mov OFN.lpstrFile, xax
  mov OFN.nMaxFile, MAX_PATH
  mov OFN.Flags, OFN_FILEMUSTEXIST or OFN_PATHMUSTEXIST or OFN_HIDEREADONLY
  invoke GetOpenFileName, addr OFN
  .if eax != FALSE
    OCall xsi.LoadImageFile, addr cPath
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.SetSource
; Purpose:    Use new pixels as source image: (re)allocate the device buffers, upload the pixels
;             and apply the current filter.
; Arguments:  Arg1: -> Pixels allocated with HeapAlloc. They are freed here.
;             Arg2: Width.
;             Arg3: Height.
; Return:     Nothing.

Method Application.SetSource, uses xbx xsi, pPixels:POINTER, dWidth:DWORD, dHeight:DWORD
  SetObject xsi
  invoke DibCreate, addr [xsi].Dib, dWidth, dHeight
  .if eax != FALSE && [xsi].bCudaFailed == FALSE
    mov eax, dWidth
    mul dHeight
    shl eax, 2
    mov ebx, eax                                        ;Byte count
    OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevSrc
    OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevDst
    OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevTmp
    OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevSrc, xbx
    OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevDst, xbx
    OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevTmp, xbx
    OCall [xsi].Cuda::CudaContext.CopyToDevice, addr [xsi].DevSrc, pPixels, xbx
    .if eax != CUDA_SUCCESS
      mov [xsi].bCudaFailed, TRUE
      OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
    .endif
  .endif
  invoke HeapFree, $invoke(GetProcessHeap), 0, pPixels
  OCall xsi.Apply
  invoke InvalidateRect, [xsi].hWnd, NULL, FALSE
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
  c2m WC.lpszClassName, offset szImageFilterClass, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, $OfsCStr("ICON_APP"))
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm
  invoke RegisterClassEx, addr WC
MethodEnd
