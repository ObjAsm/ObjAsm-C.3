; ==================================================================================================
; Title:      LuaHost_Routines.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Purpose:    General purpose routines needed for Script initialization.
; Notes:      Version C.1.0, November 2023
;               - Initial release.
;             Version C.1.1, December 2026
;               - -> LuaHost taken from the Lua extra space (LuaHost_FromState).
;               - UTF8 text conversion for the WIDE RichEdit controls.
;               - Output.SetFont: bounded face name copy, size in twips, no DC.
;               - print redirected to the Output control.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  MbToNewWide
; Purpose:    Convert a multibyte string to a new WIDE string.
; Arguments:  Arg1: Code page (CP_UTF8, CP_ACP, ...).
;             Arg2: MultiByteToWideChar flags (e.g. MB_ERR_INVALID_CHARS).
;             Arg3: -> Zero terminated multibyte string.
; Return:     xax -> New WIDE string (release it with MemFree) or NULL if failed.

MbToNewWide proc uses xbx xdi dCodePage:DWORD, dFlags:DWORD, pString:PSTRINGA
  xor edi, edi
  invoke MultiByteToWideChar, dCodePage, dFlags, pString, -1, NULL, 0
  .if eax != 0
    mov ebx, eax                                        ;Characters, including the ZTC
    lea eax, [2*ebx]
    MemAlloc eax
    .if xax != NULL
      mov xdi, xax
      invoke MultiByteToWideChar, dCodePage, dFlags, pString, -1, xdi, ebx
      .if eax == 0
        MemFree xdi
        xor edi, edi
      .endif
    .endif
  .endif
  mov xax, xdi
  ret
MbToNewWide endp

; --------------------------------------------------------------------------------------------------
; Procedure:  WideToNewUtf8
; Purpose:    Convert a WIDE string to a new UTF8 string.
; Arguments:  Arg1: -> Zero terminated WIDE string.
; Return:     xax -> New UTF8 string (release it with MemFree) or NULL if failed.

WideToNewUtf8 proc uses xbx xdi pString:PSTRINGW
  xor edi, edi
  invoke WideCharToMultiByte, CP_UTF8, 0, pString, -1, NULL, 0, NULL, NULL
  .if eax != 0
    mov ebx, eax                                        ;BYTEs, including the ZTC
    MemAlloc eax
    .if xax != NULL
      mov xdi, xax
      invoke WideCharToMultiByte, CP_UTF8, 0, pString, -1, xdi, ebx, NULL, NULL
      .if eax == 0
        MemFree xdi
        xor edi, edi
      .endif
    .endif
  .endif
  mov xax, xdi
  ret
WideToNewUtf8 endp

; --------------------------------------------------------------------------------------------------
; Procedure:  CtrlGetTextUtf8
; Purpose:    Return the text of a WIDE control as a new UTF8 string.
; Arguments:  Arg1: Control HWND.
; Return:     xax -> New UTF8 string (release it with MemFree) or NULL if failed.

CtrlGetTextUtf8 proc uses xbx xdi xsi hCtrl:HWND
  xor edi, edi
  invoke SendMessageW, hCtrl, WM_GETTEXTLENGTH, 0, 0
  lea ebx, [eax + 1]                                    ;Characters, including the ZTC
  lea eax, [2*ebx]
  MemAlloc eax
  .if xax != NULL
    mov xsi, xax
    invoke SendMessageW, hCtrl, WM_GETTEXT, xbx, xsi
    invoke WideToNewUtf8, xsi
    mov xdi, xax
    MemFree xsi
  .endif
  mov xax, xdi
  ret
CtrlGetTextUtf8 endp

; --------------------------------------------------------------------------------------------------
; Procedure:  OutputText
; Purpose:    Append an UTF8 string to the Output RichEdit control using the current format.
; Arguments:  Arg1: -> lua_State
;             Arg2: -> UTF8 string or NULL.
;             Arg3: TRUE to append a CRLF.
; Return:     Nothing.
; Note:       Runs in the script thread; SendMessage is executed by the GUI thread.

