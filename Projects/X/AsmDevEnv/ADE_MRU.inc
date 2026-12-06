; ==================================================================================================
; Title:      ADE_MRU.inc
; Author:     G. Friedrich
; Version:    See ADE.asm
; Purpose:    ObjAsm Assembler Development Environment.
;             Most recently used (MRU) solutions, projects, files and workspaces.
; Notes:      - Four separate lists, stored in ADE.ini, newest entry first:
;                 [Recent Solutions], [Recent Projects], [Recent Files], [Recent Workspaces]
;               with the keys 1=, 2=, ...
;             - Entries are stored with path variables like the ADE files ($(ObjAsmDir)\..., %Name%\...,
;               see AdePathToVars), so ADE.ini can be used on a PC with another installation folder.
;               The menus show them as stored, AdePathExpand expands them when an entry is opened.
;               MruInit converts the absolute entries of older builds.
;             - The maximal number of entries per list is [Application] MRUSize= (1..MRU_MAX, default 10).
;             - A list is updated each time a solution, project or file was opened successfully
;               (dialog, drag & drop, command line, solution tree, bookmark or Recent menu).
;             - The "Recent" submenus (Solution, Project and File menu) are rebuilt each time they
;               are opened (WM_INITMENUPOPUP) and converted by XMenu (owner drawn).
;             - An entry whose file no longer exists is removed when it is selected.
;             - ADE.ini is a UTF-16 LE file (with BOM): the INI APIs then keep all characters of
;               the file names. MruInit converts an ANSI or UTF-8 ADE.ini once and moves the lists
;               of a previous build (ADE.ademru, ADE_Recent.ini) back into it.
; ==================================================================================================


;MRU_xxx and IDM_xxx_RECENT constants are defined in ADE_Main.inc.

CStr szMruSize,         "MRUSize"
CStr szMruSectionSln,   "Recent Solutions"
CStr szMruSectionPrj,   "Recent Projects"
CStr szMruSectionFile,  "Recent Files"
CStr szMruSectionWsp,   "Recent Workspaces"

.const
MruSections   POINTER   offset szMruSectionSln, offset szMruSectionPrj, offset szMruSectionFile, \
                        offset szMruSectionWsp
MruPopupIDs   DWORD     IDM_SLN_RECENT, IDM_PROJ_RECENT, IDM_FILE_RECENT, IDM_WSP_RECENT
.code

; --------------------------------------------------------------------------------------------------
; Procedure:  IniToUnicode
; Purpose:    Convert an INI file to UTF-16 LE with BOM, so the INI APIs keep all characters.
;             A file that already has a UTF-16 LE BOM is not touched. ANSI (cp1252) and UTF-8
;             (with BOM) are converted. The file is written to "<name>.tmp" and then replaces
;             the original.
; Arguments:  Arg1: -> File name.
; Return:     eax = TRUE if the file is (now) UTF-16.

