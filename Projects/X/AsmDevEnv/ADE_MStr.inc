; ==================================================================================================
; Title:      ADE_MStr.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Assembler Development Environment - dynamic string helpers based on MStr.
;             They replace fixed size stack buffers whose content length is not under control of
;             the application (file names, INI values, window texts, URLs).
; Notes:      Version C.1.0, November 2026
;               - Initial release.
;             Requires MemBlock.inc and MStrProcs.inc (C.1.4 or later: MStrNewFromStr_XT and
;             MStrCatStr_XT).
; ==================================================================================================


INI_MSTR_INITIAL_CHARS  equ   256                       ;First try of IniReadMStr
INI_MSTR_MAX_CHARS      equ   1000000h                  ;Give up growing at 16M chars

.const
align 4
cAdeEmptyStr  CHR   8 dup(0)                            ;Static empty string (never freed). Padded,
                                                        ;  DoesStringMatch? reads DWORDs beyond the ZTC

.code

; --------------------------------------------------------------------------------------------------
; Procedure:  MsgBoxFile
; Purpose:    Show a MessageBox whose text is composed of a leading text, a file name and a
;             trailing text. The text is built in a dynamic MStr, so the file name length is not
;             limited by any buffer.
; Arguments:  Arg1: Owner window HANDLE.
;             Arg2: -> Caption.
;             Arg3: MessageBox type (MB_xxx).
;             Arg4: -> Leading text.
;             Arg5: -> File name or NULL.
;             Arg6: -> Trailing text or NULL.
; Return:     eax = MessageBox result.
; Note:       If the memory allocation fails, the leading text is shown alone.

MsgBoxFile proc uses xbx xdi hWnd:HWND, pCaption:PSTRING, dType:DWORD, \
                pText1:PSTRING, pFileName:PSTRING, pText2:PSTRING
  invoke MStrNewFromStr, 0, pText1
  .if xax != NULL
    mov xbx, xax                                        ;xbx -> MStr
    invoke MStrCatStr, xbx, pFileName
    .if xax != NULL                                     ;On failure xbx is still valid
      mov xbx, xax
      invoke MStrCatStr, xbx, pText2
      .if xax != NULL
        mov xbx, xax
      .endif
    .endif
    invoke AppMsgBox, hWnd, xbx, pCaption, dType        ;Caption may be NULL or a MSG_xxx ID
    mov edi, eax
    invoke MemBlockFree, xbx
    mov eax, edi
  .else
    invoke AppMsgBox, hWnd, pText1, pCaption, dType
  .endif
  ret
MsgBoxFile endp

; --------------------------------------------------------------------------------------------------
; Procedure:  IniFreeMStr
; Purpose:    Free an MStr returned by IniReadMStr and set the variable to the static empty string.
; Arguments:  Arg1: -> Variable holding the MStr, NULL or the static empty string.
; Return:     Nothing.

IniFreeMStr proc ppMStr:POINTER
  mov xcx, ppMStr
  mov xax, [xcx]
  lea xdx, cAdeEmptyStr
  .if xax != NULL && xax != xdx
    invoke MemBlockFree, xax
  .endif
  mov xcx, ppMStr
  lea xax, cAdeEmptyStr
  mov [xcx], xax
  ret
IniFreeMStr endp

; --------------------------------------------------------------------------------------------------
; Procedure:  IniReadMStr
; Purpose:    Read a value from an INI file into a dynamic MStr. The MStr grows until the complete
;             value fits, so long values (e.g. keyword lists) are no longer truncated.
; Arguments:  Arg1: -> Variable holding the current MStr. It must be NULL, the static empty string
;                   or an MStr returned by a previous call. The previous MStr is freed and replaced.
;                   If the allocation fails, the variable points to the static empty string, so
;                   it can always be used as a string.
;             Arg2: -> Section name.
;             Arg3: -> Key name.
;             Arg4: -> Default string or NULL.
;             Arg5: -> INI file name.
; Return:     eax = Number of characters copied, not including the ZTC (like
;             GetPrivateProfileString).
; Note:       Free the last MStr with IniFreeMStr.

