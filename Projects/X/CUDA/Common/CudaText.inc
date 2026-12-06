; ==================================================================================================
; Title:      CudaText.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    Text report helpers shared by the ObjAsm CUDA demos.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             - TextReset starts a new report, TextLine appends one formatted line (wsprintf
;               format, CRLF is added), TextGet returns xax -> report.
;             - CudaNum formats a REAL8 into one of 8 rotating static buffers, so up to 8 numbers
;               can be used in one TextLine.
;             - Needs fMath.inc (St0ToStr flags).
; ==================================================================================================


CUDA_TEXT_SIZE      equ   65536                         ;CHRs
CUDA_NUM_SIZE       equ   48                            ;CHRs per number buffer

.data?
cCudaText           CHR   CUDA_TEXT_SIZE dup(?)
cCudaNum            CHR   8*CUDA_NUM_SIZE dup(?)

.data
pCudaTextPos        POINTER   offset cCudaText
dCudaNumIndex       DWORD     0

.code

TextReset macro
  mov xax, offset cCudaText
  mov pCudaTextPos, xax
  mov CHR ptr [xax], 0
endm

TextGet macro
  mov xax, offset cCudaText
endm

TextLine macro Format:req, Args:vararg
  ifb <Args>
    invoke wsprintf, pCudaTextPos, $OfsCStr(Format)
  else
    invoke wsprintf, pCudaTextPos, $OfsCStr(Format), Args
  endif
  mov xcx, pCudaTextPos
  lea xcx, [xcx + sizeof(CHR)*xax]
  mov CHR ptr [xcx], 13
  mov CHR ptr [xcx + sizeof(CHR)], 10
  mov CHR ptr [xcx + 2*sizeof(CHR)], 0
  add xcx, 2*sizeof(CHR)
  mov pCudaTextPos, xcx
endm

; --------------------------------------------------------------------------------------------------
; Procedure:  CudaNum
; Purpose:    Format a REAL8 value with a fixed number of decimals.
; Arguments:  Arg1: Value.
;             Arg2: Number of decimals.
; Return:     xax -> Formatted number (static buffer, valid for the next 7 calls).

CudaNum proc uses xbx r8Value:REAL8, dDecimals:DWORD
  mov eax, dCudaNumIndex
  inc eax
  and eax, 7
  mov dCudaNumIndex, eax
  imul eax, CUDA_NUM_SIZE*sizeof(CHR)
  mov xbx, offset cCudaNum
  add xbx, xax
  fld r8Value
  invoke St0ToStr, xbx, 0, dDecimals, f_NOR
  fUnload
  mov xax, xbx
  ret
CudaNum endp
