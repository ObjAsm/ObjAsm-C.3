; ==================================================================================================
; Title:      RegisterFileType_TX.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Notes:      Version C.1.1, November 2026
;               - pDescription = NULL handled.
;               - REG_SZ sizes include the terminating ZTC.
;               - Per-user registration (HKCU\Software\Classes), no elevation required.
;               - Buffer overflow guard for long application paths.
;               - Returns a Win32 error code.
;             Version C.1.0, June 2025
;               - Initial release.
; ==================================================================================================


% include &MacPath&StringF.inc

; --------------------------------------------------------------------------------------------------
; Procedure:  RegisterFileType
; Purpose:    Register a file extension on the OS with an application (current user).
; Arguments:  Arg1: -> File extension, inclusive '.'.
;             Arg2: -> Programmatic application ID string.
;             Arg3: -> Programmatic application ID description string. Can be NULL.
;             Arg4: -> Application full file name.
; Return:     eax = ERROR_SUCCESS or Win32 error code.

RFT_BUFFER_SIZE equ 1024

.code
align ALIGN_CODE
ProcName proc uses xbx xdi pExtension:POINTER, pProgID:POINTER, pDescription:POINTER, pAppPath:POINTER
  local hKey:HKEY, cBuffer[RFT_BUFFER_SIZE]:CHR

  ;Guard: "Software\Classes\" + ProgID + "\shell\open\command" and "\"path\" \"%1\"" must fit
  invoke StrLength, pAppPath
  mov edi, eax
  invoke StrLength, pProgID
  .if (edi > RFT_BUFFER_SIZE - 16) || (eax > RFT_BUFFER_SIZE - 64)
    mov eax, ERROR_BUFFER_OVERFLOW
    jmp @@Exit
  .endif

  ;Step 1: Associate the extension with the ProgID
  lea xbx, cBuffer
  WriteF xbx, "Software\Classes\¦ST", pExtension
  invoke RegCreateKeyEx, HKEY_CURRENT_USER, addr cBuffer, 0, NULL, 0, KEY_WRITE, NULL, addr hKey, NULL
  test eax, eax
  jnz @@Exit
  invoke StrLength, pProgID
  lea edi, [eax*sizeof(CHR) + sizeof(CHR)]                  ;Size in bytes, inclusive ZTC
  invoke RegSetValueEx, hKey, NULL, 0, REG_SZ, pProgID, edi
  mov edi, eax
  invoke RegCloseKey, hKey
  mov eax, edi
  test eax, eax
  jnz @@Exit

  ;Step 2: Create the ProgID key and set its description (optional)
  lea xbx, cBuffer
  WriteF xbx, "Software\Classes\¦ST", pProgID
  invoke RegCreateKeyEx, HKEY_CURRENT_USER, addr cBuffer, 0, NULL, 0, KEY_WRITE, NULL, addr hKey, NULL
  test eax, eax
  jnz @@Exit
  xor edi, edi
  .if pDescription != NULL
    invoke StrLength, pDescription
    lea edi, [eax*sizeof(CHR) + sizeof(CHR)]
    invoke RegSetValueEx, hKey, NULL, 0, REG_SZ, pDescription, edi
    mov edi, eax
  .endif
  invoke RegCloseKey, hKey
  mov eax, edi
  test eax, eax
  jnz @@Exit

  ;Step 3: Set the command to open the file
  lea xbx, cBuffer
  WriteF xbx, "Software\Classes\¦ST\shell\open\command", pProgID
  invoke RegCreateKeyEx, HKEY_CURRENT_USER, addr cBuffer, 0, NULL, 0, KEY_WRITE, NULL, addr hKey, NULL
  test eax, eax
  jnz @@Exit
  lea xbx, cBuffer
  WriteF xbx, "\=¦ST\= \=%1\=", pAppPath
  invoke StrLength, addr cBuffer
  lea edi, [eax*sizeof(CHR) + sizeof(CHR)]
  invoke RegSetValueEx, hKey, NULL, 0, REG_SZ, addr cBuffer, edi
  mov edi, eax
  invoke RegCloseKey, hKey
  mov eax, edi
  test eax, eax
  jnz @@Exit

  ;Step 4: Notify the shell that file associations have changed
  invoke SHChangeNotify, SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL
  xor eax, eax                                              ;ERROR_SUCCESS

@@Exit:
  ret
ProcName endp
