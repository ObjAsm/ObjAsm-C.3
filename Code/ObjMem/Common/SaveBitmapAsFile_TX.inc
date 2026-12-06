; ==================================================================================================
; Title:      SaveBitmapAsFile_TX.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;               - Character and bitness neutral code.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  SaveBitmapAsFileA / SaveBitmapAsFileW
; Purpose:    Save a bitmap as a .bmp file. An existing file is overwritten.
; Arguments:  Arg1: Device context HANDLE or NULL. See WriteBitmapToFile.
;             Arg2: Bitmap HANDLE. The bitmap must not be selected into a DC.
;             Arg3: -> File name.
; Return:     eax = TRUE if succeeded, otherwise FALSE. No file remains in case of a write failure.

.code
align ALIGN_CODE
ProcName proc uses xbx xdi hDC:HANDLE, hBitmap:HANDLE, pFileName:POINTER
  xor edi, edi                                          ;edi = return value = FALSE
  invoke GetObjectType, hBitmap                         ;Don't touch the file if hBitmap is invalid
  .if eax == OBJ_BITMAP
    invoke CreateFile, pFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0
    .if xax != INVALID_HANDLE_VALUE
      mov xbx, xax                                      ;xbx = hFile
      invoke WriteBitmapToFile, hDC, hBitmap, xbx
      mov edi, eax
      invoke CloseHandle, xbx
      .if edi == FALSE
        invoke DeleteFile, pFileName                    ;Remove the incomplete file
      .endif
    .endif
  .endif
  mov eax, edi
  ret
ProcName endp
