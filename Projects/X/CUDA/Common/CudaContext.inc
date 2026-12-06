; ==================================================================================================
; Title:      CudaContext.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm CUDA context object used by the CUDA demos.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             - Include CudaDriver.inc before this file and load it with
;               "MakeObjects ..\Common\CudaContext" (the backslash skips the object path).
;             - Error handling: the first failing CUDA call is remembered in dResult and
;               pFailedFunc. Every following method does nothing and returns that result, so a
;               whole sequence of calls can be checked once at its end. Free, Done and the event
;               cleanup always run. ErrorClear resets the stored error.
;             - Device pointers are passed by reference (-> DEVPTR), see CudaDriver.inc.
; ==================================================================================================


CUDA_MAX_MODULES    equ   8

; --------------------------------------------------------------------------------------------------
; Object:     CudaContext
; Purpose:    Own a CUDA context on one device, load PTX modules from resources, manage device
;             memory, launch kernels and time them with CUDA events.

Object CudaContext,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, DWORD      ;-> Owner, Device ordinal
  RedefineMethod    ErrorClear

  VirtualMethod     Alloc,          PDEVPTR, XWORD      ;-> DEVPTR, Byte count
  VirtualMethod     Free,           PDEVPTR             ;-> DEVPTR
  VirtualMethod     Fill32,         PDEVPTR, DWORD, XWORD ;-> DEVPTR, Value, DWORD count
  VirtualMethod     CopyToDevice,   PDEVPTR, POINTER, XWORD ;-> DEVPTR, -> Host, Byte count
  VirtualMethod     CopyToHost,     POINTER, PDEVPTR, XWORD ;-> Host, -> DEVPTR, Byte count
  VirtualMethod     LoadModule,     PSTRING             ;-> PTX resource name
  VirtualMethod     GetFunction,    POINTER, PSTRINGA   ;-> CUfunction, -> ANSI kernel name
  VirtualMethod     Launch,         CUfunction, DWORD, DWORD, DWORD, DWORD, POINTER
  VirtualMethod     Synchronize
  VirtualMethod     TimerStart
  VirtualMethod     TimerStop
  VirtualMethod     Check,          DWORD, PSTRING      ;CUresult, -> Function name
  VirtualMethod     GetErrorText,   PSTRING             ;-> Buffer (at least 512 CHRs)

  DefineVariable    hDevice,        CUdevice,   0
  DefineVariable    hContext,       CUcontext,  0
  DefineVariable    hEvtStart,      CUevent,    0
  DefineVariable    hEvtStop,       CUevent,    0
  DefineVariable    dResult,        CUresult,   CUDA_SUCCESS
  DefineVariable    pFailedFunc,    PSTRING,    NULL
  DefineVariable    r4ElapsedMs,    REAL4,      0.0     ;Result of TimerStop
  DefineVariable    dModuleCount,   DWORD,      0
  DefineVariable    hModules,       CUmodule,   CUDA_MAX_MODULES dup(0)
ObjectEnd


; ==================================================================================================

if IMPLEMENT

; --------------------------------------------------------------------------------------------------
; Procedure:  CudaReal4ToInt
; Purpose:    Return a REAL4 value multiplied by a scale factor and rounded to an integer.
; Arguments:  Arg1: Value.
;             Arg2: Scale factor.
; Return:     eax = Rounded result.

CudaReal4ToInt proc r4Value:REAL4, r4Scale:REAL4
  local dResult:DWORD

  fld r4Value
  fmul r4Scale
  fistp dResult
  mov eax, dResult
  ret
CudaReal4ToInt endp

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.Alloc
; Purpose:    Allocate device memory.
; Arguments:  Arg1: -> DEVPTR that receives the device address. It is zeroed first.
;             Arg2: Byte count.
; Return:     eax = CUresult.

Method CudaContext.Alloc, uses xsi, pDevPtr:PDEVPTR, xSize:XWORD
  SetObject xsi
  mov xcx, pDevPtr
  mov DWORD ptr [xcx], 0
  mov DWORD ptr [xcx + 4], 0
  .if [xsi].dResult == CUDA_SUCCESS
    invoke cuMemAlloc_v2, pDevPtr, xSize
    OCall xsi.Check, eax, $OfsCStr("cuMemAlloc")
  .else
    mov eax, [xsi].dResult
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.Check
; Purpose:    Remember the first failing CUDA result.
; Arguments:  Arg1: CUresult of the last call.
;             Arg2: -> Name of the function that returned it.
; Return:     eax = Stored result (the first error or CUDA_SUCCESS).

