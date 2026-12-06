; ==================================================================================================
; Title:      WriteBitmapToFile_X.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;               - Bitness neutral code.
; Links:      https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getdibits
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  WriteBitmapToFile
; Purpose:    Write a bitmap in the .bmp file format to an open file.
; Arguments:  Arg1: Device context HANDLE. It is only relevant for device dependent bitmaps with
;                   256 colors or less. If NULL, the DC of the screen is used.
;             Arg2: Bitmap HANDLE. The bitmap must not be selected into a DC.
;             Arg3: File HANDLE opened with GENERIC_WRITE access.
; Return:     eax = TRUE if succeeded, otherwise FALSE.
; Notes:      - 1, 4 and 8 bpp bitmaps are stored with a complete color table, 16 bpp bitmaps with
;               their color masks (555 or 565). 24 and 32 bpp bitmaps are stored as BI_RGB.
;             - The image is always stored bottom-up.

.code
align ALIGN_CODE
WriteBitmapToFile proc uses xbx xdi xsi hDC:HANDLE, hBitmap:HANDLE, hFile:HANDLE
  local hScreenDC:HANDLE, dColorSize:DWORD, dImageSize:DWORD, dFileSize:DWORD, dWritten:DWORD
  local bInfo[sizeof(BITMAPINFOHEADER) + 4*sizeof(DWORD)]:BYTE

  xor edi, edi                                          ;edi = return value = FALSE
  mov hScreenDC, NULL
  .if hDC == NULL
    invoke GetDC, NULL
    mov hScreenDC, xax
    mov hDC, xax
  .endif

  ;Get the format of the bitmap. biBitCount = 0 => only the header is filled
  lea xbx, bInfo                                        ;xbx -> BITMAPINFOHEADER
  invoke MemZero, xbx, sizeof(bInfo)
  mov [xbx].BITMAPINFOHEADER.biSize, sizeof(BITMAPINFOHEADER)
  invoke GetDIBits, hDC, hBitmap, 0, 0, NULL, xbx, DIB_RGB_COLORS
  test eax, eax
  jz @@Done

  mov eax, [xbx].BITMAPINFOHEADER.biHeight
  cdq
  xor eax, edx
  sub eax, edx                                          ;eax = abs(biHeight)
  mov [xbx].BITMAPINFOHEADER.biHeight, eax              ;Positive => bottom-up

  ;Determine the size of the color table or of the color masks
  movzx ecx, [xbx].BITMAPINFOHEADER.biBitCount
  .if ecx == 16 && [xbx].BITMAPINFOHEADER.biCompression == BI_BITFIELDS
    mov eax, 3*sizeof(DWORD)
  .else
    mov [xbx].BITMAPINFOHEADER.biCompression, BI_RGB
    xor eax, eax
    .if ecx <= 8
      mov eax, sizeof(RGBQUAD)
      shl eax, cl                                       ;2^biBitCount entries
    .endif
  .endif
  mov dColorSize, eax

  ;Determine the size of the image. Each scan line is padded to a DWORD boundary
  mov eax, ecx
  mul [xbx].BITMAPINFOHEADER.biWidth
  jc @@Done                                             ;Too big
  add eax, 31
  jc @@Done
  shr eax, 5
  shl eax, 2                                            ;eax = BYTEs per scan line
  mul [xbx].BITMAPINFOHEADER.biHeight
  jc @@Done
  mov dImageSize, eax
  mov [xbx].BITMAPINFOHEADER.biSizeImage, eax
  add eax, dColorSize
  jc @@Done
  add eax, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)
  jc @@Done
  mov dFileSize, eax

  ;Build the whole file in memory. It starts at offset 2, since the BITMAPFILEHEADER has 14 BYTEs
  ;and GetDIBits requires DWORD aligned buffers.
  add eax, 2
  jc @@Done
  MemAlloc eax, MEM_INIT_ZERO
  test xax, xax
  jz @@Done
  mov xsi, xax                                          ;xsi -> Buffer
  mov WORD ptr [xsi + 2].BITMAPFILEHEADER.bfType, 4D42h ;"BM"
  m2m [xsi + 2].BITMAPFILEHEADER.bfSize, dFileSize, eax
  mov eax, dColorSize
  add eax, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)
  mov [xsi + 2].BITMAPFILEHEADER.bfOffBits, eax
  invoke MemClone, addr [xsi + 2 + sizeof(BITMAPFILEHEADER)], xbx, sizeof(BITMAPINFOHEADER)
  lea xbx, [xsi + 2 + sizeof(BITMAPFILEHEADER)]         ;xbx -> BITMAPINFO in the buffer
  mov eax, [xsi + 2].BITMAPFILEHEADER.bfOffBits
  lea xax, [xsi + xax + 2]                              ;xax -> Image

  invoke GetDIBits, hDC, hBitmap, 0, [xbx].BITMAPINFOHEADER.biHeight, xax, xbx, DIB_RGB_COLORS
  .if eax != 0 && eax == [xbx].BITMAPINFOHEADER.biHeight
    m2m [xbx].BITMAPINFOHEADER.biSizeImage, dImageSize, eax
    xor eax, eax
    mov [xbx].BITMAPINFOHEADER.biClrUsed, eax           ;0 => complete color table
    mov [xbx].BITMAPINFOHEADER.biClrImportant, eax
    mov dWritten, eax
    invoke WriteFile, hFile, addr [xsi + 2], dFileSize, addr dWritten, NULL
    mov ecx, dWritten
    .if eax != FALSE && ecx == dFileSize
      inc edi                                           ;Return value = TRUE
    .endif
  .endif
  MemFree xsi

@@Done:
  .if hScreenDC != NULL
    invoke ReleaseDC, NULL, hScreenDC
  .endif
  mov eax, edi
  ret
WriteBitmapToFile endp