IniToUnicode proc uses xbx xdi xsi pFileName:PSTRING
  local hFile:HANDLE, dSize:DWORD, dDone:DWORD, pBytes:POINTER, pWide:POINTER, dChars:DWORD
  local dCodePage:DWORD, dSkip:DWORD, pTmpName:PSTRING, dResult:DWORD

  mov dResult, FALSE
  mov pBytes, NULL
  mov pWide, NULL
  mov pTmpName, NULL

  invoke CreateFile, pFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, \
                     FILE_ATTRIBUTE_NORMAL, 0
  .if xax == INVALID_HANDLE_VALUE
    xor eax, eax
    ret
  .endif
  mov hFile, xax
  invoke GetFileSize, hFile, NULL
  mov dSize, eax
  .if eax != 0FFFFFFFFh && eax < 16*1024*1024           ;INVALID_FILE_SIZE, max. 16 MB
    add eax, 4
    MemAlloc eax
    mov pBytes, xax
    .if xax != NULL
      invoke ReadFile, hFile, pBytes, dSize, addr dDone, NULL
      mov eax, dDone
      .if eax != dSize
        MemFree pBytes
        mov pBytes, NULL
      .endif
    .endif
  .endif
  invoke CloseHandle, hFile
  .if pBytes == NULL
    xor eax, eax
    ret
  .endif

  ;Detect the encoding
  mov xbx, pBytes
  mov dCodePage, 1252                                   ;Windows-1252
  mov dSkip, 0
  .if dSize >= 2 && BYTE ptr [xbx] == 0FFh && BYTE ptr [xbx + 1] == 0FEh
    mov dResult, TRUE                                   ;Already UTF-16 LE
    jmp @@Exit
  .endif
  .if dSize >= 3 && BYTE ptr [xbx] == 0EFh && BYTE ptr [xbx + 1] == 0BBh && BYTE ptr [xbx + 2] == 0BFh
    mov dCodePage, CP_UTF8
    mov dSkip, 3
  .endif

  ;Convert
  mov eax, dSize
  sub eax, dSkip
  mov dDone, eax                                        ;Reused: bytes to convert
  mov eax, dSkip
  add xax, pBytes
  mov xsi, xax                                          ;xsi -> First byte to convert
  invoke MultiByteToWideChar, dCodePage, 0, xsi, dDone, NULL, 0
  mov dChars, eax
  .if eax == 0 && dDone != 0
    jmp @@Exit
  .endif
  mov eax, dChars
  add eax, 2                                            ;BOM + reserve
  add eax, eax
  MemAlloc eax
  .if xax == NULL
    jmp @@Exit
  .endif
  mov pWide, xax
  mov WORD ptr [xax], 0FEFFh                            ;BOM
  .if dDone != 0
    mov xdi, pWide
    add xdi, sizeof(WORD)
    invoke MultiByteToWideChar, dCodePage, 0, xsi, dDone, xdi, dChars
  .endif

  ;Write "<name>.tmp", then replace the original
  invoke StrLength, pFileName
  add eax, 8
  invoke StrAlloc, eax
  .if xax == NULL
    jmp @@Exit
  .endif
  mov pTmpName, xax
  invoke StrCopy, pTmpName, pFileName
  invoke StrLength, pTmpName
  mov xcx, pTmpName
  lea xdi, [xcx + sizeof(CHR)*xax]
  invoke StrCopy, xdi, $OfsCStr(".tmp")
  invoke CreateFile, pTmpName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0
  .if xax == INVALID_HANDLE_VALUE
    jmp @@Exit
  .endif
  mov hFile, xax
  mov eax, dChars
  inc eax                                               ;BOM
  add eax, eax                                          ;Bytes
  mov dSize, eax
  invoke WriteFile, hFile, pWide, dSize, addr dDone, NULL
  mov ebx, eax
  invoke CloseHandle, hFile
  mov eax, dDone
  .if ebx != FALSE && eax == dSize
    invoke MoveFileEx, pTmpName, pFileName, MOVEFILE_REPLACE_EXISTING or MOVEFILE_WRITE_THROUGH
    .if eax != FALSE
      mov dResult, TRUE
    .else
      invoke DeleteFile, pTmpName
    .endif
  .else
    invoke DeleteFile, pTmpName
  .endif

@@Exit:
  .if pTmpName != NULL
    invoke StrDispose, pTmpName
  .endif
  .if pWide != NULL
    MemFree pWide
  .endif
  MemFree pBytes
  mov eax, dResult
  ret
IniToUnicode endp

MruRewrite proto :POINTER, :DWORD, :PSTRING, :DWORD

; --------------------------------------------------------------------------------------------------
; Procedure:  MruInit
; Purpose:    Prepare ADE.ini for the Recent lists:
;             - Convert it to UTF-16 LE once (IniToUnicode).
;             - Move the lists of a previous build (ADE.ademru or ADE_Recent.ini in the same folder)
;               into it and delete that file.
;             - Store all lists with path variables (absolute entries of older builds).
; Arguments:  Arg1: -> Application.
; Return:     Nothing.

