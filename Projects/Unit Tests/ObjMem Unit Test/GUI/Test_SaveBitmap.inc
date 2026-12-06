; ==================================================================================================
; Title:      Test_SaveBitmap.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - WriteBitmapToFile and SaveBitmapAsFile.
; Version:    See ObjMemTest_xxx.asm
; Notes:      Character and bitness neutral code. Only files in %TEMP% are written and deleted again.
; ==================================================================================================


BMPT_WIDTH    equ 13                                    ;Needs padding for all color depths but 32
BMPT_HEIGHT   equ 7

BMPT_INFO struct
  bmiHeader   BITMAPINFOHEADER  <>
  bmiColors   DWORD             256 dup(?)
BMPT_INFO ends

.data?
align 16
BmpT_Info     BMPT_INFO <>
BmpT_File     BYTE 65536 dup(?)                         ;File content
BmpT_NameA    CHRA MAX_PATH dup(?)
align 4
BmpT_NameW    CHRW MAX_PATH dup(?)

if TARGET_STR_TYPE eq STR_TYPE_WIDE
  BmpT_Name textequ <BmpT_NameW>
else
  BmpT_Name textequ <BmpT_NameA>
endif

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  BmpT_Create
; Purpose:    Create a DIB section with a pseudo-random image and color table.
; Arguments:  Arg1: Color depth.
;             Arg2: Height. Negative = top-down.
;             Arg3: BI_RGB or BI_BITFIELDS (565).
; Return:     xax = hBitmap.

BmpT_Create proc uses xbx xdi dBitCount:DWORD, sdHeight:SDWORD, dCompression:DWORD
  local pBits:POINTER, hBmp:HANDLE

  invoke MemZero, addr BmpT_Info, sizeof(BmpT_Info)
  mov BmpT_Info.bmiHeader.biSize, sizeof(BITMAPINFOHEADER)
  mov BmpT_Info.bmiHeader.biWidth, BMPT_WIDTH
  mov eax, sdHeight
  mov BmpT_Info.bmiHeader.biHeight, eax
  mov BmpT_Info.bmiHeader.biPlanes, 1
  mov eax, dBitCount
  mov BmpT_Info.bmiHeader.biBitCount, ax
  mov eax, dCompression
  mov BmpT_Info.bmiHeader.biCompression, eax
  .if eax == BI_BITFIELDS
    mov BmpT_Info.bmiColors[0], 0F800h
    mov BmpT_Info.bmiColors[4], 007E0h
    mov BmpT_Info.bmiColors[8], 0001Fh
  .else
    xor ecx, ecx
    mov eax, 12345678h
    lea xdi, BmpT_Info.bmiColors
    .while ecx < 256
      imul eax, eax, 1103515245
      add eax, 12345
      mov edx, eax
      shr edx, 8
      mov [xdi + 4*xcx], edx                            ;RGBQUAD with rgbReserved = 0
      inc ecx
    .endw
  .endif
  invoke CreateDIBSection, NULL, addr BmpT_Info, DIB_RGB_COLORS, addr pBits, NULL, 0
  mov hBmp, xax
  .if xax != NULL
    ;Get the size of the image
    mov eax, BMPT_WIDTH
    mul dBitCount
    add eax, 31
    shr eax, 5
    imul ecx, eax, BMPT_HEIGHT                          ;ecx = number of DWORDs
    mov xdi, pBits
    mov eax, 87654321h
    .while ecx != 0
      imul eax, eax, 1103515245
      add eax, 12345
      mov edx, eax
      rol edx, 13
      mov [xdi], edx
      add xdi, 4
      dec ecx
    .endw
  .endif
  mov xax, hBmp
  ret
BmpT_Create endp

; --------------------------------------------------------------------------------------------------
; Procedure:  BmpT_ReadFile
; Purpose:    Read the test file into BmpT_File.
; Return:     eax = File size or -1 if the file does not exist.

BmpT_ReadFile proc uses xbx
  local dRead:DWORD

  mov dRead, -1
  invoke CreateFileW, addr BmpT_NameW, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, 0
  .if xax != INVALID_HANDLE_VALUE
    mov xbx, xax
    invoke ReadFile, xbx, addr BmpT_File, sizeof(BmpT_File), addr dRead, NULL
    invoke CloseHandle, xbx
  .endif
  mov eax, dRead
  ret
BmpT_ReadFile endp

; --------------------------------------------------------------------------------------------------
; Procedure:  BmpT_Compare
; Purpose:    Compare all pixels of a bitmap with the ones of the test file.
; Arguments:  Arg1: Bitmap HANDLE.
;             Arg2: Width.
;             Arg3: Height.
; Return:     eax = Number of differences or -1 if the file could not be loaded.

