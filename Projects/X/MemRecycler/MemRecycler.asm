; ==================================================================================================
; Title:      MemRecycler.asm
; Author:     G. Friedrich
; Version:    1.1.0
; Purpose:    ObjAsm MemRecycler demo. Compares the DataPool object with the process heap.
; Notes:      Version 1.0.0, July 2006
;               - Initial release.
;             Version 1.1.0, December 2026
;               - DataPool double free check (DEBUG) disabled to keep the timing fair.
;               - Recycling phase added (free and reallocate every second item).
;               - Same item alignment as HeapAlloc, no HEAP_NO_SERIALIZE on the process heap.
;               - Tick counts kept in memory instead of on the FPU stack across calls.
;               - Allocation failures checked, objects finalized.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc
SysSetup OOP, NUI64, ANSI_STRING, CPU(SSE2, FPU), DEBUG(WND)

% include &MacPath&fMath.inc                            ;Include coprocessor math macros
% include &MacPath&StringF.inc                          ;Formatted string macros (WriteF)
% include &MacPath&SDLL.inc                             ;List macros for DataPool

DPL_CHECK_FREE = FALSE                                  ;Disable the DataPool double free check. In
                                                        ;  DEBUG mode it walks the free item list on
                                                        ;  each FreeItem call and would dominate the
                                                        ;  measured time.

MakeObjects Primer, Stream
MakeObjects TickCounter, DataPool

ELEMENTS      = 50000                                   ;Number of items
DATASIZE      = 5                                       ;Item size in bytes
DATAALIGN     = 2*sizeof(POINTER)                       ;Same alignment as HeapAlloc returns
POOLCAPACITY  = 10000                                   ;Minimal number of items per DataPool blob

.erre ELEMENTS ge 2, <ELEMENTS must be at least 2>

start proc uses xbx xdi xsi
  local TC:$Obj(TickCounter), Pool:$Obj(DataPool)
  local pMemBlock:POINTER, qPoolTicks:QWORD, qHeapTicks:QWORD
  local dPoolFails:DWORD, dHeapFails:DWORD, cBuffer[ST0TOSTR_MAX_CHARS]:CHR

  SysInit

  DbgClearAll
  DbgWriteF,, "Number of elements = 各D, Data size = 各D, Alignment = 各D", ELEMENTS, DATASIZE, DATAALIGN

  New TC::TickCounter
  OCall TC::TickCounter.Init, NULL
  New Pool::DataPool
  OCall Pool::DataPool.Init, NULL, DATASIZE, POOLCAPACITY, DATAALIGN

  m2z dPoolFails
  m2z dHeapFails

  MemAlloc ELEMENTS*sizeof(POINTER)                     ;Item pointer table
  .if xax != NULL
    mov pMemBlock, xax

    ; ----------------------------------------------------------------------------------------------
    ;DataPool test
    OCall TC::TickCounter.Reset
    OCall TC::TickCounter.Start

    ;Allocate all items
    mov xdi, pMemBlock
    mov ebx, ELEMENTS
    .repeat
      OCall Pool::DataPool.NewItem
      mov [xdi], xax
      .if xax == NULL
        inc dPoolFails
      .endif
      add xdi, sizeof(POINTER)
      dec ebx
    .until ZERO?

    ;Free every second item...
    mov xdi, pMemBlock
    add xdi, sizeof(POINTER)
    mov ebx, ELEMENTS/2
    .repeat
      .if POINTER ptr [xdi] != NULL
        OCall Pool::DataPool.FreeItem, POINTER ptr [xdi]
      .endif
      add xdi, 2*sizeof(POINTER)
      dec ebx
    .until ZERO?

    ;...and allocate it again, reusing the freed items
    mov xdi, pMemBlock
    add xdi, sizeof(POINTER)
    mov ebx, ELEMENTS/2
    .repeat
      OCall Pool::DataPool.NewItem
      mov [xdi], xax
      .if xax == NULL
        inc dPoolFails
      .endif
      add xdi, 2*sizeof(POINTER)
      dec ebx
    .until ZERO?

    ;Free all items
    mov xdi, pMemBlock
    mov ebx, ELEMENTS
    .repeat
      .if POINTER ptr [xdi] != NULL
        OCall Pool::DataPool.FreeItem, POINTER ptr [xdi]
      .endif
      add xdi, sizeof(POINTER)
      dec ebx
    .until ZERO?

    OCall TC::TickCounter.Stop
    OCall TC::TickCounter.GetTicks
    if TARGET_BITNESS eq 32
      mov DWORD ptr qPoolTicks, eax
      mov DWORD ptr qPoolTicks[sizeof(DWORD)], edx
    else
      mov qPoolTicks, rax
    endif
    DbgWriteF,, "DataPool = 各Q CPU ticks", qPoolTicks

    ; ----------------------------------------------------------------------------------------------
    ;Process heap test
    OCall TC::TickCounter.Reset
    OCall TC::TickCounter.Start

    ;Allocate all items
    mov xdi, pMemBlock
    mov ebx, ELEMENTS
    .repeat
      MemAlloc DATASIZE
      mov [xdi], xax
      .if xax == NULL
        inc dHeapFails
      .endif
      add xdi, sizeof(POINTER)
      dec ebx
    .until ZERO?

    ;Free every second item...
    mov xdi, pMemBlock
    add xdi, sizeof(POINTER)
    mov ebx, ELEMENTS/2
    .repeat
      MemFree POINTER ptr [xdi], MEM_SAFE_FREE
      add xdi, 2*sizeof(POINTER)
      dec ebx
    .until ZERO?

    ;...and allocate it again
    mov xdi, pMemBlock
    add xdi, sizeof(POINTER)
    mov ebx, ELEMENTS/2
    .repeat
      MemAlloc DATASIZE
      mov [xdi], xax
      .if xax == NULL
        inc dHeapFails
      .endif
      add xdi, 2*sizeof(POINTER)
      dec ebx
    .until ZERO?

    ;Free all items
    mov xdi, pMemBlock
    mov ebx, ELEMENTS
    .repeat
      MemFree POINTER ptr [xdi], MEM_SAFE_FREE
      add xdi, sizeof(POINTER)
      dec ebx
    .until ZERO?

    OCall TC::TickCounter.Stop
    OCall TC::TickCounter.GetTicks
    if TARGET_BITNESS eq 32
      mov DWORD ptr qHeapTicks, eax
      mov DWORD ptr qHeapTicks[sizeof(DWORD)], edx
    else
      mov qHeapTicks, rax
    endif
    DbgWriteF,, "ProcHeap = 各Q CPU ticks", qHeapTicks

    MemFree pMemBlock

    ; ----------------------------------------------------------------------------------------------
    ;Results
    mov eax, dPoolFails
    or eax, dHeapFails
    .if !ZERO?
      DbgWriteF DbgColorError,, "Allocation failures: DataPool = 各D, ProcHeap = 各D", dPoolFails, dHeapFails
    .endif

    fild qHeapTicks                                     ;st(0) = heap ticks
    fild qPoolTicks                                     ;st(0) = pool ticks, st(1) = heap ticks
    fdivp st(1), st(0)                                  ;st(0) = heap ticks / pool ticks
    lea xsi, cBuffer
    invoke St0ToStr, xsi, 0, 5, f_NOR
    fUnload
    DbgWriteF DbgColorBlue,, "Performance ratio (ProcHeap/DataPool) = 吁T", xsi
  .else
    DbgWarning "MemRecycler - Not enough memory for the item pointer table"
  .endif

  OCall Pool::DataPool.Done
  OCall TC::TickCounter.Done

  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
