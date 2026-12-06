; ==================================================================================================
; Title:      MStr_Def.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    Definitions shared by the ObjMem MStr modules (MStr*.asm).
; Notes:      Version C.1.0, November 2026
;               - Split from MStrProcs.inc C.1.4 and MemBlock.inc C.1.1.
;             - The MStr macros come from MStr.inc (C.1.5), which needs the MemBlock definitions
;               first.
;             - Include it after ObjMemWin.cop, TARGET_STR_TYPE must already be set.
;             - Prototypes and the generic names (MStrCat, MStrMid, ...), which map to the A or W
;               procedure of the current TARGET_STR_TYPE, are declared in ObjMem.inc C.1.1.
;             - The MemBlock definitions are a copy of MemBlock.inc. Keep them in sync, or move
;               them into a definitions-only file that both include.
; ==================================================================================================


ifndef MEMBLOCK_HEADER_SIZE                             ;Not yet defined by MemBlock.inc

; MemBlock Flags
; The remaining bits are reserved for application-specific use
MBF_WRITABLE  equ BIT00
MBF_DYNAMIC   equ BIT01

MemBlockHeader struct
  wOffset   WORD  ?           ;Offset from the start of heap allocation to the start of the MemBlockHeader
  wFlags    WORD  ?           ;Flags
  dSize     DWORD ?           ;Payload size in bytes
  dUsed     DWORD ?           ;Payload usage (including ZTC) in bytes
MemBlockHeader ends
MEMBLOCK_HEADER_SIZE equ sizeof(MemBlockHeader)

MemBlock struct
  MemBlockHeader  <>
  bPayload  BYTE  0 dup(?)
MemBlock ends

; The heap allocation granularity is 8 for 32-bit applications and 16 for 64-bit applications.
; https://techcommunity.microsoft.com/t5/ask-the-performance-team/what-a-heap-of-part-one/ba-p/372424
HEAP_ALLOC_GRANULARITY = TARGET_BITNESS/4

; The heap allocation alignment is 8 for 32-bit applications and 16 for 64-bit applications.
HEAP_ALLOC_ALIGNMENT = TARGET_BITNESS/4

; For heap allocations, padding bytes are required to control payload alignment.
; This value can be changed according to the requirements of the architecture, such as SSE or AVX.
; Static MemBlocks (MStrA/MStrW) require segments aligned to at least this value.
MEMBLOCK_PAYLOAD_ALIGNMENT = 16                 ;SSE architecture, para alignment
MEMBLOCK_PAYLOAD_GRANULARITY = 16*sizeof(CHR)   ;At least 128-bit for XMM register access

; Largest payload size accepted by MemBlockAlloc (avoids a 32-bit overflow of the allocation size).
MEMBLOCK_MAX_PAYLOAD_SIZE = 7FFFFFFFh - (MEMBLOCK_HEADER_SIZE + MEMBLOCK_PAYLOAD_ALIGNMENT + \
                                         MEMBLOCK_PAYLOAD_GRANULARITY + HEAP_ALLOC_GRANULARITY)

endif

% include &MacPath&MStr.inc                             ;MStr macros ($MStr, MStrAddZTC, MSTR_ALL, ...)