MruInit proc uses xbx xdi xsi pApp:POINTER
  local dKind:DWORD, dIndex:DWORD, dFile:DWORD, cKey[16]:CHR, pItem:PSTRING, pSection:PSTRING
  local pLastSep:POINTER, pTail:POINTER, pOldFile:PSTRING

  mov xsi, pApp
  mov xbx, [xsi].$Obj(Application).pIniFile             ;xbx -> ADE.ini full name
  .if xbx == NULL
    ret
  .endif
  invoke IniToUnicode, xbx

  ;<folder of ADE.ini>\<old name>
  invoke StrLength, xbx
  add eax, 32
  invoke StrAlloc, eax
  .if xax == NULL
    ret
  .endif
  mov pOldFile, xax
  invoke StrCopy, pOldFile, xbx
  mov pLastSep, NULL
  mov xcx, pOldFile
  .while CHR ptr [xcx] != 0
    .if CHR ptr [xcx] == "\" || CHR ptr [xcx] == "/"
      mov pLastSep, xcx
    .endif
    add xcx, sizeof(CHR)
  .endw
  mov xax, pLastSep
  .if xax != NULL
    add xax, sizeof(CHR)
  .else
    mov xax, pOldFile
  .endif
  mov pTail, xax

  mov pItem, NULL
  mov dFile, 0
  .while dFile < 2
    .if dFile == 0
      invoke StrCopy, pTail, $OfsCStr("ADE.ademru")
    .else
      invoke StrCopy, pTail, $OfsCStr("ADE_Recent.ini")
    .endif
    invoke FileExist, pOldFile
    .if eax != FALSE
      mov dKind, 0
      .while dKind < MRU_KINDS
        mov eax, dKind
        lea xcx, MruSections
        mov xcx, [xcx + sizeof(POINTER)*xax]
        mov pSection, xcx
        mov dIndex, 0
        .while dIndex < MRU_MAX
          inc dIndex
          lea xdi, cKey
          WriteF xdi, "各D", dIndex
          invoke IniReadMStr, addr pItem, pSection, addr cKey, NULL, pOldFile
          .if eax != 0
            invoke WritePrivateProfileString, pSection, addr cKey, pItem, xbx
          .endif
        .endw
        inc dKind
      .endw
      invoke DeleteFile, pOldFile
    .endif
    inc dFile
  .endw
  invoke IniFreeMStr, addr pItem
  invoke StrDispose, pOldFile

  ;Path variables for all entries ($(ObjAsmDir), %Name%)
  mov dKind, 0
  .while dKind < MRU_KINDS
    invoke MruRewrite, xsi, dKind, NULL, -1
    inc dKind
  .endw
  ret
MruInit endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MruRewrite
; Purpose:    Rewrite a list: an optional new first entry, followed by the old entries without
;             duplicates of it and without the entry at a given index. The old entries are
;             stored with path variables (AdePathToVars).
; Arguments:  Arg1: -> Application.
;             Arg2: List kind (MRU_xxx).
;             Arg3: -> New first entry (full path with path variables, see MruAdd) or NULL.
;             Arg4: 0-based index of an old entry to drop or -1.
; Return:     Nothing.