BmpT_Compare proc uses xbx xdi xsi hBmp:HANDLE, dWidth:DWORD, dHeight:DWORD
  local hBmpFile:HANDLE, hDC1:HANDLE, hDC2:HANDLE, hOld1:HANDLE, hOld2:HANDLE, dDiff:DWORD

  mov dDiff, -1
  invoke LoadImageW, NULL, addr BmpT_NameW, IMAGE_BITMAP, 0, 0, \
                     LR_LOADFROMFILE or LR_CREATEDIBSECTION
  .if xax != NULL
    mov hBmpFile, xax
    mov hDC1, $invoke(CreateCompatibleDC, NULL)
    mov hDC2, $invoke(CreateCompatibleDC, NULL)
    mov hOld1, $invoke(SelectObject, hDC1, hBmp)
    mov hOld2, $invoke(SelectObject, hDC2, hBmpFile)
    mov dDiff, 0
    xor ebx, ebx
    .while ebx < dHeight
      xor esi, esi
      .while esi < dWidth
        invoke GetPixel, hDC1, esi, ebx
        mov edi, eax
        invoke GetPixel, hDC2, esi, ebx
        .if eax != edi || eax == CLR_INVALID
          inc dDiff
        .endif
        inc esi
      .endw
      inc ebx
    .endw
    invoke SelectObject, hDC1, hOld1
    invoke SelectObject, hDC2, hOld2
    invoke DeleteDC, hDC1
    invoke DeleteDC, hDC2
    invoke DeleteObject, hBmpFile
  .endif
  mov eax, dDiff
  ret
BmpT_Compare endp

; --------------------------------------------------------------------------------------------------
; Macro:      BmpT_TestFormat
; Purpose:    Save a bitmap, then check the file headers and the pixels.
; Arguments:  Arg1: Test name.  Arg2: Color depth.  Arg3: Height.  Arg4: Compression.
;             Arg5: A or W.     Arg6: Expected color table size in BYTEs.

BmpT_TestFormat macro TestName:req, BitCount:req, Height:req, Compression:req, Type:req, ColorSize:req
  $$ImageSize = ((BMPT_WIDTH*BitCount + 31)/32)*4*BMPT_HEIGHT
  mov hBmp, $invoke(BmpT_Create, BitCount, Height, Compression)
  CheckProc <invoke SaveBitmapAsFile&Type, NULL, hBmp, addr BmpT_Name&Type>, <SaveBitmapAsFile&Type>
  TestAssert <eax == TRUE>, <TestName: saved>
  invoke BmpT_ReadFile
  TestAssert <eax == 54 + ColorSize + $$ImageSize>, <TestName: file size>
  lea xbx, BmpT_File
  mov eax, [xbx].BITMAPFILEHEADER.bfSize
  TestAssert <eax == 54 + ColorSize + $$ImageSize>, <TestName: bfSize>
  mov eax, [xbx].BITMAPFILEHEADER.bfOffBits
  TestAssert <eax == 54 + ColorSize>, <TestName: bfOffBits>
  movzx eax, [xbx].BITMAPFILEHEADER.bfType
  TestAssert <eax == 4D42h>, <TestName: bfType>
  mov eax, [xbx + 14].BITMAPINFOHEADER.biSizeImage
  TestAssert <eax == $$ImageSize>, <TestName: biSizeImage>
  mov eax, [xbx + 14].BITMAPINFOHEADER.biHeight
  TestAssert <eax == BMPT_HEIGHT>, <TestName: biHeight>
  movzx eax, [xbx + 14].BITMAPINFOHEADER.biBitCount
  TestAssert <eax == BitCount>, <TestName: biBitCount>
  invoke BmpT_Compare, hBmp, BMPT_WIDTH, BMPT_HEIGHT
  TestAssert <eax == 0>, <TestName: pixels>
  invoke DeleteObject, hBmp
  invoke DeleteFileW, addr BmpT_NameW
endm

; --------------------------------------------------------------------------------------------------
; Procedure:  TestSaveBitmapFunctions
; Purpose:    Run all tests of this file.