Method CudaContext.Check,, dResult:DWORD, pFuncName:PSTRING
  SetObject xcx
  mov eax, dResult
  .if eax != CUDA_SUCCESS && [xcx].dResult == CUDA_SUCCESS
    mov [xcx].dResult, eax
    m2m [xcx].pFailedFunc, pFuncName, xdx
  .endif
  mov eax, [xcx].dResult
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.CopyToDevice
; Purpose:    Copy host memory to device memory.
; Arguments:  Arg1: -> DEVPTR (destination).
;             Arg2: -> Host memory (source).
;             Arg3: Byte count.
; Return:     eax = CUresult.

Method CudaContext.CopyToDevice, uses xsi, pDevPtr:PDEVPTR, pHost:POINTER, xSize:XWORD
  SetObject xsi
  .if [xsi].dResult == CUDA_SUCCESS
    mov xax, pDevPtr
    mov xax, XWORD ptr [xax]
    invoke cuMemcpyHtoD_v2, xax, pHost, xSize
    OCall xsi.Check, eax, $OfsCStr("cuMemcpyHtoD")
  .else
    mov eax, [xsi].dResult
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.CopyToHost
; Purpose:    Copy device memory to host memory.
; Arguments:  Arg1: -> Host memory (destination).
;             Arg2: -> DEVPTR (source).
;             Arg3: Byte count.
; Return:     eax = CUresult.

Method CudaContext.CopyToHost, uses xsi, pHost:POINTER, pDevPtr:PDEVPTR, xSize:XWORD
  SetObject xsi
  .if [xsi].dResult == CUDA_SUCCESS
    mov xax, pDevPtr
    mov xax, XWORD ptr [xax]
    invoke cuMemcpyDtoH_v2, pHost, xax, xSize
    OCall xsi.Check, eax, $OfsCStr("cuMemcpyDtoH")
  .else
    mov eax, [xsi].dResult
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.Done
; Purpose:    Release the events and destroy the context. Destroying the context also releases
;             its modules and all device memory that was not freed.
; Arguments:  None.
; Return:     Nothing.

Method CudaContext.Done, uses xsi
  SetObject xsi
  .if [xsi].hEvtStart != 0
    invoke cuEventDestroy_v2, [xsi].hEvtStart
    mov [xsi].hEvtStart, 0
  .endif
  .if [xsi].hEvtStop != 0
    invoke cuEventDestroy_v2, [xsi].hEvtStop
    mov [xsi].hEvtStop, 0
  .endif
  .if [xsi].hContext != 0
    invoke cuCtxDestroy_v2, [xsi].hContext
    mov [xsi].hContext, 0
  .endif
  mov [xsi].dModuleCount, 0
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.ErrorClear
; Purpose:    Forget the stored CUDA error, so that the following calls run again.
; Arguments:  None.
; Return:     Nothing.

Method CudaContext.ErrorClear, uses xsi
  SetObject xsi
  mov [xsi].dResult, CUDA_SUCCESS
  mov [xsi].pFailedFunc, NULL
  ACall xsi.ErrorClear
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.Fill32
; Purpose:    Set device memory to a DWORD value.
; Arguments:  Arg1: -> DEVPTR.
;             Arg2: Value.
;             Arg3: Number of DWORDs.
; Return:     eax = CUresult.

Method CudaContext.Fill32, uses xsi, pDevPtr:PDEVPTR, dValue:DWORD, xCount:XWORD
  SetObject xsi
  .if [xsi].dResult == CUDA_SUCCESS
    mov xax, pDevPtr
    mov xax, XWORD ptr [xax]
    invoke cuMemsetD32_v2, xax, dValue, xCount
    OCall xsi.Check, eax, $OfsCStr("cuMemsetD32")
  .else
    mov eax, [xsi].dResult
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.Free
; Purpose:    Free device memory and zero the DEVPTR. A zero DEVPTR is ignored.
; Arguments:  Arg1: -> DEVPTR.
; Return:     Nothing.