OutputText proc uses xbx xdi xsi pLuaState:ptr lua_State, pText:PSTRINGA, dNewLine:DWORD
  LuaHost_FromState xax, pLuaState                      ;-> LuaHost
  mov xsi, [xax].$Obj(LuaHost).pOwner                   ;-> Application
  mov xbx, $invoke(GetDlgItem, [xsi].$Obj(Application).hWnd, IDC_RED_OUTPUT)

  lea xax, [xsi].$Obj(Application).CFD
  invoke SendMessageW, xbx, EM_SETCHARFORMAT, SCF_SELECTION, xax
  .if pText != NULL
    invoke MbToNewWide, CP_UTF8, 0, pText               ;Invalid sequences become U+FFFD
    .if xax != NULL
      mov xdi, xax
      invoke SendMessageW, xbx, EM_REPLACESEL, TRUE, xdi
      MemFree xdi
    .endif
  .endif
  .if dNewLine != FALSE
    invoke SendMessageW, xbx, EM_REPLACESEL, TRUE, $OfsCStrW(CRLF)
  .endif
  invoke SendMessageW, xbx, EM_SCROLLCARET, 0, 0        ;Move caret into view
  ret
OutputText endp

; --------------------------------------------------------------------------------------------------
; Procedure:  lua_RGB
; Purpose:    Return a decimal value from an rgb triplet.
; Arguments:  Arg1: -> lua_State
; Return:     eax = Number of arguments passed on the lua stack.

lua_RGB proc uses xbx pLuaState:ptr lua_State
  invoke luaL_checkinteger, pLuaState, 1                ;Get first stack argument and check it
  and eax, 255
  mov ebx, eax
  invoke luaL_checkinteger, pLuaState, 2                ;Get second stack argument and check it
  and eax, 255
  shl eax, 8
  add ebx, eax
  invoke luaL_checkinteger, pLuaState, 3                ;Get third stack argument and check it
  and eax, 255
  shl eax, 16
  add ebx, eax                                          ;Upper half of xbx is zero
  invoke lua_pushinteger, pLuaState, xbx

  mov eax, 1
  ret
lua_RGB endp

; --------------------------------------------------------------------------------------------------
; Procedure:  OutputClear
; Purpose:    Clear Output RichEdit control content.
; Arguments:  Arg1: -> lua_State
; Return:     eax = Number of arguments passed on the lua stack.

OutputClear proc uses xbx pLuaState:ptr lua_State
  LuaHost_FromState xax, pLuaState                      ;-> LuaHost
  mov xcx, [xax].$Obj(LuaHost).pOwner
  mov xbx, $invoke(GetDlgItem, [xcx].$Obj(Application).hWnd, IDC_RED_OUTPUT)
  invoke SendMessageW, xbx, EM_SETSEL, 0, -1
  invoke SendMessageW, xbx, WM_CLEAR, 0, 0
  invoke SendMessageW, xbx, EM_SCROLLCARET, 0, 0        ;Move caret into view
  xor eax, eax                                          ;No arguments
  ret
OutputClear endp

; --------------------------------------------------------------------------------------------------
; Procedure:  OutputSetBackColor
; Purpose:    Set the background color of the Output RichEdit control.
; Arguments:  Arg1: -> lua_State
; Return:     eax = Number of arguments passed on the lua stack.

OutputSetBackColor proc uses xbx pLuaState:ptr lua_State
  LuaHost_FromState xax, pLuaState                      ;-> LuaHost
  mov xbx, [xax].$Obj(LuaHost).pOwner
  invoke luaL_checkinteger, pLuaState, 1                ;Get first stack argument and check it
  mov [xbx].$Obj(Application).CFD.crBackColor, eax
  xor eax, eax                                          ;No arguments
  ret
OutputSetBackColor endp

; --------------------------------------------------------------------------------------------------
; Procedure:  OutputSetTextColor
; Purpose:    Set the text color of the Output RichEdit control.
; Arguments:  Arg1: -> lua_State
; Return:     eax = Number of arguments passed on the lua stack.

OutputSetTextColor proc uses xbx pLuaState:ptr lua_State
  LuaHost_FromState xax, pLuaState                      ;-> LuaHost
  mov xbx, [xax].$Obj(LuaHost).pOwner
  invoke luaL_checkinteger, pLuaState, 1                ;Get first stack argument and check it
  mov [xbx].$Obj(Application).CFD.crTextColor, eax
  xor eax, eax                                          ;No arguments
  ret