MruRewrite proc uses xbx xdi xsi pApp:POINTER, dKind:DWORD, pFirst:PSTRING, dSkipIndex:DWORD
  local pEntries[MRU_MAX]:POINTER, dCount:DWORD, dIndex:DWORD, dSize:DWORD
  local pIni:PSTRING, pSection:PSTRING, pItem:PSTRING, cKey[16]:CHR, dEntry:DWORD, pEntry:PSTRING
  local cPath[ADE_PATH_CHARS]:CHR

  mov xsi, pApp
  m2m pIni, [xsi].$Obj(Application).pIniFile, xax
  .if xax == NULL
    ret
  .endif
  mov eax, dKind
  lea xcx, MruSections
  mov xcx, [xcx + sizeof(POINTER)*xax]
  mov pSection, xcx
  m2m dSize, [xsi].$Obj(Application).dMruSize, eax

  ;Read the old entries
  mov dCount, 0
  mov pItem, NULL
  mov dIndex, 0
  .while TRUE
    mov eax, dIndex
    .break .if eax >= dSize
    lea xbx, cKey
    inc eax
    mov dIndex, eax                                     ;Key = 1-based index
    WriteF xbx, "各D", dIndex
    dec dIndex
    invoke IniReadMStr, addr pItem, pSection, addr cKey, NULL, pIni
    .if eax != 0
      mov eax, dIndex
      .if eax != dSkipIndex
        ;Same form for all entries: path variables (older builds stored absolute paths)
        invoke AdePathExpand, pItem, addr cPath, lengthof cPath
        invoke AdePathToVars, addr cPath, addr cPath, lengthof cPath
        xor ebx, ebx                                    ;ebx = 0: keep it
        .if pFirst != NULL
          invoke StrIComp, addr cPath, pFirst
          .if eax == 0
            inc ebx                                     ;Duplicate of the new first entry
          .endif
        .endif
        .if ebx == 0 && dCount < MRU_MAX
          invoke StrNew, addr cPath
          .if xax != NULL
            mov ecx, dCount
            mov pEntries[sizeof(POINTER)*xcx], xax
            inc dCount
          .endif
        .endif
      .endif
    .endif
    inc dIndex
  .endw
  invoke IniFreeMStr, addr pItem

  ;Write the new list
  invoke WritePrivateProfileString, pSection, NULL, NULL, pIni ;Delete the section
  mov dIndex, 0                                         ;Written entries
  .if pFirst != NULL
    inc dIndex
    lea xbx, cKey
    WriteF xbx, "各D", dIndex
    invoke WritePrivateProfileString, pSection, addr cKey, pFirst, pIni
  .endif
  mov dEntry, 0
  .while TRUE
    mov eax, dEntry
    .break .if eax >= dCount
    m2m pEntry, pEntries[sizeof(POINTER)*xax], xcx
    mov eax, dIndex
    .if eax < dSize
      inc dIndex
      lea xbx, cKey
      WriteF xbx, "各D", dIndex
      invoke WritePrivateProfileString, pSection, addr cKey, pEntry, pIni
    .endif
    invoke StrDispose, pEntry
    inc dEntry
  .endw
  ret
MruRewrite endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MruAdd
; Purpose:    Put a file at the top of a list. It is stored with path variables, e.g.
;             "D:\ObjAsm\Projects\X\AsmDevEnv\AsmDevEnv.adewsp" =>
;             "$(ObjAsmDir)\Projects\X\AsmDevEnv\AsmDevEnv.adewsp" (AdePathToVars).
; Arguments:  Arg1: -> Application.
;             Arg2: List kind (MRU_xxx).
;             Arg3: -> File name.
; Return:     Nothing.

MruAdd proc uses xbx pApp:POINTER, dKind:DWORD, pFileName:PSTRING
  local cPath[ADE_PATH_CHARS]:CHR

  .if pFileName != NULL
    invoke GetFullPathMStr, pFileName
    .if xax != NULL
      mov xbx, xax
      invoke StrCCopy, addr cPath, xbx, lengthof cPath - 1
      invoke MemBlockFree, xbx
    .else
      invoke StrCCopy, addr cPath, pFileName, lengthof cPath - 1
    .endif
    invoke AdePathToVars, addr cPath, addr cPath, lengthof cPath   ;$(ObjAsmDir), %Name%
    invoke MruRewrite, pApp, dKind, addr cPath, -1
  .endif
  ret
MruAdd endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MruMenuText
; Purpose:    Build the XMenu text of an entry: "|&1 path". The characters that XMenu interprets
;             ($ resource marker, ~ shortcut separator) are replaced by look-alikes, a "&" is doubled.
; Arguments:  Arg1: -> Destination buffer.
;             Arg2: Buffer size in chars.
;             Arg3: 1-based entry number.
;             Arg4: -> Path.
; Return:     Nothing.

MruMenuText proc uses xbx xdi xsi pBuffer:PSTRING, dChars:DWORD, dNumber:DWORD, pPath:PSTRING
  local dLimit:DWORD

  mov xdi, pBuffer
  mov eax, dNumber
  .if eax < 10
    WriteF xdi, "|&各D ", dNumber                       ;Accelerator for 1..9
  .else
    WriteF xdi, "|各D ", dNumber
  .endif
  ;Limit: leave room for a doubled "&" and the ZTC
  mov eax, dChars
  sub eax, 3
  mov dLimit, eax

  mov xsi, pPath
  .while TRUE
    mov xax, xdi
    sub xax, pBuffer
    if sizeof(CHR) eq 2
      shr eax, 1
    endif
    .break .if eax >= dLimit
    movzx eax, CHR ptr [xsi]
    .break .if eax == 0
    if sizeof(CHR) eq 2
      .if eax == "$"
        mov eax, 0FF04h                                 ;Fullwidth dollar sign
      .elseif eax == "~"
        mov eax, 0223Ch                                 ;Tilde operator
      .endif
    endif
    .if eax == "&"
      mov CHR ptr [xdi], $SubReg(xax, sizeof(CHR))
      add xdi, sizeof(CHR)                              ;"&&" = a literal "&"
    .endif
    mov CHR ptr [xdi], $SubReg(xax, sizeof(CHR))
    add xdi, sizeof(CHR)
    add xsi, sizeof(CHR)
  .endw
  m2z CHR ptr [xdi]
  ret
