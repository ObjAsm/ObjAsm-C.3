; ==================================================================================================
; Title:      FFT_Main.inc
; Author:     G. Friedrich
; Version:    See FFT.asm
; Purpose:    ObjAsm CUDA FFT demo.
; Notes:      - The test signal is made on the GPU and copied to the host, so that the CPU FFT
;               transforms exactly the same samples.
;             - The GPU time covers window, bit reversal, all FFT stages and the dB conversion.
;               The CPU FFT (x87, one core) does the same work up to the complex spectrum.
;             - The spectrum is drawn with one peak value per screen column, computed on the GPU.
; ==================================================================================================


CLSSTYLE        equ   CS_BYTEALIGNWINDOW or CS_BYTEALIGNCLIENT
APPSTYLE        equ   WS_OVERLAPPEDWINDOW
APPEXSTYLE      equ   WS_EX_APPWINDOW

SAMPLE_RATE     equ   44100                             ;Hz
LOGN_MIN        equ   10                                ;FFT sizes 2^10 ... 2^22
LOGN_MAX        equ   22
LOGN_DEFAULT    equ   16
DB_RANGE        equ   140                               ;Spectrum from 0 dB down to -140 dB
DB_STEP         equ   20
FREQ_STEP       equ   2000                              ;Hz between vertical grid lines
THREADS         equ   256                               ;Threads per block

CStr szFftClass, "OAC_CudaFFT"

.const
dDbRange        DWORD   DB_RANGE
dSampleRate     DWORD   SAMPLE_RATE

.data
qCpuFreq        QWORD   0
qCpuStart       QWORD   0

; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    SDI application that shows a test signal and its spectrum.

Object Application,, SdiApp
  RedefineMethod    Done
  RedefineMethod    Init
  RedefineMethod    OnSize,         WPARAM, LPARAM
  StaticMethod      Startup
  VirtualMethod     Compute
  VirtualMethod     Draw
  VirtualMethod     Layout
  VirtualMethod     UpdateColumns

  VirtualEvent      OnEraseBkgnd,   WM_ERASEBKGND
  VirtualEvent      OnKeyDown,      WM_KEYDOWN
  VirtualEvent      OnPaint,        WM_PAINT

  Embed   Cuda,     CudaContext

  DefineVariable    Dib,            CUDA_DIB,   {}      ;Back buffer, client size
  DefineVariable    SigRect,        RECT,       {}      ;Signal plot
  DefineVariable    SpecRect,       RECT,       {}      ;Spectrum plot
  DefineVariable    DevSig,         DEVPTR,     0       ;n samples
  DefineVariable    DevCplx,        DEVPTR,     0       ;n complex values
  DefineVariable    DevDb,          DEVPTR,     0       ;n / 2 dB values
  DefineVariable    DevCols,        DEVPTR,     0       ;One dB value per screen column
  DefineVariable    pSig,           POINTER,    NULL    ;Host copies
  DefineVariable    pCpu,           POINTER,    NULL
  DefineVariable    pGpu,           POINTER,    NULL
  DefineVariable    pCols,          POINTER,    NULL
  DefineVariable    pPoints,        POINTER,    NULL
  DefineVariable    dAllocN,        DWORD,      0       ;FFT size of the buffers
  DefineVariable    dAllocCols,     DWORD,      0       ;Columns of the column buffers
  DefineVariable    dCols,          DWORD,      0       ;Columns of the last spectrum
  DefineVariable    hFuncSignal,    CUfunction, 0
  DefineVariable    hFuncPrepare,   CUfunction, 0
  DefineVariable    hFuncStage,     CUfunction, 0
  DefineVariable    hFuncDb,        CUfunction, 0
  DefineVariable    hFuncCols,      CUfunction, 0
  DefineVariable    dLogN,          DWORD,      LOGN_DEFAULT
  DefineVariable    dSeed,          DWORD,      1
  DefineVariable    bNoise,         DWORD,      TRUE
  DefineVariable    bComputed,      DWORD,      FALSE
  DefineVariable    bCudaFailed,    DWORD,      FALSE
  DefineVariable    cInfo,          CHR,        256 dup(0)
  DefineVariable    cError,         CHR,        512 dup(0)
ObjectEnd


.code
; ==================================================================================================
;    CPU code
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Procedure:  CpuTimerStart / CpuTimerStop
; Purpose:    Measure CPU time with the performance counter.
; Arguments:  CpuTimerStop: -> REAL8 that receives the time in ms.
; Return:     Nothing.

CpuTimerStart proc
  invoke QueryPerformanceCounter, offset qCpuStart
  ret
CpuTimerStart endp

CpuTimerStop proc pr8Ms:ptr REAL8
  local qNow:QWORD

  invoke QueryPerformanceCounter, addr qNow
  fild qNow
  fild qCpuStart
  fsubp st(1), st(0)
  fmul $CReal8(1000.0)
  fild qCpuFreq
  fdivp st(1), st(0)
  mov xax, pr8Ms
  fstp REAL8 ptr [xax]
  ret