TestSaveBitmapFunctions proc TEST_PROC_USES
  local hBmp:HANDLE, hDC:HANDLE, hScreenDC:HANDLE, hOld:HANDLE, hFile:HANDLE, dCount:DWORD
  local dWritten:DWORD, dGdiObjects:DWORD

  DbgLine2
  DbgText "WriteBitmapToFile and SaveBitmapAsFile"
  invoke GetTempPathW, MAX_PATH, addr BmpT_NameW
  invoke StrCatW, addr BmpT_NameW, $OfsCStrW("ObjMemTest_SaveBitmap.bmp")
  invoke WideCharToMultiByte, CP_ACP, 0, addr BmpT_NameW, -1, addr BmpT_NameA, MAX_PATH, NULL, NULL
  invoke DeleteFileW, addr BmpT_NameW

  BmpT_TestFormat <1 bpp W>, 1, BMPT_HEIGHT, BI_RGB, W, 2*4
  BmpT_TestFormat <4 bpp W>, 4, BMPT_HEIGHT, BI_RGB, W, 16*4
  BmpT_TestFormat <8 bpp W>, 8, BMPT_HEIGHT, BI_RGB, W, 256*4
  BmpT_TestFormat <16 bpp 555 W>, 16, BMPT_HEIGHT, BI_RGB, W, 12 ;GDI always reports color masks
  BmpT_TestFormat <16 bpp 565 W>, 16, BMPT_HEIGHT, BI_BITFIELDS, W, 12
  BmpT_TestFormat <24 bpp W>, 24, BMPT_HEIGHT, BI_RGB, W, 0
  BmpT_TestFormat <32 bpp W>, 32, BMPT_HEIGHT, BI_RGB, W, 0
  BmpT_TestFormat <8 bpp top-down A>, 8, -BMPT_HEIGHT, BI_RGB, A, 256*4
  BmpT_TestFormat <24 bpp top-down A>, 24, -BMPT_HEIGHT, BI_RGB, A, 0

  ;Device dependent bitmap and base name
  mov hScreenDC, $invoke(GetDC, NULL)
  mov hBmp, $invoke(CreateCompatibleBitmap, hScreenDC, 33, 21)
  mov hDC, $invoke(CreateCompatibleDC, hScreenDC)
  mov hOld, $invoke(SelectObject, hDC, hBmp)
  invoke PatBlt, hDC, 0, 0, 33, 21, WHITENESS
  invoke SetPixel, hDC, 5, 3, 0000FFh
  invoke SetPixel, hDC, 32, 20, 00FF00h

  invoke SelectObject, hDC, hOld
  invoke SaveBitmapAsFile, hScreenDC, hBmp, addr BmpT_Name
  TestAssert <eax == TRUE>, <Device dependent bitmap: saved>
  invoke BmpT_Compare, hBmp, 33, 21
  TestAssert <eax == 0>, <Device dependent bitmap: pixels>

  ;Invalid bitmap => failure, the existing file is not touched
  invoke BmpT_ReadFile
  mov dCount, eax
  invoke SaveBitmapAsFile, NULL, NULL, addr BmpT_Name
  TestAssert <eax == FALSE>, <NULL bitmap: FALSE>
  invoke BmpT_ReadFile
  TestAssert <eax == dCount>, <NULL bitmap: existing file unchanged>

  ;Invalid file name and file HANDLE without write access
  invoke SaveBitmapAsFile, NULL, hBmp, $OfsCStr("?:\Invalid\Name.bmp")
  TestAssert <eax == FALSE>, <Invalid file name: FALSE>
  mov hFile, $invoke(CreateFileW, addr BmpT_NameW, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, 0)
  CheckProc <invoke WriteBitmapToFile, NULL, hBmp, hFile>, <WriteBitmapToFile>
  TestAssert <eax == FALSE>, <Read only file HANDLE: FALSE>
  invoke CloseHandle, hFile

  ;WriteBitmapToFile starts at the current file position
  mov hFile, $invoke(CreateFileW, addr BmpT_NameW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0)
  invoke WriteFile, hFile, addr BmpT_Info, 10, addr dWritten, NULL
  invoke WriteBitmapToFile, NULL, hBmp, hFile
  TestAssert <eax == TRUE>, <WriteBitmapToFile: TRUE>
  invoke CloseHandle, hFile
  invoke BmpT_ReadFile
  mov ecx, dCount
  add ecx, 10
  TestAssert <eax == ecx>, <WriteBitmapToFile: appended>

  ;Resource leaks
  mov dGdiObjects, $32($invoke(GetGuiResources, $invoke(GetCurrentProcess), GR_GDIOBJECTS))
  xor ebx, ebx
  .while ebx < 50
    invoke SaveBitmapAsFile, NULL, hBmp, addr BmpT_Name
    inc ebx
  .endw
  invoke GetGuiResources, $invoke(GetCurrentProcess), GR_GDIOBJECTS
  TestAssert <eax == dGdiObjects>, <No GDI object leaks>

  invoke DeleteDC, hDC
  invoke DeleteObject, hBmp
  invoke ReleaseDC, NULL, hScreenDC
  invoke DeleteFileW, addr BmpT_NameW
  ret
TestSaveBitmapFunctions endp
