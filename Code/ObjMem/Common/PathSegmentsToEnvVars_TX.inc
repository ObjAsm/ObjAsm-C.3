; ==================================================================================================
; Title:      PathSegmentsToEnvVars_TX.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Notes:      Version C.1.1, November 2026
;               - Single left-to-right pass: all matches are found, not only those after the
;                 last replacement of a longer value.
;               - Matches only on whole path segments (C:\Windows no longer hits C:\WindowsApps).
;               - Hidden "=C:=C:\..." entries and list values (containing ';', e.g. PATH) skipped.
;               - No fixed-size value buffer anymore (PATH > 1024 chars overflowed the stack).
;               - Input and output buffer overflow guards.
;               - Proc name via ProcName for the A/W wrappers.
;               - Required objects loaded (LoadObjects), like in MsgBox_TX.inc.
;               - Compare and KeyOf methods compiled only in the ANSI module (LNK4006).
;             Version C.1.0, June 2025
;               - Initial release.
; ==================================================================================================


LoadObjects Primer, Stream
LoadObjects Collection, DataCollection, SortedCollection, SortedDataCollection

PSTEV_BUFFER_SIZE equ 1024                              ;Characters

EnvVarInfo struct 4
  pName      PSTRING  ?                                 ;-> Name inside the environment block
  pValue     PSTRING  ?                                 ;-> Uppercased value copy (after struct)
  dNameLen   DWORD    ?                                 ;Characters
  dValueLen  DWORD    ?                                 ;Characters
EnvVarInfo ends

if TARGET_STR_TYPE eq STR_TYPE_ANSI           ;Compile only once. These methods are valid for ANSI and WIDE

Method EnVarSortedDataCollection.Compare,, xKey1:XWORD, xKey2:XWORD
  mov eax, DWORD ptr xKey2
  sub eax, DWORD ptr xKey1                              ;Long EnvVar values first
MethodEnd

Method EnVarSortedDataCollection.KeyOf,, pItem:POINTER
  ?mov xdx, pItem
  mov eax, [xdx].EnvVarInfo.dValueLen
MethodEnd

else

;Defined in the ANSI module. pSelf is the first argument of a method.
OA_EnVarSortedDataCollection_Compare proto :POINTER, :XWORD, :XWORD
OA_EnVarSortedDataCollection_KeyOf proto :POINTER, :POINTER

endif

; --------------------------------------------------------------------------------------------------
; Procedure:  PathSegmentsToEnvVars
; Purpose:    Replace path segments matching environment variable values in the source string with
;             their environment variable names (%NAME%).
; Arguments:  Arg1: -> Source string.
; Return:     xax -> New replaced string. Should be disposed using StrDispose when no longer needed.
; Note:       - Only EnvVar values containing a '\' and no ';' are taken.
;             - The comparison is case insensitive.
;             - At each position the longest matching EnvVar value wins.
;             - A value matches only if it is followed by the end of the string, '\', '/', ';', '"'
;               or if the value itself ends with '\'.
;             - If the source or the result exceeds PSTEV_BUFFER_SIZE characters, an unchanged
;               copy of the source string is returned.