CpuTimerStop endp

; --------------------------------------------------------------------------------------------------
; Procedure:  CpuPrepare
; Purpose:    Hann window and bit reversed order, like the fft_prepare kernel.
; Arguments:  Arg1: -> n samples (REAL4).
;             Arg2: -> n complex values (2 REAL4) that receive the result.
;             Arg3: n.
;             Arg4: log2(n).
; Return:     Nothing.

CpuPrepare proc uses xbx xdi xsi pSamples:POINTER, pData:POINTER, dCount:DWORD, dLog:DWORD
  local dIndex:DWORD, r8Step:REAL8

  fldpi
  fadd st(0), st(0)
  fidiv dCount
  fstp r8Step                                           ;2 pi / n
  mov xsi, pSamples
  mov xdi, pData
  xor ebx, ebx
  .repeat
    ;Bit reversed index
    mov eax, ebx
    xor edx, edx
    mov ecx, dLog
    .repeat
      shr eax, 1
      rcl edx, 1
      dec ecx
    .until ZERO?
    ;w = 0.5 - 0.5 * cos(2 pi i / n)
    mov dIndex, ebx
    fild dIndex
    fmul r8Step
    fcos
    fmul $CReal8(-0.5)
    fadd $CReal8(0.5)
    fmul REAL4 ptr [xsi + sizeof(REAL4)*xbx]
    fstp REAL4 ptr [xdi + 2*sizeof(REAL4)*xdx]
    mov DWORD ptr [xdi + 2*sizeof(REAL4)*xdx + sizeof(REAL4)], 0
    inc ebx
  .until ebx >= dCount
  ret
CpuPrepare endp

; --------------------------------------------------------------------------------------------------
; Procedure:  CpuFft
; Purpose:    In place radix-2 FFT of data in bit reversed order (x87, extended precision
;             twiddle factors computed by recurrence).
; Arguments:  Arg1: -> n complex values (2 REAL4).
;             Arg2: n (power of 2).
; Return:     Nothing.

CpuFft proc uses xbx xdi xsi pData:POINTER, dCount:DWORD
  local dHalf:DWORD, dGroups:DWORD, xHalfBytes:XWORD, r8WmR:REAL8, r8WmI:REAL8

  mov dHalf, 1
  .repeat
    ;wm = exp(-i pi / half)
    fldpi
    fidiv dHalf
    fchs
    fsincos
    fstp r8WmR
    fstp r8WmI
    mov eax, dHalf
    shl eax, 3
    mov xHalfBytes, xax
    mov eax, dCount
    xor edx, edx
    div dHalf
    shr eax, 1
    mov dGroups, eax
    mov xbx, pData                                      ;-> a[i]
    mov xdi, xbx
    add xdi, xHalfBytes                                 ;-> a[j] = a[i + half]
    .repeat
      fldz                                              ;w = 1 + 0i
      fld1                                              ;st0 = wr, st1 = wi
      mov ecx, dHalf
      .repeat
        ;t = w * a[j]
        fld REAL4 ptr [xdi]                             ;br     wr  wi
        fmul st(0), st(1)                               ;br*wr  wr  wi
        fld REAL4 ptr [xdi + 4]                         ;bi     br*wr  wr  wi
        fmul st(0), st(3)                               ;bi*wi  br*wr  wr  wi
        fsubp st(1), st(0)                              ;tr  wr  wi
        fld REAL4 ptr [xdi]                             ;br  tr  wr  wi
        fmul st(0), st(3)                               ;br*wi  tr  wr  wi
        fld REAL4 ptr [xdi + 4]                         ;bi  br*wi  tr  wr  wi
        fmul st(0), st(3)                               ;bi*wr  br*wi  tr  wr  wi
        faddp st(1), st(0)                              ;ti  tr  wr  wi
        ;a[j] = a[i] - t, a[i] = a[i] + t
        fld REAL4 ptr [xbx]                             ;ar  ti  tr  wr  wi
        fld st(0)                                       ;ar  ar  ti  tr  wr  wi
        fsub st(0), st(3)                               ;ar-tr  ar  ti  tr  wr  wi
        fstp REAL4 ptr [xdi]                            ;ar  ti  tr  wr  wi
        faddp st(2), st(0)                              ;ti  ar+tr  wr  wi
        fxch                                            ;ar+tr  ti  wr  wi
        fstp REAL4 ptr [xbx]                            ;ti  wr  wi
        fld REAL4 ptr [xbx + 4]                         ;ai  ti  wr  wi
        fld st(0)                                       ;ai  ai  ti  wr  wi
        fsub st(0), st(2)                               ;ai-ti  ai  ti  wr  wi
        fstp REAL4 ptr [xdi + 4]                        ;ai  ti  wr  wi
        faddp st(1), st(0)                              ;ai+ti  wr  wi
        fstp REAL4 ptr [xbx + 4]                        ;wr  wi
        ;w = w * wm
        fld st(0)                                       ;wr  wr  wi
        fmul r8WmR                                      ;wr*mr  wr  wi
        fld st(2)                                       ;wi  wr*mr  wr  wi
        fmul r8WmI                                      ;wi*mi  wr*mr  wr  wi
        fsubp st(1), st(0)                              ;wr'  wr  wi
        fxch st(1)                                      ;wr  wr'  wi
        fmul r8WmI                                      ;wr*mi  wr'  wi
        fxch st(2)                                      ;wi  wr'  wr*mi
        fmul r8WmR                                      ;wi*mr  wr'  wr*mi
        faddp st(2), st(0)                              ;wr'  wi'
        add xbx, 2*sizeof(REAL4)
        add xdi, 2*sizeof(REAL4)
        dec ecx
      .until ZERO?
      fUnload 2
      add xbx, xHalfBytes                               ;Next group
      add xdi, xHalfBytes
      dec dGroups
    .until ZERO?
    shl dHalf, 1
    mov eax, dHalf
  .until eax >= dCount
  ret