MruMenuText endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MruMenuFill
; Purpose:    Rebuild a Recent submenu.
; Arguments:  Arg1: -> Application.
;             Arg2: Submenu HANDLE.
;             Arg3: List kind (MRU_xxx).
; Return:     Nothing.

MruMenuFill proc uses xbx xdi xsi pApp:POINTER, hMenu:HMENU, dKind:DWORD
  local MII:MENUITEMINFO, dCount:DWORD, dIndex:DWORD, dAdded:DWORD, dID:DWORD
  local pItem:PSTRING, pSection:PSTRING, cKey[16]:CHR, cText[MAX_PATH + 32]:CHR, dEmptyID:DWORD

  mov xsi, pApp
  lea xdi, [xsi].$Obj(Application).Menu                 ;xdi -> XMenu

  ;Remove the old items and their XMenuItems
  invoke GetMenuItemCount, hMenu
  .if SDWORD ptr eax < 0
    ret
  .endif
  mov dCount, eax
  mov MII.cbSize, sizeof(MENUITEMINFO)
  .while dCount != 0
    dec dCount
    mov MII.fMask, MIIM_DATA
    mov MII.dwItemData, 0
    invoke GetMenuItemInfo, hMenu, dCount, TRUE, addr MII
    .if eax != FALSE && MII.dwItemData != 0
      OCall [xdi].$Obj(XMenu).MenuItemColl::Collection.Dispose, MII.dwItemData
    .endif
    invoke DeleteMenu, hMenu, dCount, MF_BYPOSITION
  .endw

  ;Add the entries
  mov eax, dKind
  lea xcx, MruSections
  mov xcx, [xcx + sizeof(POINTER)*xax]
  mov pSection, xcx
  imul eax, 100
  add eax, IDM_MRU_FIRST
  mov dID, eax
  add eax, MRU_EMPTY_INDEX
  mov dEmptyID, eax
  mov pItem, NULL
  mov dAdded, 0
  .if [xsi].$Obj(Application).pIniFile != NULL
    mov dIndex, 0
    .while TRUE
      mov eax, dIndex
      .break .if eax >= [xsi].$Obj(Application).dMruSize
      inc dIndex                                        ;1-based key
      lea xbx, cKey
      WriteF xbx, "各D", dIndex
      invoke IniReadMStr, addr pItem, pSection, addr cKey, NULL, [xsi].$Obj(Application).pIniFile
      .if eax != 0
        inc dAdded
        invoke MruMenuText, addr cText, lengthof cText, dAdded, pItem   ;As stored: $(ObjAsmDir)\...
        mov eax, dIndex
        dec eax
        add eax, dID                                    ;ID = first ID + 0-based key index
        mov ebx, eax
        invoke AppendMenu, hMenu, MF_STRING, xbx, addr cText
      .endif
    .endw
    invoke IniFreeMStr, addr pItem
  .endif

  .if dAdded == 0
    ;"(empty)", disabled
    mov cText, "|"
    mov eax, [xsi].$Obj(Application).dLangID
    add eax, MRU_STR_EMPTY
    mov dIndex, eax
    invoke LoadString, hInstance, dIndex, addr cText[sizeof(CHR)], lengthof cText - 2
    .if eax == 0
      invoke StrCopy, addr cText[sizeof(CHR)], $OfsCStr("(empty)")
    .endif
    mov eax, dEmptyID
    mov ebx, eax
    invoke AppendMenu, hMenu, MF_STRING or MF_GRAYED, xbx, addr cText
  .endif

  OCall xdi::XMenu.Convert, hMenu, FALSE                ;Owner drawn like all other items
  ret