.code
align ALIGN_CODE
ProcName proc uses xbx xdi xsi pSrcString:POINTER
  local EnvVarInfos:$Obj(SortedDataCollection), pEnvVarBlock:PSTRING
  local cInpBuffer[PSTEV_BUFFER_SIZE]:CHR, cOutBuffer[PSTEV_BUFFER_SIZE]:CHR
  local pInp:PSTRING, pSrc:PSTRING, pOut:PSTRING, pOutEnd:PSTRING
  local pNext:PSTRING, pMatch:POINTER, pResult:PSTRING, LocalEnvVarInfo:EnvVarInfo

  ;Read all the environment variables and sort them by value length, from longest to shortest.
  New EnvVarInfos::SortedDataCollection
  Override EnvVarInfos::SortedDataCollection.Compare, EnVarSortedDataCollection.Compare
  Override EnvVarInfos::SortedDataCollection.KeyOf, EnVarSortedDataCollection.KeyOf
  OCall EnvVarInfos::SortedDataCollection.Init, NULL, 50, 25, COL_MAX_CAPACITY
  mov EnvVarInfos.$Obj(SortedDataCollection).dDuplicates, TRUE
  mov pEnvVarBlock, $invoke(GetEnvironmentStrings)

  mov xsi, xax
  .if xsi != NULL
    .while CHR ptr [xsi] != 0
      invoke StrLength, xsi
      lea xcx, [xsi + sizeof(CHR)*xax + sizeof(CHR)]
      mov pNext, xcx                                    ;-> Next variable
      .if CHR ptr [xsi] != '='                          ;Skip hidden "=C:=C:\..." entries
        invoke StrLScan, xsi, '='
        .if xax != NULL
          mov LocalEnvVarInfo.pName, xsi                ;Store -> Name
          mov xcx, xax
          sub xcx, xsi
        if TARGET_STR_TYPE eq STR_TYPE_WIDE
          shr ecx, 1
        endif
          mov LocalEnvVarInfo.dNameLen, ecx             ;Store name length
          lea xdi, [xax + sizeof(CHR)]                  ;xdi -> Value (skip '=')
          invoke StrLength, xdi
          mov LocalEnvVarInfo.dValueLen, eax            ;Store value length
          mov ebx, eax
          invoke StrLScan, xdi, '\'
          .if xax != NULL
            invoke StrLScan, xdi, ';'
            .if xax == NULL                             ;Skip lists like PATH or PSModulePath
              lea eax, [ebx*sizeof(CHR) + sizeof(EnvVarInfo) + sizeof(CHR)]
              MemAlloc eax                              ;EnvVarInfo + uppercased value + ZTC
              .if xax != NULL
                mov xbx, xax
                s2s EnvVarInfo ptr [xbx], LocalEnvVarInfo, xcx, xdx
                lea xax, [xbx + sizeof(EnvVarInfo)]
                mov [xbx].EnvVarInfo.pValue, xax
                invoke StrCopy, xax, xdi
                invoke StrUpper, [xbx].EnvVarInfo.pValue
                OCall EnvVarInfos::SortedDataCollection.Insert, xbx
              .endif
            .endif
          .endif
        .endif
      .endif
      mov xsi, pNext
    .endw
  .endif

  ;Prepare the input (uppercased copy) and output buffers
  invoke StrLength, pSrcString
  cmp eax, PSTEV_BUFFER_SIZE
  jae @@Unchanged
  invoke StrCopy, addr cInpBuffer, pSrcString
  invoke StrUpper, addr cInpBuffer
  lea xax, cInpBuffer
  mov pInp, xax
  m2m pSrc, pSrcString, xax
  lea xax, cOutBuffer
  mov pOut, xax
  add xax, (PSTEV_BUFFER_SIZE - 1)*sizeof(CHR)          ;Last slot is reserved for the ZTC
  mov pOutEnd, xax

  ;Single pass: at each position take the longest matching EnvVar value (collection is sorted)
  mov xax, pInp
  .while CHR ptr [xax] != 0
    mov pMatch, NULL
    xor ebx, ebx
    .while ebx < EnvVarInfos.$Obj(SortedDataCollection).dCount
      mov xdx, EnvVarInfos.$Obj(SortedDataCollection).pItems
      mov xdx, POINTER ptr [xdx + sizeof(POINTER)*xbx]
      mov xsi, [xdx].EnvVarInfo.pValue
      mov xdi, pInp
      mov ecx, [xdx].EnvVarInfo.dValueLen               ;Always > 0 (contains '\')
    if TARGET_STR_TYPE eq STR_TYPE_WIDE
      repe cmpsw
    else
      repe cmpsb
    endif
      .if ZERO?
        ;Segment boundary check: xdi -> char after the match, xsi -> after the value's last char
        movzx eax, CHR ptr [xdi]
        .if (eax == 0) || (eax == '\') || (eax == '/') || (eax == ';') || (eax == '"') || \
            (CHR ptr [xsi - sizeof(CHR)] == '\')
          mov pMatch, xdx
          .break
        .endif
      .endif
      inc ebx
    .endw

    mov xsi, pMatch
    .if xsi != NULL
      ;Replace with "%Name%"
      mov xcx, pOutEnd
      sub xcx, pOut
    if TARGET_STR_TYPE eq STR_TYPE_WIDE
      shr ecx, 1
    endif
      mov eax, [xsi].EnvVarInfo.dNameLen
      add eax, 2
      cmp eax, ecx
      ja @@Unchanged                                    ;Output buffer too small
      mov xdi, pOut
      mov CHR ptr [xdi], '%'
      add xdi, sizeof(CHR)
      invoke StrCECopy, xdi, [xsi].EnvVarInfo.pName, [xsi].EnvVarInfo.dNameLen
      mov DCHR ptr [xax], '%'                           ;'%' + ZTC
      add xax, sizeof(CHR)
      mov pOut, xax
      mov ecx, [xsi].EnvVarInfo.dValueLen
      lea xcx, [xcx*sizeof(CHR)]
      add pInp, xcx
      add pSrc, xcx
    .else
      ;Copy one character from the original source (original case)
      mov xdx, pOut
      cmp xdx, pOutEnd
      jae @@Unchanged                                   ;Output buffer too small
      mov xcx, pSrc
    if TARGET_STR_TYPE eq STR_TYPE_WIDE
      mov ax, [xcx]
      mov [xdx], ax
    else
      mov al, [xcx]
      mov [xdx], al
    endif
      add pOut, sizeof(CHR)
      add pSrc, sizeof(CHR)
      add pInp, sizeof(CHR)
    .endif
    mov xax, pInp
  .endw
  mov xax, pOut
  mov CHR ptr [xax], 0                                  ;Set ZTC
  mov pResult, $invoke(StrNew, addr cOutBuffer)
  jmp @@Cleanup

@@Unchanged:
  mov pResult, $invoke(StrNew, pSrcString)

@@Cleanup:
  .if pEnvVarBlock != NULL
    invoke FreeEnvironmentStrings, pEnvVarBlock
  .endif
  OCall EnvVarInfos::SortedDataCollection.Done          ;Frees the EnvVarInfo items
  mov xax, pResult
  ret
ProcName endp