CpuFft endp

; --------------------------------------------------------------------------------------------------
; Procedure:  RelError
; Purpose:    Largest difference of two float arrays relative to the largest value of the first.
; Arguments:  Arg1: -> Reference array.
;             Arg2: -> Other array.
;             Arg3: Number of floats (multiple of 4).
;             Arg4: -> REAL8 that receives the relative difference.
; Return:     Nothing.

.const
align 16
AbsMask         DWORD   4 dup(7FFFFFFFh)

.code
RelError proc pA:POINTER, pB:POINTER, dCount:DWORD, pr8Result:ptr REAL8
  local r4Diff:REAL4, r4Max:REAL4

  movups xmm4, XMMWORD ptr AbsMask
  xorps xmm0, xmm0                                      ;Largest difference
  xorps xmm5, xmm5                                      ;Largest reference value
  mov xax, pA
  mov xdx, pB
  mov ecx, dCount
  shr ecx, 2
  .repeat
    movups xmm1, [xax]
    movups xmm2, [xdx]
    subps xmm2, xmm1
    andps xmm2, xmm4
    maxps xmm0, xmm2
    andps xmm1, xmm4
    maxps xmm5, xmm1
    add xax, 16
    add xdx, 16
    dec ecx
  .until ZERO?
  movhlps xmm1, xmm0
  maxps xmm0, xmm1
  movaps xmm1, xmm0
  shufps xmm1, xmm1, 1
  maxss xmm0, xmm1
  movss r4Diff, xmm0
  movhlps xmm1, xmm5
  maxps xmm5, xmm1
  movaps xmm1, xmm5
  shufps xmm1, xmm1, 1
  maxss xmm5, xmm1
  movss r4Max, xmm5
  fld r4Diff
  fdiv r4Max
  mov xax, pr8Result
  fstp REAL8 ptr [xax]
  ret
RelError endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DbToY
; Purpose:    Vertical position of a dB value in a plot, clamped to the plot.
; Arguments:  Arg1: dB value.
;             Arg2: -> Plot RECT.
; Return:     eax = y.

DbToY proc r4Db:REAL4, pRect:ptr RECT
  local dHeight:DWORD, dPos:DWORD

  mov xdx, pRect
  mov eax, [xdx].RECT.bottom
  sub eax, [xdx].RECT.top
  mov dHeight, eax
  fld r4Db
  fchs
  fimul dHeight
  fidiv dDbRange
  fistp dPos
  mov eax, dPos
  .if SDWORD ptr eax < 0
    xor eax, eax
  .elseif eax > dHeight
    mov eax, dHeight
  .endif
  add eax, [xdx].RECT.top
  ret
DbToY endp


; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.Compute
; Purpose:    Make the test signal, transform it on the GPU and on the CPU, compare the results
;             and show the spectrum.
; Arguments:  None.
; Return:     Nothing.

