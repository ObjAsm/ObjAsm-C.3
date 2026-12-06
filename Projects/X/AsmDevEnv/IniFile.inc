; ==================================================================================================
; Title:      IniFile.inc
; Author:     G. Friedrich
; Version:    C.2.0
; Purpose:    ObjAsm support of INI-File objects with ANSI and UNICODE (UTF-16LE) content.
; Links:      - https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getprivateprofilestringw
;             - https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-writeprivateprofilestringw
;             - https://devblogs.microsoft.com/oldnewthing/20240606-00/?p=109861
; Notes:      Version C.1.0, October 2017
;               - Initial release.
;             Version C.2.0, November 2026
;               - Complete rewrite with UNICODE support.
;               - New ANSI (...A) and WIDE (...W) methods. The original method names are text
;                 equates that resolve to the A or W method according to TARGET_STR_TYPE, so existing
;                 source code (OCall xxx.GetString, ...) still assembles unchanged.
;               - Init remains a real method (inherited from Primer); its file name is converted
;                 to UTF-16 internally in ANSI builds.
;               - Unicode files are created on demand (UTF-16LE BOM) before the first write.
;               - GetString(A/W) no longer limited to 1023 chars (dynamic buffer up to 64K chars).
;               - Methods refuse to work on an uninitialized object (a NULL file name would make
;                 the APIs silently use WIN.INI).
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Background (Win32 profile API behaviour):
;   - The ...W APIs only WRITE Unicode text if the file already exists AND starts with a UTF-16LE BOM
;     (FF FE). If the file does not exist or is ANSI, the APIs create/write ANSI text and characters
;     outside the ANSI code page are lost (best fit or "?").
;   - Reading works in both directions: the W APIs read ANSI files (converted with CP_ACP) and the A
;     APIs read Unicode files (converted to CP_ACP).
;   - Therefore this object creates a new (or zero-length) INI file with a UTF-16LE BOM before the
;     first write operation, if the IFF_UNICODE flag is set (default). Existing non-empty files are
;     never converted; their encoding is preserved.
;   - All ANSI methods convert their strings to UTF-16 (CP_ACP) and call the W methods. This is what
;     kernel32 does internally anyway, but it also allows paths that cannot be expressed in ANSI.
; --------------------------------------------------------------------------------------------------

IFF_UNICODE           equ   00000001h                   ;Create new INI files as UTF-16LE
IFF_PREPARED          equ   00000002h                   ;Internal: file preparation already done

INI_STR_CHARS_INIT    equ   1024                        ;Initial GetString buffer size [chars]
INI_STR_CHARS_MAX     equ   65536                       ;Maximal GetString buffer size [chars]


; --------------------------------------------------------------------------------------------------
; Object:     IniFile
; Purpose:    This object is a thin wrapper around the GetPrivateProfileXXX and WritePrivateProfileXXX
;             APIs. It stores internally the full path of the ini file to facilitate subsequent calls.
;             OS remapping to the registry is done using the following registry key:
;             HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows NT\CurrentVersion\IniFileMapping.
; Links:      - Mapping rules and example
;               https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-writeprivateprofilestringa
; Note:       - Section and key strings are not case-sensitive.
;             - pFileName holds the full path in TARGET_STR_TYPE format (compatibility with C.1.0).
;               pFileNameW holds the full path in UTF-16 and is the one used for all API calls.
;             - Passing NULL as key to SetString deletes the section, passing NULL as string
;               deletes the key (standard WritePrivateProfileString behaviour).
;             - Clear IFF_UNICODE in dFlags before the first write to get the old ANSI behaviour.

Object IniFile, IniFileID, Primer
  RedefineMethod    Done
  RedefineMethod    Init,         POINTER, PSTRING

  VirtualMethod     GetDWordA,    PSTRINGA, PSTRINGA, DWORD
  VirtualMethod     GetDWordW,    PSTRINGW, PSTRINGW, DWORD

  VirtualMethod     GetStringA,   PSTRINGA, PSTRINGA, PSTRINGA
  VirtualMethod     GetStringW,   PSTRINGW, PSTRINGW, PSTRINGW

  VirtualMethod     GetStrucA,    PSTRINGA, PSTRINGA, POINTER, DWORD
  VirtualMethod     GetStrucW,    PSTRINGW, PSTRINGW, POINTER, DWORD

  VirtualMethod     SetDWordA,    PSTRINGA, PSTRINGA, DWORD
  VirtualMethod     SetDWordW,    PSTRINGW, PSTRINGW, DWORD

  VirtualMethod     SetStringA,   PSTRINGA, PSTRINGA, PSTRINGA
  VirtualMethod     SetStringW,   PSTRINGW, PSTRINGW, PSTRINGW

  VirtualMethod     SetStrucA,    PSTRINGA, PSTRINGA, POINTER, DWORD
  VirtualMethod     SetStrucW,    PSTRINGW, PSTRINGW, POINTER, DWORD

  StaticMethod      IsUnicode
  StaticMethod      PrepareFile

  DefineVariable    pFileName,    PSTRING,    NULL      ;Full path, TARGET_STR_TYPE (compatibility)
  DefineVariable    pFileNameW,   PSTRINGW,   NULL      ;Full path, UTF-16 (used for API calls)
  DefineVariable    dFlags,       DWORD,      IFF_UNICODE