Method CudaContext.Free, uses xbx, pDevPtr:PDEVPTR
  mov xbx, pDevPtr
  mov eax, DWORD ptr [xbx]
  or eax, DWORD ptr [xbx + 4]
  .if eax != 0
    invoke cuMemFree_v2, XWORD ptr [xbx]
    mov DWORD ptr [xbx], 0
    mov DWORD ptr [xbx + 4], 0
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.GetErrorText
; Purpose:    Describe the stored error.
; Arguments:  Arg1: -> Buffer of at least 512 CHRs.
; Return:     Nothing.

Method CudaContext.GetErrorText, uses xsi, pBuffer:PSTRING
  local pErrName:PSTRINGA, pErrStr:PSTRINGA, pFuncName:PSTRING

  SetObject xsi
  mov xax, $OfsCStrA("?")
  mov pErrName, xax
  mov pErrStr, xax
  invoke cuGetErrorName, [xsi].dResult, addr pErrName
  invoke cuGetErrorString, [xsi].dResult, addr pErrStr
  mov xax, [xsi].pFailedFunc
  .if xax == NULL
    mov xax, $OfsCStr("CUDA")
  .endif
  mov pFuncName, xax
  invoke wsprintf, pBuffer, $OfsCStr("%s failed with error %u (%hs):", 13, 10, "%hs"), \
                   pFuncName, [xsi].dResult, pErrName, pErrStr
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.GetFunction
; Purpose:    Find a kernel in the loaded modules.
; Arguments:  Arg1: -> CUfunction that receives the kernel handle.
;             Arg2: -> ANSI kernel name (extern "C" name).
; Return:     eax = CUresult.

Method CudaContext.GetFunction, uses xbx xdi xsi, pFunction:POINTER, pNameA:PSTRINGA
  SetObject xsi
  mov xax, pFunction
  mov POINTER ptr [xax], 0
  .if [xsi].dResult == CUDA_SUCCESS
    mov eax, CUDA_ERROR_NOT_FOUND
    xor ebx, ebx
    lea xdi, [xsi].hModules
    .while ebx < [xsi].dModuleCount
      invoke cuModuleGetFunction, pFunction, POINTER ptr [xdi + sizeof(POINTER)*xbx], pNameA
      .break .if eax == CUDA_SUCCESS
      inc ebx
    .endw
    OCall xsi.Check, eax, $OfsCStr("cuModuleGetFunction")
  .else
    mov eax, [xsi].dResult
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.Init
; Purpose:    Initialize the driver and create a context on a device.
; Arguments:  Arg1: -> Owner object.
;             Arg2: Device ordinal (0 = first CUDA device).
; Return:     eax = CUresult.

Method CudaContext.Init, uses xsi, pOwner:POINTER, dOrdinal:DWORD
  SetObject xsi
  ACall xsi.Init, pOwner
  invoke cuInit, 0
  OCall xsi.Check, eax, $OfsCStr("cuInit")
  .if eax == CUDA_SUCCESS
    invoke cuDeviceGet, addr [xsi].hDevice, dOrdinal
    OCall xsi.Check, eax, $OfsCStr("cuDeviceGet")
  .endif
  .if eax == CUDA_SUCCESS
    invoke cuCtxCreate_v2, addr [xsi].hContext, CU_CTX_SCHED_BLOCKING_SYNC, [xsi].hDevice
    OCall xsi.Check, eax, $OfsCStr("cuCtxCreate")
  .endif
  .if eax == CUDA_SUCCESS
    invoke cuEventCreate, addr [xsi].hEvtStart, CU_EVENT_DEFAULT
    OCall xsi.Check, eax, $OfsCStr("cuEventCreate")
  .endif
  .if eax == CUDA_SUCCESS
    invoke cuEventCreate, addr [xsi].hEvtStop, CU_EVENT_DEFAULT
    OCall xsi.Check, eax, $OfsCStr("cuEventCreate")
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.Launch
; Purpose:    Launch a kernel on a 2D grid of 2D blocks. The launch is asynchronous.
; Arguments:  Arg1: Kernel handle.
;             Arg2: Grid width in blocks.
;             Arg3: Grid height in blocks.
;             Arg4: Block width in threads.
;             Arg5: Block height in threads.
;             Arg6: -> Array of pointers to the kernel arguments.
; Return:     eax = CUresult.