Method Application.Compute, uses xbx xdi xsi
  local Params[5]:POINTER, dCount:DWORD, dBins:DWORD, dHalf:DWORD, dBlocks:DWORD
  local r4Rate:REAL4, r4Noise:REAL4, r4Scale:REAL4, r4GpuMs:REAL4
  local r8CpuMs:REAL8, r8Error:REAL8, r8Tmp:REAL8, hCursor:HCURSOR
  local pNum1:PSTRING, pNum2:PSTRING, pNum3:PSTRING, pNum4:PSTRING, pNum5:PSTRING

  SetObject xsi
  .if [xsi].bCudaFailed != FALSE
    ExitMethod
  .endif
  invoke SetCursor, $invoke(LoadCursor, 0, IDC_WAIT)
  mov hCursor, xax

  mov ecx, [xsi].dLogN
  mov eax, 1
  shl eax, cl
  mov dCount, eax
  shr eax, 1
  mov dBins, eax

  ;(Re)allocate the buffers for this size
  mov eax, dCount
  .if eax != [xsi].dAllocN
    mov [xsi].dAllocN, 0
    OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevSig
    OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevCplx
    OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevDb
    .if [xsi].pSig != NULL
      invoke HeapFree, $invoke(GetProcessHeap), 0, [xsi].pSig
    .endif
    .if [xsi].pCpu != NULL
      invoke HeapFree, $invoke(GetProcessHeap), 0, [xsi].pCpu
    .endif
    .if [xsi].pGpu != NULL
      invoke HeapFree, $invoke(GetProcessHeap), 0, [xsi].pGpu
    .endif
    mov ebx, dCount
    shl ebx, 2                                          ;n REAL4
    mov [xsi].pSig, $invoke(HeapAlloc, $invoke(GetProcessHeap), 0, xbx)
    shl ebx, 1                                          ;n complex values
    mov [xsi].pCpu, $invoke(HeapAlloc, $invoke(GetProcessHeap), 0, xbx)
    mov [xsi].pGpu, $invoke(HeapAlloc, $invoke(GetProcessHeap), 0, xbx)
    .if [xsi].pSig == NULL || [xsi].pCpu == NULL || [xsi].pGpu == NULL
      mov [xsi].bCudaFailed, TRUE
      invoke StrCCopy, addr [xsi].cError, $OfsCStr("Not enough host memory."), 511
      jmp @@Exit
    .endif
    mov ebx, dCount
    shl ebx, 2
    OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevSig, xbx
    shl ebx, 1
    OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevCplx, xbx
    shr ebx, 2
    OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevDb, xbx
    m2m [xsi].dAllocN, dCount, eax
  .endif

  ;make_signal(out, n, fs, seed, noise)
  mov dBlocks, SAMPLE_RATE                              ;Used as temporary
  fild dBlocks
  fstp r4Rate
  mov DWORD ptr r4Noise, 0
  .if [xsi].bNoise != FALSE
    mov DWORD ptr r4Noise, 3A83126Fh                    ;0.001 = -60 dB
  .endif
  mov eax, dCount
  shr eax, 8                                            ;n / THREADS
  mov dBlocks, eax
  lea xax, [xsi].DevSig
  mov Params[0*sizeof(POINTER)], xax
  lea xax, dCount
  mov Params[1*sizeof(POINTER)], xax
  lea xax, r4Rate
  mov Params[2*sizeof(POINTER)], xax
  lea xax, [xsi].dSeed
  mov Params[3*sizeof(POINTER)], xax
  lea xax, r4Noise
  mov Params[4*sizeof(POINTER)], xax
  OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncSignal, dBlocks, 1, THREADS, 1, addr Params
  mov eax, dCount
  shl eax, 2
  OCall [xsi].Cuda::CudaContext.CopyToHost, [xsi].pSig, addr [xsi].DevSig, xax

  ;GPU FFT: fft_prepare(in, out, n, logn), fft_stage(data, n, half), fft_db(in, out, bins, scale)
  OCall [xsi].Cuda::CudaContext.TimerStart
  lea xax, [xsi].DevSig
  mov Params[0*sizeof(POINTER)], xax
  lea xax, [xsi].DevCplx
  mov Params[1*sizeof(POINTER)], xax
  lea xax, dCount
  mov Params[2*sizeof(POINTER)], xax
  lea xax, [xsi].dLogN
  mov Params[3*sizeof(POINTER)], xax
  OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncPrepare, dBlocks, 1, THREADS, 1, addr Params

  shr dBlocks, 1                                        ;n / 2 threads from here on
  lea xax, [xsi].DevCplx
  mov Params[0*sizeof(POINTER)], xax
  lea xax, dCount
  mov Params[1*sizeof(POINTER)], xax
  lea xax, dHalf
  mov Params[2*sizeof(POINTER)], xax
  mov dHalf, 1
  .repeat
    OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncStage, dBlocks, 1, THREADS, 1, addr Params
    shl dHalf, 1
    mov eax, dHalf
  .until eax >= dCount

  fld $CReal8(4.0)                                      ;2 / sum of the Hann window (n / 2)
  fidiv dCount
  fstp r4Scale
  lea xax, [xsi].DevCplx
  mov Params[0*sizeof(POINTER)], xax
  lea xax, [xsi].DevDb
  mov Params[1*sizeof(POINTER)], xax
  lea xax, dBins
  mov Params[2*sizeof(POINTER)], xax
  lea xax, r4Scale
  mov Params[3*sizeof(POINTER)], xax
  OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncDb, dBlocks, 1, THREADS, 1, addr Params
  OCall [xsi].Cuda::CudaContext.TimerStop
  m2m r4GpuMs, [xsi].Cuda.r4ElapsedMs, eax
  mov eax, dCount
  shl eax, 3
  OCall [xsi].Cuda::CudaContext.CopyToHost, [xsi].pGpu, addr [xsi].DevCplx, xax
  .if eax != CUDA_SUCCESS
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
    jmp @@Exit
  .endif

  ;CPU FFT of the same samples
  invoke CpuTimerStart
  invoke CpuPrepare, [xsi].pSig, [xsi].pCpu, dCount, [xsi].dLogN
  invoke CpuFft, [xsi].pCpu, dCount
  invoke CpuTimerStop, addr r8CpuMs
  mov ebx, dCount
  shl ebx, 1                                            ;2 floats per complex value
  invoke RelError, [xsi].pCpu, [xsi].pGpu, ebx, addr r8Error
  mov [xsi].bComputed, TRUE

  ;Info line
  fild dCount
  fidiv dSampleRate
  fstp r8Tmp
  invoke CudaNum, r8Tmp, 3
  mov pNum1, xax
  fld r4GpuMs
  fstp r8Tmp
  invoke CudaNum, r8Tmp, 3
  mov pNum2, xax
  invoke CudaNum, r8CpuMs, 1
  mov pNum3, xax
  fld r8CpuMs
  fdiv r4GpuMs
  fstp r8Tmp
  invoke CudaNum, r8Tmp, 0
  mov pNum4, xax
  fld r8Error
  fmul $CReal8(100.0)
  fstp r8Tmp
  invoke CudaNum, r8Tmp, 5
  mov pNum5, xax
  invoke wsprintf, addr [xsi].cInfo, \
         $OfsCStr("FFT of %u samples (%s s at 44.1 kHz, Hann window)    GPU %s ms    ", \
                  "CPU (x87, one core) %s ms    GPU %s times faster    largest difference %s %%"), \
         dCount, pNum1, pNum2, pNum3, pNum4, pNum5

