; ==================================================================================================
; Title:      CudaDib.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    32 bit top down DIB section with its own memory DC, used by the CUDA demos to show
;             the pixels a kernel computed.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             - Pixels are DWORDs 0x00RRGGBB, row 0 is the top row, rows are not padded.
; ==================================================================================================


CUDA_DIB struc
  hDC         HDC       ?                               ;Memory DC with the bitmap selected
  hBmp        HBITMAP   ?
  hOldBmp     HBITMAP   ?
  pBits       POINTER   ?                               ;-> First pixel
  dWidth      DWORD     ?
  dHeight     DWORD     ?
CUDA_DIB ends
PCUDA_DIB typedef ptr CUDA_DIB

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  DibDestroy
; Purpose:    Release the bitmap and the DC of a CUDA_DIB and zero it.
; Arguments:  Arg1: -> CUDA_DIB.
; Return:     Nothing.

DibDestroy proc uses xbx pDib:PCUDA_DIB
  mov xbx, pDib
  .if [xbx].CUDA_DIB.hDC != 0
    invoke SelectObject, [xbx].CUDA_DIB.hDC, [xbx].CUDA_DIB.hOldBmp
    invoke DeleteDC, [xbx].CUDA_DIB.hDC
  .endif
  .if [xbx].CUDA_DIB.hBmp != 0
    invoke DeleteObject, [xbx].CUDA_DIB.hBmp
  .endif
  invoke MemZero, xbx, sizeof(CUDA_DIB)
  ret
DibDestroy endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DibCreate
; Purpose:    (Re)create a CUDA_DIB of a given size. An existing bitmap is released first.
; Arguments:  Arg1: -> CUDA_DIB.
;             Arg2: Width in pixels (> 0).
;             Arg3: Height in pixels (> 0).
; Return:     eax = TRUE if succeeded, otherwise FALSE.

DibCreate proc uses xbx pDib:PCUDA_DIB, dWidth:DWORD, dHeight:DWORD
  local BmpInfo:BITMAPINFO

  mov xbx, pDib
  invoke DibDestroy, xbx
  invoke MemZero, addr BmpInfo, sizeof(BITMAPINFO)
  mov BmpInfo.bmiHeader.biSize, sizeof(BITMAPINFOHEADER)
  m2m BmpInfo.bmiHeader.biWidth, dWidth, eax
  mov eax, dHeight
  neg eax                                               ;Top down
  mov BmpInfo.bmiHeader.biHeight, eax
  mov BmpInfo.bmiHeader.biPlanes, 1
  mov BmpInfo.bmiHeader.biBitCount, 32
  mov BmpInfo.bmiHeader.biCompression, BI_RGB
  invoke CreateDIBSection, 0, addr BmpInfo, DIB_RGB_COLORS, addr [xbx].CUDA_DIB.pBits, 0, 0
  .if xax == 0
    xor eax, eax
    ret
  .endif
  mov [xbx].CUDA_DIB.hBmp, xax
  mov [xbx].CUDA_DIB.hDC, $invoke(CreateCompatibleDC, 0)
  invoke SelectObject, [xbx].CUDA_DIB.hDC, [xbx].CUDA_DIB.hBmp
  mov [xbx].CUDA_DIB.hOldBmp, xax
  m2m [xbx].CUDA_DIB.dWidth, dWidth, eax
  m2m [xbx].CUDA_DIB.dHeight, dHeight, eax
  mov eax, TRUE
  ret
DibCreate endp