OutputSetTextColor endp

; --------------------------------------------------------------------------------------------------
; Procedure:  OutputSetFont
; Purpose:    Set the text font of the Output RichEdit control.
; Arguments:  Arg1: -> lua_State
;             Lua args: face name (UTF8), size in points, effects (FONT_xxx).
; Return:     eax = Number of arguments passed on the lua stack.
; Note:       All Lua arguments are checked first, since a failing check does not return.

OutputSetFont proc uses xbx xdi xsi pLuaState:ptr lua_State
  invoke luaL_checklstring, pLuaState, 1, NULL          ;Face name
  mov xsi, xax
  invoke luaL_checkinteger, pLuaState, 2                ;Size [pt]
  mov edi, eax
  invoke luaL_checkinteger, pLuaState, 3                ;Effects
  mov ebx, eax

  LuaHost_FromState xax, pLuaState                      ;-> LuaHost
  mov xcx, [xax].$Obj(LuaHost).pOwner                   ;-> Application
  mov [xcx].$Obj(Application).CFD.dwEffects, ebx
  imul edi, edi, 20                                     ;Points => twips
  mov [xcx].$Obj(Application).CFD.yHeight, edi

  ;Bounded copy of the face name (szFaceName holds LF_FACESIZE WIDE chars)
  lea xbx, [xcx].$Obj(Application).CFD.szFaceName
  invoke MultiByteToWideChar, CP_UTF8, 0, xsi, -1, xbx, LF_FACESIZE
  .if eax == 0                                          ;Too long: truncate
    mov CHRW ptr [xbx + (LF_FACESIZE - 1)*sizeof CHRW], 0
  .endif

  xor eax, eax                                          ;No arguments
  ret
OutputSetFont endp

; --------------------------------------------------------------------------------------------------
; Procedure:  OutputWrite
; Purpose:    Writes a string on the Output RichEdit control.
; Arguments:  Arg1: -> lua_State
; Return:     eax = Number of arguments passed on the lua stack.

OutputWrite proc pLuaState:ptr lua_State
  invoke luaL_checklstring, pLuaState, 1, NULL          ;Get first stack argument and check for str
  invoke OutputText, pLuaState, xax, FALSE
  xor eax, eax                                          ;No arguments
  ret
OutputWrite endp

; --------------------------------------------------------------------------------------------------
; Procedure:  OutputWriteLn
; Purpose:    Writes a string on the Output RichEdit control with a CRLF at the end.
; Arguments:  Arg1: -> lua_State
; Return:     eax = Number of arguments passed on the lua stack.

OutputWriteLn proc pLuaState:ptr lua_State
  invoke luaL_checklstring, pLuaState, 1, NULL          ;Get first stack argument and check for str
  invoke OutputText, pLuaState, xax, TRUE
  xor eax, eax                                          ;No arguments
  ret
OutputWriteLn endp

; --------------------------------------------------------------------------------------------------
; Procedure:  OutputPrint
; Purpose:    Replacement of the Lua "print" function. Writes all arguments, separated by TABs,
;             on the Output RichEdit control, followed by a CRLF.
; Arguments:  Arg1: -> lua_State
; Return:     eax = Number of arguments passed on the lua stack.

OutputPrint proc uses xbx xdi pLuaState:ptr lua_State
  mov edi, $32($invoke(lua_gettop, pLuaState))          ;Number of arguments
  mov ebx, 1
  .while SDWORD ptr ebx <= SDWORD ptr edi
    .if ebx > 1
      invoke OutputText, pLuaState, $OfsCStrA(TAB), FALSE
    .endif
    invoke luaL_tolstring, pLuaState, ebx, NULL         ;Pushes the value as string (__tostring)
    invoke OutputText, pLuaState, xax, FALSE
    invoke lua_settop, pLuaState, -2                    ;Pop it
    inc ebx
  .endw
  invoke OutputText, pLuaState, NULL, TRUE
  xor eax, eax                                          ;No arguments
  ret
OutputPrint endp