@@Exit:
  OCall xsi.UpdateColumns
  OCall xsi.Draw
  invoke InvalidateRect, [xsi].hWnd, NULL, FALSE
  invoke SetCursor, hCursor
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevSig
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevCplx
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevDb
  OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevCols
  OCall [xsi].Cuda::CudaContext.Done
  for Buffer, <pSig, pCpu, pGpu, pCols, pPoints>
    .if [xsi].Buffer != NULL
      invoke HeapFree, $invoke(GetProcessHeap), 0, [xsi].Buffer
      mov [xsi].Buffer, NULL
    .endif
  endm
  invoke DibDestroy, addr [xsi].Dib
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Draw
; Purpose:    Draw signal, spectrum, grid and texts into the back buffer.
; Arguments:  None.
; Return:     Nothing.

Method Application.Draw, uses xbx xdi xsi
  local hDC:HDC, Rct:RECT, hBrush:HBRUSH, hPenGrid:HPEN, hPenCurve:HPEN, hPenSig:HPEN
  local hOldPen:HPEN, dValue:DWORD, dPos:DWORD, dMid:DWORD, dHalfH:DWORD, dCount:DWORD
  local pNoise:PSTRING, cText[128]:CHR

  SetObject xsi
  .if [xsi].Dib.hDC == 0
    ExitMethod
  .endif
  m2m hDC, [xsi].Dib.hDC, xax

  ;Background and plot areas
  mov Rct.left, 0
  mov Rct.top, 0
  m2m Rct.right, [xsi].Dib.dWidth, eax
  m2m Rct.bottom, [xsi].Dib.dHeight, eax
  mov hBrush, $invoke(CreateSolidBrush, $RGB(28,28,34))
  invoke FillRect, hDC, addr Rct, hBrush
  invoke DeleteObject, hBrush
  mov hBrush, $invoke(CreateSolidBrush, $RGB(12,12,16))
  invoke FillRect, hDC, addr [xsi].SigRect, hBrush
  invoke FillRect, hDC, addr [xsi].SpecRect, hBrush
  invoke DeleteObject, hBrush

  invoke SetBkMode, hDC, TRANSPARENT
  invoke SelectObject, hDC, $invoke(GetStockObject, DEFAULT_GUI_FONT)
  mov hPenGrid, $invoke(CreatePen, PS_SOLID, 1, $RGB(52,52,64))
  mov hPenCurve, $invoke(CreatePen, PS_SOLID, 1, $RGB(100,230,130))
  mov hPenSig, $invoke(CreatePen, PS_SOLID, 1, $RGB(100,170,255))
  invoke SelectObject, hDC, hPenGrid
  mov hOldPen, xax
  invoke SetTextColor, hDC, $RGB(170,170,180)

  ;Spectrum grid: dB lines with labels on the left
  xor ebx, ebx
  .repeat
    mov dValue, ebx
    fild dValue
    fchs
    fstp REAL4 ptr dPos                                 ;-dB as REAL4
    invoke DbToY, REAL4 ptr dPos, addr [xsi].SpecRect
    mov dPos, eax
    invoke MoveToEx, hDC, [xsi].SpecRect.left, dPos, NULL
    invoke LineTo, hDC, [xsi].SpecRect.right, dPos
    mov eax, dPos
    sub eax, 8
    mov Rct.top, eax
    add eax, 16
    mov Rct.bottom, eax
    mov Rct.left, 0
    mov eax, [xsi].SpecRect.left
    sub eax, 6
    mov Rct.right, eax
    mov eax, ebx
    neg eax
    invoke wsprintf, addr cText, $OfsCStr("%d dB"), eax
    invoke DrawText, hDC, addr cText, -1, addr Rct, DT_RIGHT or DT_VCENTER or DT_SINGLELINE
    add ebx, DB_STEP
  .until ebx > DB_RANGE

  ;Frequency lines with labels below the spectrum
  mov eax, [xsi].SpecRect.right
  sub eax, [xsi].SpecRect.left
  mov dValue, eax                                       ;Plot width
  xor ebx, ebx
  .repeat
    invoke MulDiv, ebx, dValue, SAMPLE_RATE/2
    add eax, [xsi].SpecRect.left
    mov dPos, eax
    invoke MoveToEx, hDC, dPos, [xsi].SpecRect.top, NULL
    invoke LineTo, hDC, dPos, [xsi].SpecRect.bottom
    mov eax, dPos
    sub eax, 40
    mov Rct.left, eax
    add eax, 80
    mov Rct.right, eax
    mov eax, [xsi].SpecRect.bottom
    add eax, 4
    mov Rct.top, eax
    add eax, 16
    mov Rct.bottom, eax
    mov eax, ebx
    xor edx, edx
    mov ecx, 1000
    div ecx
    invoke wsprintf, addr cText, $OfsCStr("%u kHz"), eax
    invoke DrawText, hDC, addr cText, -1, addr Rct, DT_CENTER or DT_TOP or DT_SINGLELINE
    add ebx, FREQ_STEP
  .until ebx > SAMPLE_RATE/2

  ;Signal zero line
  mov eax, [xsi].SigRect.top
  add eax, [xsi].SigRect.bottom
  shr eax, 1
  mov dMid, eax
  invoke MoveToEx, hDC, [xsi].SigRect.left, dMid, NULL
  invoke LineTo, hDC, [xsi].SigRect.right, dMid

  .if [xsi].bComputed != FALSE && [xsi].pPoints != NULL && [xsi].dCols != 0
    ;Spectrum curve
    mov xdi, [xsi].pPoints
    mov xbx, [xsi].pCols
    xor eax, eax
    .while eax < [xsi].dCols
      mov dPos, eax
      add eax, [xsi].SpecRect.left
      mov [xdi].POINT.x, eax
      mov ecx, dPos
      invoke DbToY, REAL4 ptr [xbx + sizeof(REAL4)*xcx], addr [xsi].SpecRect
      mov [xdi].POINT.y, eax
      add xdi, sizeof(POINT)
      mov eax, dPos
      inc eax
    .endw
    invoke SelectObject, hDC, hPenCurve
    invoke Polyline, hDC, [xsi].pPoints, [xsi].dCols

    ;First samples of the signal, full scale = 1.4
    mov eax, [xsi].SigRect.bottom
    sub eax, [xsi].SigRect.top
    shr eax, 1
    mov dHalfH, eax
    mov eax, [xsi].dCols
    .if eax > [xsi].dAllocN
      mov eax, [xsi].dAllocN
    .endif
    mov dCount, eax
    mov xdi, [xsi].pPoints
    mov xbx, [xsi].pSig
    xor ecx, ecx
    .while ecx < dCount
      mov eax, ecx
      add eax, [xsi].SigRect.left
      mov [xdi].POINT.x, eax
      fld REAL4 ptr [xbx + sizeof(REAL4)*xcx]
      fimul dHalfH
      fdiv $CReal8(1.4)
      fistp dPos
      mov eax, dMid
      sub eax, dPos
      mov [xdi].POINT.y, eax
      add xdi, sizeof(POINT)
      inc ecx
    .endw
    invoke SelectObject, hDC, hPenSig
    invoke Polyline, hDC, [xsi].pPoints, dCount
  .endif
  invoke SelectObject, hDC, hOldPen
  invoke DeleteObject, hPenGrid
  invoke DeleteObject, hPenCurve
  invoke DeleteObject, hPenSig

  ;Texts
  invoke SetTextColor, hDC, $RGB(230,230,230)
  invoke TextOut, hDC, 12, 8, addr [xsi].cInfo, $32($invoke(StrLength, addr [xsi].cInfo))
  invoke SetTextColor, hDC, $RGB(170,170,180)
  invoke wsprintf, addr cText, $OfsCStr("Signal, first %u samples"), [xsi].dCols
  mov eax, [xsi].SigRect.top
  add eax, 2
  mov dPos, eax
  mov eax, [xsi].SigRect.left
  add eax, 6
  mov dValue, eax
  invoke TextOut, hDC, dValue, dPos, addr cText, $32($invoke(StrLength, addr cText))
  mov xax, $OfsCStr("off")
  .if [xsi].bNoise != FALSE
    mov xax, $OfsCStr("-60 dB")
  .endif
  mov pNoise, xax
  invoke wsprintf, addr cText, $OfsCStr("Spectrum    Tones: 440 Hz 0 dB, 1 kHz -10.5 dB, ", \
                                        "5 kHz -26 dB, 12.345 kHz -54 dB    Noise: %s"), pNoise
  mov eax, [xsi].SpecRect.top
  sub eax, 18
  mov dPos, eax
  invoke TextOut, hDC, [xsi].SpecRect.left, dPos, addr cText, $32($invoke(StrLength, addr cText))
  mov eax, [xsi].Dib.dHeight
  sub eax, 20
  mov dPos, eax
  mov xbx, $OfsCStr("+/-: FFT size    Space: new noise    N: noise on/off    Esc: exit")
  invoke TextOut, hDC, 12, dPos, xbx, $32($invoke(StrLength, xbx))
  .if [xsi].bCudaFailed != FALSE
    mov Rct.left, 0
    mov Rct.top, 0
    m2m Rct.right, [xsi].Dib.dWidth, eax
    m2m Rct.bottom, [xsi].Dib.dHeight, eax
    invoke SetTextColor, hDC, $RGB(255,96,96)
    invoke DrawText, hDC, addr [xsi].cError, -1, addr Rct, DT_CENTER or DT_VCENTER or DT_WORDBREAK
  .endif
  invoke GdiFlush
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Init
; Purpose:    Load the kernels, create the main window and compute the first spectrum.
; Arguments:  None.
; Return:     Nothing.