ObjectEnd

; --------------------------------------------------------------------------------------------------
; Generic method names, resolved at assembly time according to TARGET_STR_TYPE.
; Warning:    These are GLOBAL text equates. From this point on, every token with one of these names
;             is replaced in the whole project (other objects' methods, structure members, labels).
;             Init and Done are not aliased, since all objects share them through Primer.

if TARGET_STR_TYPE eq STR_TYPE_ANSI
  GetDWord        textequ <GetDWordA>
  GetString       textequ <GetStringA>
  GetStruc        textequ <GetStrucA>
  SetDWord        textequ <SetDWordA>
  SetString       textequ <SetStringA>
  SetStruc        textequ <SetStrucA>
else
  GetDWord        textequ <GetDWordW>
  GetString       textequ <GetStringW>
  GetStruc        textequ <GetStrucW>
  SetDWord        textequ <SetDWordW>
  SetString       textequ <SetStringW>
  SetStruc        textequ <SetStrucW>
endif


; ==================================================================================================

if IMPLEMENT

; --------------------------------------------------------------------------------------------------
; Procedure:  IniFile_StrA2W
; Purpose:    Create a new UTF-16 string from an ANSI string (CP_ACP).
; Arguments:  Arg1: -> ANSI string or NULL.
;             Arg2: -> PSTRINGW that receives the new string or NULL if Arg1 is NULL.
; Return:     eax = TRUE on success, FALSE on failure (out of memory or conversion error).
; Note:       NULL is passed through as NULL, since NULL has a meaning for the profile APIs.
;             The returned string must be freed using StrDispose.

IniFile_StrA2W proc uses xbx xdi pStrA:PSTRINGA, ppStrW:POINTER
  mov xdi, ppStrW
  mov POINTER ptr [xdi], NULL
  .if pStrA == NULL
    mov eax, TRUE                                       ;NULL => NULL is a valid result
  .else
    invoke MultiByteToWideChar, CP_ACP, 0, pStrA, -1, NULL, 0   ;Chars including ZTC
    .if eax != 0
      mov ebx, eax
      invoke StrAllocW, ebx
      .if xax != NULL
        mov [xdi], xax
        invoke MultiByteToWideChar, CP_ACP, 0, pStrA, -1, xax, ebx
        .if eax != 0
          mov eax, TRUE
        .else
          invoke StrDispose, POINTER ptr [xdi]
          mov POINTER ptr [xdi], NULL
          xor eax, eax                                  ;FALSE
        .endif
      .else
        xor eax, eax                                    ;FALSE
      .endif
    .endif
  .endif
  ret
IniFile_StrA2W endp

; --------------------------------------------------------------------------------------------------
; Procedure:  IniFile_StrW2A
; Purpose:    Create a new ANSI string (CP_ACP) from a UTF-16 string.
; Arguments:  Arg1: -> UTF-16 string or NULL.
; Return:     xax -> New ANSI string or NULL on failure or if Arg1 is NULL.
; Note:       The returned string must be freed using StrDispose.

IniFile_StrW2A proc uses xbx xdi pStrW:PSTRINGW
  xor edi, edi                                          ;Result = NULL
  .if pStrW != NULL
    invoke WideCharToMultiByte, CP_ACP, 0, pStrW, -1, NULL, 0, NULL, NULL
    .if eax != 0
      mov ebx, eax                                      ;Bytes including ZTC
      invoke StrAllocA, ebx
      .if xax != NULL
        mov xdi, xax
        invoke WideCharToMultiByte, CP_ACP, 0, pStrW, -1, xdi, ebx, NULL, NULL
        .if eax == 0
          invoke StrDispose, xdi
          xor edi, edi
        .endif
      .endif
    .endif
  .endif
  mov xax, xdi
  ret
IniFile_StrW2A endp

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.Done
; Purpose:    Finalize the IniFile object and release allocated resources.
; Arguments:  None.
; Return:     Nothing.

Method IniFile.Done, uses xsi
  SetObject xsi
  invoke StrDispose, [xsi].pFileName                    ;Safe disposal (NULL is ignored)
  invoke StrDispose, [xsi].pFileNameW
  ACall xsi.Done                                        ;Ancestor disposal call
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.Init
; Purpose:    Initialize the IniFile object.
; Arguments:  Arg1: -> Owner object.
;             Arg2: -> File name (TARGET_STR_TYPE).
; Return:     eax = Error code.
; Note:       The file is NOT created here. It is created (with BOM) on the first write operation.

Method IniFile.Init, uses xbx xsi, pOwner:POINTER, pFileName:PSTRING
  local dSuccess:DWORD, pWideName:PSTRINGW

  SetObject xsi
  ACall xsi.Init, pOwner                                ;Ancestor initialization call
  mov dSuccess, FALSE
  mov pWideName, NULL

if TARGET_STR_TYPE eq STR_TYPE_ANSI
  invoke IniFile_StrA2W, pFileName, addr pWideName      ;ANSI build: convert to UTF-16
else
  mov xax, pFileName                                    ;WIDE build: use it directly
  mov pWideName, xax
endif

  .if pWideName != NULL
    ;The profile APIs search the Windows directory for relative names => build a full path.
    invoke GetFullPathNameW, pWideName, 0, NULL, NULL   ;Required size in chars including ZTC
    .if eax != 0
      mov ebx, eax
      invoke StrAllocW, ebx
      .if xax != NULL
        mov [xsi].pFileNameW, xax
        invoke GetFullPathNameW, pWideName, ebx, xax, NULL
        .if (eax != 0) && (eax < ebx)
if TARGET_STR_TYPE eq STR_TYPE_ANSI
          invoke IniFile_StrW2A, [xsi].pFileNameW       ;Informational copy only
else
          invoke StrNewW, [xsi].pFileNameW
endif
          mov [xsi].pFileName, xax
          .if xax != NULL
            mov dSuccess, TRUE
          .endif
        .endif
      .endif
    .endif
  .endif

if TARGET_STR_TYPE eq STR_TYPE_ANSI
  invoke StrDispose, pWideName                          ;Temporary conversion only
endif

  .if dSuccess == FALSE
    invoke StrDispose, [xsi].pFileName
    mov [xsi].pFileName, NULL
    invoke StrDispose, [xsi].pFileNameW
    mov [xsi].pFileNameW, NULL
    OCall xsi.ErrorReport, NULL, INI_INIT_ERROR         ;Returns the error code
  .else
    xor eax, eax                                        ;Return OBJ_OK
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.IsUnicode
; Purpose:    Check if the INI file exists and starts with a UTF-16LE BOM.
; Arguments:  None.
; Return:     eax = TRUE if the file is a Unicode file, otherwise FALSE.

Method IniFile.IsUnicode, uses xbx xsi
  local wBom:WORD, dRead:DWORD

  SetObject xsi
  mov wBom, 0
  .if [xsi].pFileNameW != NULL
    invoke CreateFileW, [xsi].pFileNameW, GENERIC_READ, FILE_SHARE_READ or FILE_SHARE_WRITE, \
                        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0
    .if xax != INVALID_HANDLE_VALUE
      mov xbx, xax
      mov dRead, 0
      invoke ReadFile, xbx, addr wBom, sizeof(WORD), addr dRead, NULL
      .if dRead != sizeof(WORD)
        mov wBom, 0
      .endif
      invoke CloseHandle, xbx
    .endif
  .endif
  xor eax, eax
  .if wBom == 0FEFFh                                    ;Bytes FF FE in little endian order
    inc eax                                             ;TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.PrepareFile
; Purpose:    Create the INI file as a Unicode file (UTF-16LE BOM) if it does not exist or is empty.
;             This is done only once per object and only if IFF_UNICODE is set.
; Arguments:  None.
; Return:     Nothing.
; Note:       Failures are ignored on purpose (e.g. read-only location or registry mapping). In this
;             case the profile APIs decide what happens, exactly as before.

Method IniFile.PrepareFile, uses xbx xsi
  local dSizeHigh:DWORD, dWritten:DWORD, wBom:WORD

  SetObject xsi
  mov eax, [xsi].dFlags
  .if !(eax & IFF_PREPARED)
    or [xsi].dFlags, IFF_PREPARED
    .if (eax & IFF_UNICODE) && ([xsi].pFileNameW != NULL)
      invoke CreateFileW, [xsi].pFileNameW, GENERIC_READ or GENERIC_WRITE, FILE_SHARE_READ, \
                          NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0
      .if xax != INVALID_HANDLE_VALUE
        mov xbx, xax
        mov dSizeHigh, 0
        invoke GetFileSize, xbx, addr dSizeHigh
        .if (eax == 0) && (dSizeHigh == 0)              ;New or empty file => write the BOM
          mov wBom, 0FEFFh
          invoke WriteFile, xbx, addr wBom, sizeof(WORD), addr dWritten, NULL
        .endif
        invoke CloseHandle, xbx
      .endif
    .endif
  .endif
MethodEnd

; ==================================================================================================
;   GetDWord
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.GetDWordA / GetDWordW
; Purpose:    Return the specified section/key DWORD.
; Arguments:  Arg1: -> Section name.
;             Arg2: -> Key name.
;             Arg3: Default value.
; Return:     eax = DWORD. If the key was not found, the default value is returned.

Method IniFile.GetDWordA, uses xsi, pSection:PSTRINGA, pKey:PSTRINGA, dDefault:DWORD
  local pSectionW:PSTRINGW, pKeyW:PSTRINGW, dResult:DWORD

  SetObject xsi
  mov eax, dDefault
  mov dResult, eax
  mov pSectionW, NULL
  mov pKeyW, NULL
  invoke IniFile_StrA2W, pSection, addr pSectionW
  .if eax != FALSE
    invoke IniFile_StrA2W, pKey, addr pKeyW
    .if eax != FALSE
      OCall xsi.GetDWordW, pSectionW, pKeyW, dDefault
      mov dResult, eax
    .endif
  .endif
  invoke StrDispose, pKeyW
  invoke StrDispose, pSectionW
  mov eax, dResult
MethodEnd

Method IniFile.GetDWordW,, pSection:PSTRINGW, pKey:PSTRINGW, dDefault:DWORD
  SetObject xax
  .if [xax].pFileNameW != NULL
    invoke GetPrivateProfileIntW, pSection, pKey, dDefault, [xax].pFileNameW
  .else
    mov eax, dDefault
  .endif
MethodEnd

; ==================================================================================================
;   GetString
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.GetStringA / GetStringW
; Purpose:    Return the specified section/key string.
; Arguments:  Arg1: -> Section name.
;             Arg2: -> Key name.
;             Arg3: -> Default string (can be NULL = empty string).
; Return:     xax -> New created string. If the key was not found, xax -> copy of the default string.
;             NULL is returned only on memory exhaustion.
;             In all cases the returned string must be freed by the caller using StrDispose.
; Note:       Maximal string size = INI_STR_CHARS_MAX - 2 chars. Longer values are truncated.
;             If section or key is NULL, only the first name of the returned list is returned
;             (same behaviour as version C.1.0).

Method IniFile.GetStringA, uses xsi, pSection:PSTRINGA, pKey:PSTRINGA, pDefault:PSTRINGA
  local pSectionW:PSTRINGW, pKeyW:PSTRINGW, pDefaultW:PSTRINGW, pResultW:PSTRINGW
  local pResultA:PSTRINGA

  SetObject xsi
  mov pSectionW, NULL
  mov pKeyW, NULL
  mov pDefaultW, NULL
  mov pResultA, NULL
  invoke IniFile_StrA2W, pSection, addr pSectionW
  .if eax != FALSE
    invoke IniFile_StrA2W, pKey, addr pKeyW
    .if eax != FALSE
      invoke IniFile_StrA2W, pDefault, addr pDefaultW
      .if eax != FALSE
        OCall xsi.GetStringW, pSectionW, pKeyW, pDefaultW
        .if xax != NULL
          mov pResultW, xax
          invoke IniFile_StrW2A, xax
          mov pResultA, xax
          invoke StrDispose, pResultW
        .endif
      .endif
    .endif
  .endif
  invoke StrDispose, pDefaultW
  invoke StrDispose, pKeyW
  invoke StrDispose, pSectionW
  mov xax, pResultA
MethodEnd

Method IniFile.GetStringW, uses xbx xdi xsi, pSection:PSTRINGW, pKey:PSTRINGW, pDefault:PSTRINGW
  local pResult:PSTRINGW, wEmpty:CHRW

  SetObject xsi
  mov pResult, NULL
  .if [xsi].pFileNameW != NULL
    mov ebx, INI_STR_CHARS_INIT
    .while TRUE
      invoke StrAllocW, ebx                             ;ebx + 1 chars
      .break .if xax == NULL
      mov xdi, xax
      invoke GetPrivateProfileStringW, pSection, pKey, pDefault, xdi, ebx, [xsi].pFileNameW
      ;Truncation returns nSize-1 (value) or nSize-2 (name lists) => grow the buffer and retry
      lea ecx, [xbx - 2]
      .if (eax < ecx) || (ebx >= INI_STR_CHARS_MAX)
        invoke StrNewW, xdi                             ;Exact size copy
        mov pResult, xax
        invoke StrDispose, xdi
        .break
      .endif
      invoke StrDispose, xdi
      shl ebx, 1
    .endw
  .else
    ;Not initialized: do NOT call the API (NULL file name = WIN.INI), return the default
    mov wEmpty, 0
    mov xax, pDefault
    .if xax == NULL
      lea xax, wEmpty
    .endif
    invoke StrNewW, xax
    mov pResult, xax
  .endif
  mov xax, pResult
MethodEnd

; ==================================================================================================
;   GetStruc
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.GetStrucA / GetStrucW
; Purpose:    Return the specified section/key structure.
; Arguments:  Arg1: -> Section name.
;             Arg2: -> Key name.
;             Arg3: -> Structure.
;             Arg4: Structure size.
; Return:     eax = Error code.
; Note:       Fails if the stored size or checksum does not match.

Method IniFile.GetStrucA, uses xsi, pSection:PSTRINGA, pKey:PSTRINGA, pStruc:POINTER, dSize:DWORD
  local pSectionW:PSTRINGW, pKeyW:PSTRINGW, dResult:DWORD

  SetObject xsi
  mov pSectionW, NULL
  mov pKeyW, NULL
  invoke IniFile_StrA2W, pSection, addr pSectionW
  .if eax != FALSE
    invoke IniFile_StrA2W, pKey, addr pKeyW
  .endif
  .if eax != FALSE
    OCall xsi.GetStrucW, pSectionW, pKeyW, pStruc, dSize
  .else
    OCall xsi.ErrorReport, NULL, INI_READ_ERROR         ;Returns this error code
  .endif
  mov dResult, eax
  invoke StrDispose, pKeyW
  invoke StrDispose, pSectionW
  mov eax, dResult
MethodEnd

Method IniFile.GetStrucW, uses xsi, pSection:PSTRINGW, pKey:PSTRINGW, pStruc:POINTER, dSize:DWORD
  SetObject xsi
  xor eax, eax                                          ;FALSE
  .if [xsi].pFileNameW != NULL
    invoke GetPrivateProfileStructW, pSection, pKey, pStruc, dSize, [xsi].pFileNameW
  .endif
  .if eax == FALSE
    OCall xsi.ErrorReport, NULL, INI_READ_ERROR         ;Returns this error code
  .else
    xor eax, eax                                        ;OBJ_OK
  .endif
MethodEnd

; ==================================================================================================
;   SetDWord
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.SetDWordA / SetDWordW
; Purpose:    Set the specified section/key DWORD (stored as unsigned decimal text).
; Arguments:  Arg1: -> Section name.
;             Arg2: -> Key name.
;             Arg3: DWORD.
; Return:     eax = Error code.

Method IniFile.SetDWordA, uses xsi, pSection:PSTRINGA, pKey:PSTRINGA, dValue:DWORD
  local pSectionW:PSTRINGW, pKeyW:PSTRINGW, dResult:DWORD

  SetObject xsi
  mov pSectionW, NULL
  mov pKeyW, NULL
  invoke IniFile_StrA2W, pSection, addr pSectionW
  .if eax != FALSE
    invoke IniFile_StrA2W, pKey, addr pKeyW
  .endif
  .if eax != FALSE
    OCall xsi.SetDWordW, pSectionW, pKeyW, dValue
  .else
    OCall xsi.ErrorReport, NULL, INI_WRITE_ERROR        ;Returns this error code
  .endif
  mov dResult, eax
  invoke StrDispose, pKeyW
  invoke StrDispose, pSectionW
  mov eax, dResult
MethodEnd

Method IniFile.SetDWordW, uses xsi, pSection:PSTRINGW, pKey:PSTRINGW, dValue:DWORD
  local cBuffer[DWORD2DEC_MAX_CHARS]:CHRW

  SetObject xsi
  invoke dword2decW, addr cBuffer, dValue
  OCall xsi.SetStringW, pSection, pKey, addr cBuffer    ;Returns the error code
MethodEnd

; ==================================================================================================
;   SetString
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.SetStringA / SetStringW
; Purpose:    Set the specified section/key string.
; Arguments:  Arg1: -> Section name.
;             Arg2: -> Key name. NULL deletes the whole section.
;             Arg3: -> String. NULL deletes the key.
; Return:     eax = Error code.

Method IniFile.SetStringA, uses xsi, pSection:PSTRINGA, pKey:PSTRINGA, pStr:PSTRINGA
  local pSectionW:PSTRINGW, pKeyW:PSTRINGW, pStrW:PSTRINGW, dResult:DWORD

  SetObject xsi
  mov pSectionW, NULL
  mov pKeyW, NULL
  mov pStrW, NULL
  ;A failed conversion must never reach the API, since NULL would delete data!
  invoke IniFile_StrA2W, pSection, addr pSectionW
  .if eax != FALSE
    invoke IniFile_StrA2W, pKey, addr pKeyW
    .if eax != FALSE
      invoke IniFile_StrA2W, pStr, addr pStrW
    .endif
  .endif
  .if eax != FALSE
    OCall xsi.SetStringW, pSectionW, pKeyW, pStrW
  .else
    OCall xsi.ErrorReport, NULL, INI_WRITE_ERROR        ;Returns this error code
  .endif
  mov dResult, eax
  invoke StrDispose, pStrW
  invoke StrDispose, pKeyW
  invoke StrDispose, pSectionW
  mov eax, dResult
MethodEnd

Method IniFile.SetStringW, uses xsi, pSection:PSTRINGW, pKey:PSTRINGW, pStr:PSTRINGW
  SetObject xsi
  xor eax, eax                                          ;FALSE
  .if [xsi].pFileNameW != NULL
    OCall xsi.PrepareFile                               ;Create Unicode file if required
    invoke WritePrivateProfileStringW, pSection, pKey, pStr, [xsi].pFileNameW
  .endif
  .if eax == FALSE
    OCall xsi.ErrorReport, NULL, INI_WRITE_ERROR        ;Returns this error code
  .else
    xor eax, eax                                        ;OBJ_OK
  .endif
MethodEnd

; ==================================================================================================
;   SetStruc
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     IniFile.SetStrucA / SetStrucW
; Purpose:    Set the specified section/key structure (stored as hex text with checksum).
; Arguments:  Arg1: -> Section name.
;             Arg2: -> Key name. NULL deletes the whole section.
;             Arg3: -> Structure.
;             Arg4: Structure size.
; Return:     eax = Error code.

Method IniFile.SetStrucA, uses xsi, pSection:PSTRINGA, pKey:PSTRINGA, pStruc:POINTER, dSize:DWORD
  local pSectionW:PSTRINGW, pKeyW:PSTRINGW, dResult:DWORD

  SetObject xsi
  mov pSectionW, NULL
  mov pKeyW, NULL
  invoke IniFile_StrA2W, pSection, addr pSectionW
  .if eax != FALSE
    invoke IniFile_StrA2W, pKey, addr pKeyW
  .endif
  .if eax != FALSE
    OCall xsi.SetStrucW, pSectionW, pKeyW, pStruc, dSize
  .else
    OCall xsi.ErrorReport, NULL, INI_WRITE_ERROR        ;Returns this error code
  .endif
  mov dResult, eax
  invoke StrDispose, pKeyW
  invoke StrDispose, pSectionW
  mov eax, dResult
MethodEnd

Method IniFile.SetStrucW, uses xsi, pSection:PSTRINGW, pKey:PSTRINGW, pStruc:POINTER, dSize:DWORD
  SetObject xsi
  xor eax, eax                                          ;FALSE
  .if [xsi].pFileNameW != NULL
    OCall xsi.PrepareFile                               ;Create Unicode file if required
    invoke WritePrivateProfileStructW, pSection, pKey, pStruc, dSize, [xsi].pFileNameW
  .endif
  .if eax == FALSE
    OCall xsi.ErrorReport, NULL, INI_WRITE_ERROR        ;Returns this error code
  .else
    xor eax, eax                                        ;OBJ_OK
  .endif
MethodEnd

endif