MruMenuFill endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MruInitMenuPopup
; Purpose:    If a popup menu that is opened is one of the Recent submenus, rebuild it.
; Arguments:  Arg1: -> Application.
;             Arg2: Popup menu HANDLE.
; Return:     Nothing.

MruInitMenuPopup proc uses xbx xdi xsi pApp:POINTER, hPopup:HMENU
  local MII:MENUITEMINFO, dKind:DWORD, hMain:HMENU, dPass:DWORD

  mov xsi, pApp
  mov MII.cbSize, sizeof(MENUITEMINFO)
  mov dKind, 0
  .while dKind < MRU_KINDS
    mov dPass, 0
    .while dPass < 2                                    ;Both main menus (without/with a child)
      .if dPass == 0
        m2m hMain, [xsi].$Obj(Application).hMenuInit, xax
      .else
        m2m hMain, [xsi].$Obj(Application).hMenuChild, xax
      .endif
      .if hMain != 0
        mov MII.fMask, MIIM_SUBMENU
        mov MII.hSubMenu, 0
        mov eax, dKind
        lea xcx, MruPopupIDs
        mov ebx, [xcx + sizeof(DWORD)*xax]
        invoke GetMenuItemInfo, hMain, ebx, FALSE, addr MII   ;By command, searches the submenus
        .if eax != FALSE
          mov xax, MII.hSubMenu
          .if xax != 0 && xax == hPopup
            invoke MruMenuFill, xsi, hPopup, dKind
            ret
          .endif
        .endif
      .endif
      inc dPass
    .endw
    inc dKind
  .endw
  ret
MruInitMenuPopup endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MruCommand
; Purpose:    Open the entry selected in a Recent submenu.
; Arguments:  Arg1: -> Application.
;             Arg2: Command ID (IDM_MRU_FIRST..IDM_MRU_LAST).
; Return:     Nothing.

MruCommand proc uses xbx xdi xsi pApp:POINTER, dID:DWORD
  local dKind:DWORD, dIndex:DWORD, pItem:PSTRING, cKey[16]:CHR, pSection:PSTRING
  local cPath[ADE_PATH_CHARS]:CHR

  mov xsi, pApp
  mov eax, dID
  sub eax, IDM_MRU_FIRST
  xor edx, edx
  mov ecx, 100
  div ecx
  .if eax >= MRU_KINDS || edx == MRU_EMPTY_INDEX
    ret
  .endif
  mov dKind, eax
  mov dIndex, edx
  .if [xsi].$Obj(Application).pIniFile == NULL
    ret
  .endif

  ;Read the entry
  mov pItem, NULL
  lea xbx, cKey
  mov eax, dIndex
  inc eax
  mov dID, eax                                          ;Reused: 1-based key
  WriteF xbx, "各D", dID
  mov eax, dKind
  lea xcx, MruSections
  mov xcx, [xcx + sizeof(POINTER)*xax]
  mov pSection, xcx
  invoke IniReadMStr, addr pItem, pSection, addr cKey, NULL, [xsi].$Obj(Application).pIniFile
  .if eax != 0
    invoke AdePathExpand, pItem, addr cPath, lengthof cPath   ;$(ObjAsmDir), %Name%
    invoke FileExist, addr cPath
    .if eax == FALSE
      invoke AppMsgBoxF, [xsi].$Obj(Application).hWnd, MB_OK or MB_ICONWARNING, MSG_MRU_NOT_FOUND, addr cPath, NULL, NULL
      invoke MruRewrite, xsi, dKind, NULL, dIndex
    .else
      .if dKind == MRU_FILE
        OCall xsi::Application.LaunchEditor, addr cPath, SW_SHOW
      .elseif dKind == MRU_WSP
        ;Close the current workspace (it is saved if it has a name), then load the selected one
        OCall xsi::Application.WorkspaceSwitch, addr cPath
      .else
        OCall xsi::Application.ProjectOpen, addr cPath  ;Solution or project
      .endif
    .endif
  .endif
  invoke IniFreeMStr, addr pItem
  ret
MruCommand endp