Method Application.Init, uses xsi
  local Rct:RECT

  SetObject xsi
  ACall xsi.Init
  invoke QueryPerformanceFrequency, offset qCpuFreq
  OCall [xsi].Cuda::CudaContext.Init, xsi, 0
  OCall [xsi].Cuda::CudaContext.LoadModule, $OfsCStr("FFT")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncSignal, $OfsCStrA("make_signal")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncPrepare, $OfsCStrA("fft_prepare")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncStage, $OfsCStrA("fft_stage")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncDb, $OfsCStrA("fft_db")
  OCall [xsi].Cuda::CudaContext.GetFunction, addr [xsi].hFuncCols, $OfsCStrA("spectrum_columns")
  .if eax != CUDA_SUCCESS
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
  .endif

  mov Rct.left, 0
  mov Rct.top, 0
  mov Rct.right, 1100
  mov Rct.bottom, 680
  invoke AdjustWindowRectEx, addr Rct, APPSTYLE, FALSE, APPEXSTYLE
  mov eax, Rct.right
  sub eax, Rct.left
  mov Rct.right, eax
  mov eax, Rct.bottom
  sub eax, Rct.top
  mov Rct.bottom, eax
  invoke CreateWindowEx, APPEXSTYLE, offset szFftClass, offset szAppTitle, APPSTYLE, \
                         CW_USEDEFAULT, CW_USEDEFAULT, Rct.right, Rct.bottom, \
                         NULL, NULL, hInstance, pSelf
  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL
  invoke UpdateWindow, [xsi].hWnd
  OCall xsi.Compute
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Layout
; Purpose:    Compute the plot rectangles from the client size.
; Arguments:  None.
; Return:     Nothing.

