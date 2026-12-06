; ==================================================================================================
; Title:      CudaDriver.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    Minimal declarations of the CUDA driver API used by the ObjAsm CUDA demos.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             - Only the functions and constants used by the demos are declared. The _v2 entry
;               points are named explicitly, so this file does not depend on
;               CUDA_FORCE_API_VERSION and on Code\Inc\CUDA\cuda.inc.
;             - CUdeviceptr is pointer sized (32 bit in a 32 bit process, 64 bit in a 64 bit one).
;               The demos keep device pointers in DEVPTR (QWORD) variables that are zeroed before
;               use, so the kernels always get a 64 bit value, whatever the process bitness is.
;             - All kernels are compiled to 64 bit PTX (.address_size 64). The driver also runs
;               them in a 32 bit process.
; ==================================================================================================


CUresult      typedef DWORD
CUdevice      typedef DWORD
CUcontext     typedef POINTER
CUmodule      typedef POINTER
CUfunction    typedef POINTER
CUevent       typedef POINTER
CUstream      typedef POINTER
CUdeviceptr   typedef XWORD                             ;Pointer sized, see notes
DEVPTR        typedef QWORD                             ;Storage of a device pointer, see notes
PDEVPTR       typedef ptr DEVPTR

CUDA_SUCCESS                                          equ   0
CUDA_ERROR_NOT_INITIALIZED                            equ   3
CUDA_ERROR_NO_DEVICE                                  equ   100
CUDA_ERROR_NOT_FOUND                                  equ   500

CU_CTX_SCHED_AUTO                                     equ   0
CU_CTX_SCHED_SPIN                                     equ   1
CU_CTX_SCHED_YIELD                                    equ   2
CU_CTX_SCHED_BLOCKING_SYNC                            equ   4

CU_EVENT_DEFAULT                                      equ   0

CU_DEVICE_ATTRIBUTE_MAX_THREADS_PER_BLOCK             equ   1
CU_DEVICE_ATTRIBUTE_MAX_BLOCK_DIM_X                   equ   2
CU_DEVICE_ATTRIBUTE_MAX_BLOCK_DIM_Y                   equ   3
CU_DEVICE_ATTRIBUTE_MAX_BLOCK_DIM_Z                   equ   4
CU_DEVICE_ATTRIBUTE_MAX_GRID_DIM_X                    equ   5
CU_DEVICE_ATTRIBUTE_MAX_GRID_DIM_Y                    equ   6
CU_DEVICE_ATTRIBUTE_MAX_GRID_DIM_Z                    equ   7
CU_DEVICE_ATTRIBUTE_MAX_SHARED_MEMORY_PER_BLOCK       equ   8
CU_DEVICE_ATTRIBUTE_TOTAL_CONSTANT_MEMORY             equ   9
CU_DEVICE_ATTRIBUTE_WARP_SIZE                         equ   10
CU_DEVICE_ATTRIBUTE_MAX_REGISTERS_PER_BLOCK           equ   12
CU_DEVICE_ATTRIBUTE_CLOCK_RATE                        equ   13
CU_DEVICE_ATTRIBUTE_MULTIPROCESSOR_COUNT              equ   16
CU_DEVICE_ATTRIBUTE_KERNEL_EXEC_TIMEOUT               equ   17
CU_DEVICE_ATTRIBUTE_INTEGRATED                        equ   18
CU_DEVICE_ATTRIBUTE_CAN_MAP_HOST_MEMORY               equ   19
CU_DEVICE_ATTRIBUTE_CONCURRENT_KERNELS                equ   31
CU_DEVICE_ATTRIBUTE_ECC_ENABLED                       equ   32
CU_DEVICE_ATTRIBUTE_PCI_BUS_ID                        equ   33
CU_DEVICE_ATTRIBUTE_PCI_DEVICE_ID                     equ   34
CU_DEVICE_ATTRIBUTE_TCC_DRIVER                        equ   35
CU_DEVICE_ATTRIBUTE_MEMORY_CLOCK_RATE                 equ   36
CU_DEVICE_ATTRIBUTE_GLOBAL_MEMORY_BUS_WIDTH           equ   37
CU_DEVICE_ATTRIBUTE_L2_CACHE_SIZE                     equ   38
CU_DEVICE_ATTRIBUTE_MAX_THREADS_PER_MULTIPROCESSOR    equ   39
CU_DEVICE_ATTRIBUTE_ASYNC_ENGINE_COUNT                equ   40
CU_DEVICE_ATTRIBUTE_UNIFIED_ADDRESSING                equ   41
CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MAJOR          equ   75
CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MINOR          equ   76
CU_DEVICE_ATTRIBUTE_MAX_SHARED_MEMORY_PER_MULTIPROCESSOR  equ   81
CU_DEVICE_ATTRIBUTE_MAX_REGISTERS_PER_MULTIPROCESSOR  equ   82
CU_DEVICE_ATTRIBUTE_SINGLE_TO_DOUBLE_PRECISION_PERF_RATIO equ   87

;Initialization, version and errors
cuInit                  proto :DWORD
cuDriverGetVersion      proto :ptr DWORD
cuGetErrorString        proto :CUresult, :ptr PSTRINGA
cuGetErrorName          proto :CUresult, :ptr PSTRINGA

;Devices
cuDeviceGetCount        proto :ptr DWORD
cuDeviceGet             proto :ptr CUdevice, :DWORD
cuDeviceGetName         proto :PSTRINGA, :DWORD, :CUdevice
cuDeviceGetAttribute    proto :ptr DWORD, :DWORD, :CUdevice
cuDeviceTotalMem_v2     proto :ptr XWORD, :CUdevice

;Contexts
cuCtxCreate_v2          proto :ptr CUcontext, :DWORD, :CUdevice
cuCtxDestroy_v2         proto :CUcontext
cuCtxSynchronize        proto

;Memory
cuMemGetInfo_v2         proto :ptr XWORD, :ptr XWORD
cuMemAlloc_v2           proto :ptr CUdeviceptr, :XWORD
cuMemFree_v2            proto :CUdeviceptr
cuMemAllocHost_v2       proto :ptr POINTER, :XWORD
cuMemFreeHost           proto :POINTER
cuMemcpyHtoD_v2         proto :CUdeviceptr, :POINTER, :XWORD
cuMemcpyDtoH_v2         proto :POINTER, :CUdeviceptr, :XWORD
cuMemsetD32_v2          proto :CUdeviceptr, :DWORD, :XWORD

;Modules and execution
cuModuleLoadData        proto :ptr CUmodule, :POINTER
cuModuleUnload          proto :CUmodule
cuModuleGetFunction     proto :ptr CUfunction, :CUmodule, :PSTRINGA
cuLaunchKernel          proto :CUfunction, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, \
                              :DWORD, :CUstream, :ptr POINTER, :ptr POINTER

;Events
cuEventCreate           proto :ptr CUevent, :DWORD
cuEventRecord           proto :CUevent, :CUstream
cuEventSynchronize      proto :CUevent
cuEventElapsedTime      proto :ptr REAL4, :CUevent, :CUevent
cuEventDestroy_v2       proto :CUevent

% includelib &LibPath&CUDA\cuda.lib