Method CudaContext.Launch, uses xsi, hFunction:CUfunction, dGridX:DWORD, dGridY:DWORD, \
                                     dBlockX:DWORD, dBlockY:DWORD, pParams:POINTER
  SetObject xsi
  .if [xsi].dResult == CUDA_SUCCESS
    invoke cuLaunchKernel, hFunction, dGridX, dGridY, 1, dBlockX, dBlockY, 1, 0, 0, pParams, NULL
    OCall xsi.Check, eax, $OfsCStr("cuLaunchKernel")
  .else
    mov eax, [xsi].dResult
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.LoadModule
; Purpose:    Load a PTX module from a resource of type "PTX". The text is copied to a zero
;             terminated buffer, since a resource is not zero terminated.
; Arguments:  Arg1: -> Resource name.
; Return:     eax = CUresult.

Method CudaContext.LoadModule, uses xbx xdi xsi, pResName:PSTRING
  local hRes:HRSRC, dSize:DWORD, hModule:CUmodule, dCuResult:DWORD

  SetObject xsi
  .if [xsi].dResult != CUDA_SUCCESS
    mov eax, [xsi].dResult
    ExitMethod
  .endif
  mov dCuResult, CUDA_ERROR_NOT_FOUND
  .if [xsi].dModuleCount < CUDA_MAX_MODULES
    invoke FindResource, hInstance, pResName, $OfsCStr("PTX")
    .if xax != 0
      mov hRes, xax
      mov dSize, $32($invoke(SizeofResource, hInstance, hRes))
      invoke LoadResource, hInstance, hRes
      .if xax != 0
        invoke LockResource, xax
        mov xbx, xax
        mov edi, dSize
        inc edi
        invoke HeapAlloc, $invoke(GetProcessHeap), HEAP_ZERO_MEMORY, xdi
        .if xax != NULL
          mov xdi, xax
          invoke MemClone, xdi, xbx, dSize
          invoke cuModuleLoadData, addr hModule, xdi
          mov dCuResult, eax
          invoke HeapFree, $invoke(GetProcessHeap), 0, xdi
          .if dCuResult == CUDA_SUCCESS
            mov ecx, [xsi].dModuleCount
            lea xax, [xsi].hModules
            mov xdx, hModule
            mov POINTER ptr [xax + sizeof(POINTER)*xcx], xdx
            inc [xsi].dModuleCount
          .endif
        .endif
      .endif
    .endif
  .endif
  OCall xsi.Check, dCuResult, $OfsCStr("cuModuleLoadData")
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.Synchronize
; Purpose:    Wait until the device has finished all work.
; Arguments:  None.
; Return:     eax = CUresult.

Method CudaContext.Synchronize, uses xsi
  SetObject xsi
  .if [xsi].dResult == CUDA_SUCCESS
    invoke cuCtxSynchronize
    OCall xsi.Check, eax, $OfsCStr("cuCtxSynchronize")
  .else
    mov eax, [xsi].dResult
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.TimerStart
; Purpose:    Record the start event of a GPU time measurement.
; Arguments:  None.
; Return:     eax = CUresult.

Method CudaContext.TimerStart, uses xsi
  SetObject xsi
  .if [xsi].dResult == CUDA_SUCCESS
    invoke cuEventRecord, [xsi].hEvtStart, 0
    OCall xsi.Check, eax, $OfsCStr("cuEventRecord")
  .else
    mov eax, [xsi].dResult
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     CudaContext.TimerStop
; Purpose:    Record the stop event, wait for it and store the GPU time since TimerStart in
;             r4ElapsedMs (milliseconds).
; Arguments:  None.
; Return:     eax = CUresult.

Method CudaContext.TimerStop, uses xsi
  SetObject xsi
  .if [xsi].dResult == CUDA_SUCCESS
    invoke cuEventRecord, [xsi].hEvtStop, 0
    OCall xsi.Check, eax, $OfsCStr("cuEventRecord")
    .if eax == CUDA_SUCCESS
      invoke cuEventSynchronize, [xsi].hEvtStop
      OCall xsi.Check, eax, $OfsCStr("cuEventSynchronize")
    .endif
    .if eax == CUDA_SUCCESS
      invoke cuEventElapsedTime, addr [xsi].r4ElapsedMs, [xsi].hEvtStart, [xsi].hEvtStop
      OCall xsi.Check, eax, $OfsCStr("cuEventElapsedTime")
    .endif
  .else
    mov eax, [xsi].dResult
  .endif
MethodEnd

endif