Method Application.Layout, uses xsi
  SetObject xsi
  mov [xsi].SigRect.left, 60
  mov [xsi].SpecRect.left, 60
  mov eax, [xsi].Dib.dWidth
  sub eax, 24
  .if SDWORD ptr eax < 61
    mov eax, 61
  .endif
  mov [xsi].SigRect.right, eax
  mov [xsi].SpecRect.right, eax
  mov [xsi].SigRect.top, 30
  mov eax, [xsi].Dib.dHeight
  sub eax, 30 + 70
  .if SDWORD ptr eax < 40
    mov eax, 40
  .endif
  shr eax, 2
  add eax, 30
  mov [xsi].SigRect.bottom, eax
  add eax, 26
  mov [xsi].SpecRect.top, eax
  mov eax, [xsi].Dib.dHeight
  sub eax, 46
  .if SDWORD ptr eax <= [xsi].SpecRect.top
    mov eax, [xsi].SpecRect.top
    inc eax
  .endif
  mov [xsi].SpecRect.bottom, eax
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
; Purpose:    + / - = FFT size, Space = new noise, N = noise on/off, Esc = exit.
; Arguments:  Arg1: Virtual key code.
;             Arg2: Key data.
; Return:     eax = Zero.

Method Application.OnKeyDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if eax == VK_ADD || eax == VK_OEM_PLUS
    .if [xsi].dLogN >= LOGN_MAX
      xor eax, eax
      ExitMethod
    .endif
    inc [xsi].dLogN
  .elseif eax == VK_SUBTRACT || eax == VK_OEM_MINUS
    .if [xsi].dLogN <= LOGN_MIN
      xor eax, eax
      ExitMethod
    .endif
    dec [xsi].dLogN
  .elseif eax == VK_SPACE
    inc [xsi].dSeed
  .elseif eax == 'N'
    xor [xsi].bNoise, TRUE
  .elseif eax == VK_ESCAPE
    invoke SendMessage, [xsi].hWnd, WM_CLOSE, 0, 0
    xor eax, eax
    ExitMethod
  .else
    xor eax, eax
    ExitMethod
  .endif
  OCall xsi.Compute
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
; Purpose:    Resize the back buffer, compute the spectrum columns again and redraw.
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
    OCall xsi.Layout
    OCall xsi.UpdateColumns
    OCall xsi.Draw
    invoke InvalidateRect, [xsi].hWnd, NULL, FALSE
  .endif
  xor eax, eax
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
  c2m WC.lpszClassName, offset szFftClass, xax
  mov WC.hIcon, $invoke(LoadIcon, hInstance, $OfsCStr("ICON_APP"))
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm
  invoke RegisterClassEx, addr WC
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.UpdateColumns
; Purpose:    Compute the peak dB value of every screen column of the spectrum plot on the GPU.
; Arguments:  None.
; Return:     Nothing.