IniReadMStr proc uses xbx xdi xsi ppMStr:POINTER, pSection:PSTRING, pKey:PSTRING, \
                 pDefault:PSTRING, pIniFile:PSTRING
  local dChars:DWORD

  invoke IniFreeMStr, ppMStr
  mov ebx, INI_MSTR_INITIAL_CHARS
  .while TRUE
    mov eax, ebx
  if TARGET_STR_TYPE eq STR_TYPE_WIDE
    add eax, eax                                        ;Chars => bytes
  endif
    invoke MemBlockAlloc, eax
    .break .if xax == NULL
    mov xdi, xax                                        ;xdi -> payload
    mov ecx, [xdi - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize
  if TARGET_STR_TYPE eq STR_TYPE_WIDE
    shr ecx, 1                                          ;Bytes => chars
  endif
    mov dChars, ecx
    invoke GetPrivateProfileString, pSection, pKey, pDefault, xdi, dChars, pIniFile
    mov ecx, dChars
    dec ecx                                             ;A truncated value returns nSize - 1
    .if eax < ecx || ebx >= INI_MSTR_MAX_CHARS          ;Complete, or limit reached
      lea ecx, [eax + 1]                                ;Include the ZTC
    if TARGET_STR_TYPE eq STR_TYPE_WIDE
      add ecx, ecx
    endif
      mov [xdi - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed, ecx
      mov xcx, ppMStr
      mov [xcx], xdi
      ret                                               ;eax = chars copied
    .endif
    invoke MemBlockFree, xdi                            ;Too small => try with twice the size
    mov ebx, dChars
    shl ebx, 1
  .endw
  xor eax, eax                                          ;Allocation failed: empty static string
  ret
IniReadMStr endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GetFullPathMStr
; Purpose:    Get the full path of a file name in a dynamic MStr of the required size.
; Arguments:  Arg1: -> File name.
; Return:     xax -> New MStr or NULL if failed. Free it with MemBlockFree.

GetFullPathMStr proc uses xbx xdi pFileName:PSTRING
  local dChars:DWORD, pBuffer:POINTER

  invoke GetFullPathName, pFileName, 0, NULL, NULL      ;eax = required chars including the ZTC
  mov ebx, eax
  mov edi, 3                                            ;The path can change between the calls
  .while ebx != 0 && edi != 0
    mov eax, ebx
  if TARGET_STR_TYPE eq STR_TYPE_WIDE
    add eax, eax
  endif
    invoke MemBlockAlloc, eax
    .break .if xax == NULL
    mov pBuffer, xax                                    ;Keep the payload pointer
    mov ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize
  if TARGET_STR_TYPE eq STR_TYPE_WIDE
    shr ecx, 1
  endif
    mov dChars, ecx
    invoke GetFullPathName, pFileName, dChars, pBuffer, NULL
    mov xcx, pBuffer                                    ;xcx -> payload
    .if eax != 0 && eax < dChars                        ;Success: eax = chars without the ZTC
      inc eax
    if TARGET_STR_TYPE eq STR_TYPE_WIDE
      add eax, eax
    endif
      mov [xcx - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed, eax
      mov xax, xcx
      ret
    .endif
    mov ebx, eax                                        ;0 = error, otherwise the required size
    invoke MemBlockFree, pBuffer
    dec edi
  .endw
  xor eax, eax
  ret
GetFullPathMStr endp

; --------------------------------------------------------------------------------------------------
; Procedure:  GetWindowTextMStr
; Purpose:    Get the text of a window in a dynamic MStr of the required size.
; Arguments:  Arg1: Window HANDLE.
; Return:     xax -> New MStr or NULL if failed. Free it with MemBlockFree.

GetWindowTextMStr proc uses xbx xdi hWnd:HWND
  invoke GetWindowTextLength, hWnd                      ;Can be larger than the real length
  lea ebx, [eax + 1]                                    ;Include the ZTC
  mov eax, ebx
  if TARGET_STR_TYPE eq STR_TYPE_WIDE
    add eax, eax
  endif
  invoke MemBlockAlloc, eax
  .if xax != NULL
    mov xdi, xax
    invoke GetWindowText, hWnd, xdi, ebx                ;eax = chars copied without the ZTC
    inc eax
  if TARGET_STR_TYPE eq STR_TYPE_WIDE
    add eax, eax
  endif
    mov [xdi - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed, eax
    mov xax, xdi
  .endif
  ret
GetWindowTextMStr endp
