; ==================================================================================================
; Title:      MemBlock.inc
; Author:     G. Friedrich
; Version:    C.1.2
; Purpose:    ObjAsm MemBlock definitions.
; Notes:      Version C.1.0, January 2023
;               - Initial release.
;             Version C.1.1, November 2026
;               - MemBlockAlloc: allocation size rounded up, padding 0..ALIGNMENT-1, size limit.
;                 The free payload space is now really >= MEMBLOCK_PAYLOAD_GRANULARITY.
;               - MemBlockFree: NULL is accepted (no operation).
;               - MemBlockClone: no parameter access after a call, dUsed taken from the source.
;             Version C.1.2, November 2026
;               - Procedures moved to ObjMem (MemBlockAlloc, MemBlockFree, MemBlockClone).
; ==================================================================================================


; MemBlock layout:
;                                                              MemBlock points here!
;        Offset BYTEs    WORD     WORD      DWORD         DWORD    v
;       ------------------------------------------------------------------------------------
;  ... |  Padding     | Offset | Flags |  BYTE Size  | BYTE Usage  | BYTE Payload           | ...
;       ------------------------------------------------------------------------------------
;      ^                                                           ^
;      Heap alignment 8/16                                         Alignment 4/8/16/32/...
;
; Note: BYTE Usage includes the ZTC. The payload is therefore NOT a COM BSTR (the BSTR length
;       prefix excludes the ZTC) and must never be passed to SysStringLen, SysFreeString, etc.


; ==================================================================================================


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

; Procedures (ObjMem):
;   MemBlockAlloc   proto :DWORD
;   MemBlockFree    proto :POINTER
;   MemBlockClone   proto :POINTER