Method Application.UpdateColumns, uses xbx xsi
  local Params[4]:POINTER, dWidth:DWORD, dBins:DWORD, dBlocks:DWORD

  SetObject xsi
  mov [xsi].dCols, 0
  .if [xsi].bComputed == FALSE || [xsi].bCudaFailed != FALSE
    ExitMethod
  .endif
  mov eax, [xsi].SpecRect.right
  sub eax, [xsi].SpecRect.left
  .if SDWORD ptr eax <= 0
    ExitMethod
  .endif
  mov dWidth, eax
  .if eax > [xsi].dAllocCols
    mov [xsi].dAllocCols, 0
    OCall [xsi].Cuda::CudaContext.Free, addr [xsi].DevCols
    .if [xsi].pCols != NULL
      invoke HeapFree, $invoke(GetProcessHeap), 0, [xsi].pCols
    .endif
    .if [xsi].pPoints != NULL
      invoke HeapFree, $invoke(GetProcessHeap), 0, [xsi].pPoints
    .endif
    mov ebx, dWidth
    shl ebx, 2
    mov [xsi].pCols, $invoke(HeapAlloc, $invoke(GetProcessHeap), 0, xbx)
    shl ebx, 1
    mov [xsi].pPoints, $invoke(HeapAlloc, $invoke(GetProcessHeap), 0, xbx)
    .if [xsi].pCols == NULL || [xsi].pPoints == NULL
      ExitMethod
    .endif
    mov ebx, dWidth
    shl ebx, 2
    OCall [xsi].Cuda::CudaContext.Alloc, addr [xsi].DevCols, xbx
    m2m [xsi].dAllocCols, dWidth, eax
  .endif

  ;spectrum_columns(db, cols, bins, width)
  mov eax, [xsi].dAllocN
  shr eax, 1
  mov dBins, eax
  mov eax, dWidth
  add eax, THREADS - 1
  shr eax, 8
  mov dBlocks, eax
  lea xax, [xsi].DevDb
  mov Params[0*sizeof(POINTER)], xax
  lea xax, [xsi].DevCols
  mov Params[1*sizeof(POINTER)], xax
  lea xax, dBins
  mov Params[2*sizeof(POINTER)], xax
  lea xax, dWidth
  mov Params[3*sizeof(POINTER)], xax
  OCall [xsi].Cuda::CudaContext.Launch, [xsi].hFuncCols, dBlocks, 1, THREADS, 1, addr Params
  mov eax, dWidth
  shl eax, 2
  OCall [xsi].Cuda::CudaContext.CopyToHost, [xsi].pCols, addr [xsi].DevCols, xax
  .if eax == CUDA_SUCCESS
    m2m [xsi].dCols, dWidth, eax
  .else
    mov [xsi].bCudaFailed, TRUE
    OCall [xsi].Cuda::CudaContext.GetErrorText, addr [xsi].cError
  .endif
MethodEnd
