; ==================================================================================================
; Title:      DxScriptDemo.asm
; Author:     G. Friedrich
; Version:    2.0.0
; Purpose:    ObjAsm Direct3D 11 demo 13: a Lua script controls the Direct3D scene.
; Notes:      Version 2.0.0, December 2026
;               - Direct3D 11 rewrite of the ObjAsm32 DX_13_Scripting demo (2007, D3D9).
;               - The settings come from ..\DxSetup.dxs (saved by DX_01_Setup). File/Setup changes
;                 them at runtime: the device and the scene are created again (D3D11App.Recreate).
;               - The scene is the rotating triangle of DX_03 (arrow keys move the camera).
;               - The original ran VBScript through the Windows Script Host (IActiveScript and a
;                 type library). Now the scripts are Lua 5.5.1, linked as static library
;                 (Lua551s.lib, LuaStatic551.inc): no DLL, no COM, no type library.
;               - The script window is the modeless "Lua script" window (View/Lua script). The script
;                 runs in its own thread with a new Lua state per run. It gets:
;                   Application.Clear()                       clear the output window
;                   Application.Write(text)                   write text (UTF-8)
;                   Application.Color(rgb)                    text color
;                   Application.Font(face, size, effects)     text font, effects FONT_BOLD, ...
;                   Application.Background                    clear color of the scene (read/write)
;                   Application.Sleep(ms)                     pause the script
;                   RGB(r, g, b), print(...)                  print writes a line to the output
;               - MyScript.lua (next to the executable) is loaded at start. It fades the background
;                 like the original. Load, Save, Run and Stop; a .lua file can also be dropped on the
;                 window. Files are UTF-8.
;               - Stop: a count hook ends the script with an error, and Application.Sleep waits on an
;                 event, so Stop and closing the application don't wait for a long Sleep.
;               - Script errors and the stop are written in red into the output window.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc   ;Include & initialize standard modules
SysSetup OOP, WIN64, WIDE_STRING, CPU(SSE2, FPU);, DEBUG(WND)            ;Load OOP files and OS related objects

;DX_DEBUG_LAYER equ 1                                   ;D3D11 debug layer messages
% include &COMPath&COM.inc
% include &IncPath&Windows\Shlwapi.inc
% include &IncPath&Windows\Richedit.inc
% include &IncPath&Windows\CommCtrl.inc
% include &IncPath&Windows\commdlg.inc
% include &IncPath&Lua\luaconf551.inc
% include &IncPath&Lua\lua551.inc
% include &IncPath&Lua\lualib551.inc
% include &IncPath&Lua\lauxlib551.inc
% include &IncPath&Lua\LuaStatic551.inc                 ;Static Lua library, no DLL needed

% includelib &LibPath&Windows\Comctl32.lib
% includelib &LibPath&Windows\Shell32.lib
% includelib &LibPath&Windows\Comdlg32.lib
% includelib &LibPath&Windows\Shlwapi.lib

include ..\Common\D3D11.inc
include ..\Common\D3D11Setup.inc
include ..\Common\DXMath.inc

;Load or build the following objects
MakeObjects Primer, Stream
MakeObjects WinPrimer, Window, Button, Hyperlink
MakeObjects Collection, DataCollection, SortedCollection, SortedDataCollection, XWCollection
MakeObjects Dialog, DialogModal, DialogModeless, TextView
MakeObjects WinApp, SdiApp

include DxScriptDemo_Shared.inc                         ;Application information
%CStr szAppTitle, "&APP_TITLE"
CStr szSetupFile, "..\DxSetup.dxs"                     ;Saved by DX_01_Setup
CStr szScriptFile, "MyScript.lua"                       ;Next to the executable
CStr szScriptCaption, "Lua script  -  "
CStr szLoadFilter, "Lua files (*.lua)", 0, "*.lua", 0, "All files (*.*)", 0, "*.*", 0
CStr szLuaExt, ".lua"

D3DAPP_WIDTH    equ   500
D3DAPP_HEIGHT   equ   350

WM_SCRIPT_DONE  equ   WM_APP + 1                        ;wParam = Lua result, lParam -> error (UTF-8)
SCRIPT_HOOK_COUNT equ 1000                              ;VM instructions between stop checks

include ..\Common\DialogDX11Setup.inc
include ..\Common\Direct3D11.inc
include ..\Common\D3D11Font.inc
include ..\Common\D3D11Camera.inc
include ..\Common\D3D11App.inc

VERTEX struct
  Pos       DXVECTOR3   <>
  dColor    DWORD       ?                               ;R8G8B8A8_UNORM: 0AABBGGRRh
VERTEX ends

.const
VertexList  VERTEX  {{ 0.0,  1.5,   0.0}, 0FF0000FFh}   ;Red
            VERTEX  {{ 1.0, -0.732, 0.0}, 0FF00FF00h}   ;Green
            VERTEX  {{-1.0, -0.732, 0.0}, 0FFFF0000h}   ;Blue
VERTEX_LIST_SIZE  equ  $ - VertexList

szPosition  CHRA  "POSITION", 0
szColor     CHRA  "COLOR", 0
InputLayout D3D11_INPUT_ELEMENT_DESC \
              {offset szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset szColor, 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, VERTEX.dColor, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}

vEye        DXVECTOR3   {0.0, 0.0,  0.0}
vLookAt     DXVECTOR3   {0.0, 0.0, 10.0}
vUpDir      DXVECTOR3   {0.0, 1.0,  0.0}
r4By255     REAL4       0.003921569                     ;1/255

.data
Setup       D3D11_SETUP   {}                            ;Current settings


; --------------------------------------------------------------------------------------------------
; Object:     Application
; Purpose:    Rotating triangle seen by a camera that the arrow keys move. A script sets the
;             background color.

Object Application,, D3D11App
  RedefineMethod    CreateScene
  RedefineMethod    Done
  RedefineMethod    Move,           REAL4
  RedefineMethod    ReleaseScene
  RedefineMethod    Render
  RedefineMethod    ResizeScene
  VirtualMethod     SetBackground,  DWORD

  RedefineMethod    OnCommand,      WPARAM, LPARAM

  DefineVariable    pFont,          $ObjPtr(D3D11Font),   NULL
  DefineVariable    pCamera,        $ObjPtr(D3D11Camera), NULL
  DefineVariable    pScript,        POINTER,    NULL    ;-> DialogScript
  DefineVariable    pVS,            POINTER,    NULL    ;ID3D11VertexShader
  DefineVariable    pPS,            POINTER,    NULL    ;ID3D11PixelShader
  DefineVariable    pLayout,        POINTER,    NULL    ;ID3D11InputLayout
  DefineVariable    pVB,            POINTER,    NULL    ;ID3D11Buffer (vertices)
  DefineVariable    pCB,            POINTER,    NULL    ;ID3D11Buffer (constants)
  DefineVariable    pRS,            POINTER,    NULL    ;ID3D11RasterizerState
  DefineVariable    r4Angle,        REAL4,      0.0
  DefineVariable    dBackground,    DWORD,      00202020h   ;COLORREF (0BBGGRRh)
ObjectEnd


; --------------------------------------------------------------------------------------------------
; Object:     DialogScript
; Purpose:    Modeless Lua script window: script editor, output window, Load/Save/Run/Stop.
;             The script runs in its own thread (ScriptThread).

Object DialogScript,, DialogModeless
  RedefineMethod    Done
  RedefineMethod    OnCommand,      WPARAM, LPARAM
  RedefineMethod    OnInitDialog,   WPARAM, LPARAM
  VirtualMethod     EnableControls, DWORD
  VirtualMethod     FileLoad,       PSTRING
  VirtualMethod     FileSave,       PSTRING
  VirtualMethod     OutputText,     PSTRINGA, DWORD, DWORD
  VirtualMethod     WaitForThread

  VirtualEvent      OnDropFiles,    WM_DROPFILES
  VirtualEvent      OnScriptDone,   WM_SCRIPT_DONE

  DefineVariable    hEditFont,      HFONT,      0
  DefineVariable    hThread,        HANDLE,     0       ;Script thread
  DefineVariable    hStopEvent,     HANDLE,     0       ;Set: stop, Application.Sleep returns
  DefineVariable    bStop,          DWORD,      FALSE   ;Checked by the count hook
  DefineVariable    pScriptText,    PSTRINGA,   NULL    ;UTF-8 script, freed by the thread
  DefineVariable    CFD,            CHARFORMAT2W, {sizeof CHARFORMAT2W}  ;Output text format
ObjectEnd


.code
; ==================================================================================================
;    Text helpers
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Procedure:  MbToNewWide
; Purpose:    Convert a multibyte string to a new WIDE string.
; Arguments:  Arg1: Code page (CP_UTF8, CP_ACP).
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
; Procedure:  CtrlGetTextUtf8
; Purpose:    Return the text of a WIDE control as a new UTF-8 string.
; Arguments:  Arg1: Control HWND.
; Return:     xax -> New UTF-8 string (release it with MemFree) or NULL if failed.

CtrlGetTextUtf8 proc uses xbx xdi xsi hCtrl:HWND
  xor edi, edi
  invoke SendMessageW, hCtrl, WM_GETTEXTLENGTH, 0, 0
  lea ebx, [eax + 1]                                    ;Characters, including the ZTC
  lea eax, [2*ebx]
  MemAlloc eax
  .if xax != NULL
    mov xsi, xax
    invoke SendMessageW, hCtrl, WM_GETTEXT, xbx, xsi
    invoke WideCharToMultiByte, CP_UTF8, 0, xsi, -1, NULL, 0, NULL, NULL
    .if eax != 0
      mov ebx, eax                                      ;BYTEs, including the ZTC
      MemAlloc eax
      .if xax != NULL
        mov xdi, xax
        invoke WideCharToMultiByte, CP_UTF8, 0, xsi, -1, xdi, ebx, NULL, NULL
      .endif
    .endif
    MemFree xsi
  .endif
  mov xax, xdi
  ret
CtrlGetTextUtf8 endp

; ==================================================================================================
;    Lua functions. They run in the script thread. The lua_State extra space holds -> DialogScript.
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_Hook
; Purpose:    Count hook: end the script with an error when Stop was pressed.
; Arguments:  Arg1: -> lua_State.
;             Arg2: -> lua_Debug.
; Return:     Nothing.

Lua_Hook proc pLuaState:ptr lua_State, pDebug:ptr lua_Debug
  mov xax, pLuaState
  mov xax, [xax - sizeof POINTER]                       ;-> DialogScript
  .if [xax].$Obj(DialogScript).bStop != FALSE
    invoke luaL_error, pLuaState, $OfsCStrA("Script stopped")
  .endif
  ret
Lua_Hook endp

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_RGB
; Purpose:    RGB(r, g, b) returns a COLORREF.
; Arguments:  Arg1: -> lua_State.
; Return:     eax = Number of results.

Lua_RGB proc uses xbx pLuaState:ptr lua_State
  invoke luaL_checkinteger, pLuaState, 1
  movzx ebx, al
  invoke luaL_checkinteger, pLuaState, 2
  movzx eax, al
  shl eax, 8
  or ebx, eax
  invoke luaL_checkinteger, pLuaState, 3
  movzx eax, al
  shl eax, 16
  or ebx, eax                                           ;Upper half of xbx is zero
  invoke lua_pushinteger, pLuaState, xbx
  mov eax, 1
  ret
Lua_RGB endp

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_Clear
; Purpose:    Application.Clear(): clear the output window and reset the text format.
; Arguments:  Arg1: -> lua_State.
; Return:     eax = Number of results.

Lua_Clear proc uses xbx pLuaState:ptr lua_State
  mov xax, pLuaState
  mov xbx, [xax - sizeof POINTER]                       ;-> DialogScript
  OCall xbx::DialogScript.OutputText, NULL, TRUE, FALSE
  xor eax, eax
  ret
Lua_Clear endp

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_Write
; Purpose:    Application.Write(text): append text to the output window.
; Arguments:  Arg1: -> lua_State.
; Return:     eax = Number of results.

Lua_Write proc uses xbx pLuaState:ptr lua_State
  invoke luaL_tolstring, pLuaState, 1, NULL             ;Any value, pushes a string
  mov xdx, pLuaState
  mov xbx, [xdx - sizeof POINTER]                       ;-> DialogScript
  OCall xbx::DialogScript.OutputText, xax, FALSE, FALSE
  xor eax, eax
  ret
Lua_Write endp

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_Print
; Purpose:    print(...): write all arguments, separated by TABs, and a new line.
; Arguments:  Arg1: -> lua_State.
; Return:     eax = Number of results.

Lua_Print proc uses xbx xdi xsi pLuaState:ptr lua_State
  mov xax, pLuaState
  mov xsi, [xax - sizeof POINTER]                       ;-> DialogScript
  mov edi, $32($invoke(lua_gettop, pLuaState))          ;Number of arguments
  mov ebx, 1
  .while SDWORD ptr ebx <= SDWORD ptr edi
    .if ebx > 1
      OCall xsi::DialogScript.OutputText, $OfsCStrA(9), FALSE, FALSE
    .endif
    invoke luaL_tolstring, pLuaState, ebx, NULL         ;Pushes the value as string
    OCall xsi::DialogScript.OutputText, xax, FALSE, FALSE
    invoke lua_settop, pLuaState, -2                    ;Pop it
    inc ebx
  .endw
  OCall xsi::DialogScript.OutputText, $OfsCStrA(13, 10), FALSE, FALSE
  xor eax, eax
  ret
Lua_Print endp

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_Color
; Purpose:    Application.Color(rgb): text color of the output window.
; Arguments:  Arg1: -> lua_State.
; Return:     eax = Number of results.

Lua_Color proc pLuaState:ptr lua_State
  invoke luaL_checkinteger, pLuaState, 1
  mov xdx, pLuaState
  mov xdx, [xdx - sizeof POINTER]                       ;-> DialogScript
  and eax, 00FFFFFFh
  mov [xdx].$Obj(DialogScript).CFD.crTextColor, eax
  xor eax, eax
  ret
Lua_Color endp

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_Font
; Purpose:    Application.Font(face, size, effects): text font of the output window.
; Arguments:  Arg1: -> lua_State.
; Return:     eax = Number of results.
; Note:       All arguments are checked first, since a failing check does not return.

Lua_Font proc uses xbx xdi xsi pLuaState:ptr lua_State
  invoke luaL_checklstring, pLuaState, 1, NULL          ;Face name (UTF-8)
  mov xsi, xax
  invoke luaL_checkinteger, pLuaState, 2                ;Size [pt]
  mov edi, eax
  invoke luaL_optinteger, pLuaState, 3, 0               ;Effects
  mov ebx, eax
  mov xax, pLuaState
  mov xcx, [xax - sizeof POINTER]                       ;-> DialogScript
  mov [xcx].$Obj(DialogScript).CFD.dwEffects, ebx
  imul edi, edi, 20                                     ;Points => twips
  mov [xcx].$Obj(DialogScript).CFD.yHeight, edi
  lea xbx, [xcx].$Obj(DialogScript).CFD.szFaceName
  invoke MultiByteToWideChar, CP_UTF8, 0, xsi, -1, xbx, LF_FACESIZE
  .if eax == 0                                          ;Too long: truncate
    mov CHRW ptr [xbx + (LF_FACESIZE - 1)*sizeof CHRW], 0
  .endif
  xor eax, eax
  ret
Lua_Font endp

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_Sleep
; Purpose:    Application.Sleep(ms): pause the script. Returns at once after Stop.
; Arguments:  Arg1: -> lua_State.
; Return:     eax = Number of results.

Lua_Sleep proc pLuaState:ptr lua_State
  invoke luaL_checkinteger, pLuaState, 1
  .if SDWORD ptr eax < 0
    xor eax, eax
  .endif
  mov xdx, pLuaState
  mov xdx, [xdx - sizeof POINTER]                       ;-> DialogScript
  invoke WaitForSingleObject, [xdx].$Obj(DialogScript).hStopEvent, eax
  xor eax, eax
  ret
Lua_Sleep endp

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_Index
; Purpose:    __index of Application: reading Application.Background.
; Arguments:  Arg1: -> lua_State (table, key).
; Return:     eax = Number of results.

Lua_Index proc pLuaState:ptr lua_State
  invoke lua_tolstring, pLuaState, 2, NULL
  .if xax != NULL
    invoke StrCompA, xax, $OfsCStrA("Background")
    .if eax == 0
      mov xax, pLuaState
      mov xax, [xax - sizeof POINTER]                   ;-> DialogScript
      mov xax, [xax].$Obj(DialogScript).pOwner          ;-> Application
      mov eax, [xax].$Obj(Application).dBackground      ;Upper half of xax is zero
      invoke lua_pushinteger, pLuaState, xax
      mov eax, 1
      ret
    .endif
  .endif
  invoke lua_pushnil, pLuaState
  mov eax, 1
  ret
Lua_Index endp

; --------------------------------------------------------------------------------------------------
; Procedure:  Lua_NewIndex
; Purpose:    __newindex of Application: Application.Background = rgb. Other keys are stored in
;             the table.
; Arguments:  Arg1: -> lua_State (table, key, value).
; Return:     eax = Number of results.

Lua_NewIndex proc uses xbx pLuaState:ptr lua_State
  invoke lua_tolstring, pLuaState, 2, NULL
  .if xax != NULL
    invoke StrCompA, xax, $OfsCStrA("Background")
    .if eax == 0
      invoke luaL_checkinteger, pLuaState, 3
      mov ebx, eax
      mov xax, pLuaState
      mov xax, [xax - sizeof POINTER]                   ;-> DialogScript
      mov xax, [xax].$Obj(DialogScript).pOwner          ;-> Application
      OCall xax::Application.SetBackground, ebx
      xor eax, eax
      ret
    .endif
  .endif
  invoke lua_rawset, pLuaState, 1
  xor eax, eax
  ret
Lua_NewIndex endp

; --------------------------------------------------------------------------------------------------
; Procedure:  SetFunction
; Purpose:    Store a C function in the table on top of the Lua stack.
; Arguments:  Arg1: -> lua_State.
;             Arg2: -> Field name (ANSI).
;             Arg3: -> C function.
; Return:     Nothing.

SetFunction proc pLuaState:ptr lua_State, pName:PSTRINGA, pFunction:POINTER
  invoke lua_pushcclosure, pLuaState, pFunction, 0
  invoke lua_setfield, pLuaState, -2, pName
  ret
SetFunction endp

; --------------------------------------------------------------------------------------------------
; Procedure:  ScriptThread
; Purpose:    Run the script in a new Lua state and post WM_SCRIPT_DONE.
; Arguments:  Arg1: -> DialogScript.
; Return:     eax = Lua result.

ScriptThread proc uses xbx xdi xsi pDialog:POINTER
  local dResult:DWORD, pError:PSTRINGA

  mov xsi, pDialog
  mov dResult, LUA_ERRMEM
  mov pError, NULL
  mov xbx, $invoke(luaL_newstate)
  .if xbx != NULL
    mov [xbx - sizeof POINTER], xsi                     ;-> DialogScript in the extra space
    luaL_openlibs xbx
    invoke lua_sethook, xbx, addr Lua_Hook, LUA_MASKCOUNT, SCRIPT_HOOK_COUNT

    ;Globals: RGB, print, font effects
    invoke lua_pushcclosure, xbx, addr Lua_RGB, 0
    invoke lua_setglobal, xbx, $OfsCStrA("RGB")
    invoke lua_pushcclosure, xbx, addr Lua_Print, 0
    invoke lua_setglobal, xbx, $OfsCStrA("print")
    invoke lua_pushinteger, xbx, CFE_BOLD
    invoke lua_setglobal, xbx, $OfsCStrA("FONT_BOLD")
    invoke lua_pushinteger, xbx, CFE_ITALIC
    invoke lua_setglobal, xbx, $OfsCStrA("FONT_ITALIC")
    invoke lua_pushinteger, xbx, CFE_UNDERLINE
    invoke lua_setglobal, xbx, $OfsCStrA("FONT_UNDERLINE")
    invoke lua_pushinteger, xbx, CFE_STRIKEOUT
    invoke lua_setglobal, xbx, $OfsCStrA("FONT_STRIKEOUT")

    ;Application table with a metatable for the Background property
    invoke lua_createtable, xbx, 0, 6
    invoke SetFunction, xbx, $OfsCStrA("Clear"), addr Lua_Clear
    invoke SetFunction, xbx, $OfsCStrA("Write"), addr Lua_Write
    invoke SetFunction, xbx, $OfsCStrA("Color"), addr Lua_Color
    invoke SetFunction, xbx, $OfsCStrA("Font"), addr Lua_Font
    invoke SetFunction, xbx, $OfsCStrA("Sleep"), addr Lua_Sleep
    invoke lua_createtable, xbx, 0, 2
    invoke SetFunction, xbx, $OfsCStrA("__index"), addr Lua_Index
    invoke SetFunction, xbx, $OfsCStrA("__newindex"), addr Lua_NewIndex
    invoke lua_setmetatable, xbx, -2
    invoke lua_setglobal, xbx, $OfsCStrA("Application")

    mov xdi, [xsi].$Obj(DialogScript).pScriptText
    invoke StrLengthA, xdi
    invoke luaL_loadbufferx, xbx, xdi, xax, $OfsCStrA("=script"), NULL
    .if eax == LUA_OK
      invoke lua_pcallk, xbx, 0, 0, 0, 0, NULL
    .endif
    mov dResult, eax
    .if eax != LUA_OK
      invoke lua_tolstring, xbx, -1, NULL
      .if xax != NULL
        mov pError, $invoke(StrNewA, xax)
      .endif
    .endif
    invoke lua_close, xbx
  .endif

  mov xax, [xsi].$Obj(DialogScript).pScriptText
  mov [xsi].$Obj(DialogScript).pScriptText, NULL
  MemFree xax
  invoke PostMessage, [xsi].$Obj(DialogScript).hWnd, WM_SCRIPT_DONE, dResult, pError
  .if eax == FALSE                                      ;Window gone
    .if pError != NULL
      invoke StrDispose, pError
    .endif
  .endif
  mov eax, dResult
  ret
ScriptThread endp

; ==================================================================================================
;    Application implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Application.CreateScene
; Purpose:    Create the font, the camera, the shaders, the buffers, the rasterizer state and the
;             Lua script window.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method Application.CreateScene, uses xbx xdi xsi
  local pDevice:POINTER, pSource:POINTER, xSize:XWORD, RD:D3D11_RASTERIZER_DESC, Rect:RECT

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  OCall xsi.SetBackground, [xsi].dBackground

  mov xdi, $New(D3D11Font)
  mov [xsi].pFont, xdi
  OCall xdi::D3D11Font.Init, xsi, xbx, $OfsCStr("Arial"), 20, FW_BOLD
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  mov xdi, $New(D3D11Camera)
  mov [xsi].pCamera, xdi
  OCall xdi::D3D11Camera.Init, xsi
  OCall xdi::D3D11Camera.LookAtPoint, offset vEye, offset vLookAt, offset vUpDir
  m2m [xdi].$Obj(D3D11Camera).r4FOV, $CReal4(1.5), eax

  invoke DX_GetResource, $OfsCStr("SHADER"), addr xSize
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov pSource, xax
  OCall xbx::Direct3D11.CreateShaders, pSource, xSize, offset InputLayout, lengthof InputLayout, \
                                       addr [xsi].pVS, addr [xsi].pLayout, addr [xsi].pPS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, VERTEX_LIST_SIZE, \
                                      offset VertexList, D3D11_USAGE_IMMUTABLE, addr [xsi].pVB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_CONSTANT_BUFFER, sizeof DXMATRIX, \
                                      NULL, D3D11_USAGE_DEFAULT, addr [xsi].pCB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_SOLID
  mov RD.CullMode, D3D11_CULL_NONE
  mov RD.DepthClipEnable, TRUE
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  ;The script window lives as long as the application (a running script survives File/Setup)
  .if [xsi].pScript == NULL
    mov xdi, $New(DialogScript)
    mov [xsi].pScript, xdi
    OCall xdi::DialogScript.Init, xsi, [xsi].hWnd, $OfsCStr("DIALOG_SCRIPT"), \
                                  addr [xsi].hActiveMlsDlg
    OCall xdi::DialogScript.Show
    ;Right of the main window
    invoke GetWindowRect, [xsi].hWnd, addr Rect
    invoke SetWindowPos, [xdi].$Obj(DialogScript).hWnd, 0, Rect.right, Rect.top, 0, 0, \
                         SWP_NOSIZE or SWP_NOZORDER or SWP_NOACTIVATE
    invoke ShowWindow, [xdi].$Obj(DialogScript).hWnd, SW_SHOWNOACTIVATE
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Done
; Purpose:    Stop the script and destroy the script window object after the windows are gone.
; Arguments:  None.
; Return:     Nothing.

Method Application.Done, uses xsi
  SetObject xsi
  ACall xsi.Done
  .if [xsi].pScript != NULL
    Destroy [xsi].pScript
    mov [xsi].pScript, NULL
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Move
; Purpose:    Read the arrow keys, move the camera and turn the triangle (half a turn per second).
; Arguments:  Arg1: Time since the last frame in seconds.
; Return:     Nothing.

Method Application.Move, uses xbx xdi xsi, r4Delta:REAL4
  local r4Value:REAL4

  SetObject xsi
  fld [xsi].r4Time
  fldpi
  fmulp st(1), st(0)
  fstp [xsi].r4Angle

  mov xbx, [xsi].pCamera
  invoke GetForegroundWindow
  .if xax == [xsi].hWnd
    ;Up and down together cancel each other
    xor edi, edi
    invoke GetAsyncKeyState, VK_UP
    .if ax & 8000h
      inc edi
    .endif
    invoke GetAsyncKeyState, VK_DOWN
    .if ax & 8000h
      dec edi
    .endif
    .if edi != 0
      m2m r4Value, $CReal4(5.0), eax                    ;Units / s^2
      .if SDWORD ptr edi < 0
        xor DWORD ptr r4Value, 80000000h                ;Negate
      .endif
      m2m [xbx].$Obj(D3D11Camera).vLinAcc.z, r4Value, eax
      or [xbx].$Obj(D3D11Camera).dFlags, CAM_LIN_ACTING
    .endif

    xor edi, edi
    invoke GetAsyncKeyState, VK_RIGHT
    .if ax & 8000h
      inc edi
    .endif
    invoke GetAsyncKeyState, VK_LEFT
    .if ax & 8000h
      dec edi
    .endif
    .if edi != 0
      m2m r4Value, $CReal4(2.0), eax                    ;Radians / s^2
      .if SDWORD ptr edi < 0
        xor DWORD ptr r4Value, 80000000h
      .endif
      m2m [xbx].$Obj(D3D11Camera).vRotAcc.y, r4Value, eax
      or [xbx].$Obj(D3D11Camera).dFlags, CAM_ROT_ACTING
    .endif
  .endif
  OCall xbx::D3D11Camera.Update, r4Delta
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.OnCommand
; Purpose:    Event procedure for WM_COMMAND: File/Setup and View/Lua script, the rest goes to
;             D3D11App.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method Application.OnCommand, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  mov xax, wParam
  .if ax == IDM_FILE_SETUP
    mov xbx, $New(DialogDX11Setup)
    OCall xbx::DialogDX11Setup.Init, xsi, [xsi].hWnd, offset Setup, NULL
    OCall xbx::DialogDX11Setup.Show
    .if eax == IDOK
      OCall xsi.Recreate, offset Setup
    .else
      invoke QueryPerformanceCounter, addr [xsi].qLast  ;Don't jump over the time in the dialog
    .endif
    Destroy xbx
    xor eax, eax

  .elseif ax == IDM_VIEW_SCRIPT
    .if [xsi].pScript != NULL
      mov xax, [xsi].pScript
      invoke ShowWindow, [xax].$Obj(DialogScript).hWnd, SW_SHOW
    .endif
    xor eax, eax

  .else
    ACall xsi.OnCommand, wParam, lParam
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ReleaseScene
; Purpose:    Release the scene resources.
; Arguments:  None.
; Return:     Nothing.

Method Application.ReleaseScene, uses xsi
  SetObject xsi
  SAFE_RELEASE_AND_NULLIFY [xsi].pRS
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pLayout
  SAFE_RELEASE_AND_NULLIFY [xsi].pPS
  SAFE_RELEASE_AND_NULLIFY [xsi].pVS
  .if [xsi].pCamera != NULL
    Destroy [xsi].pCamera
    mov [xsi].pCamera, NULL
  .endif
  .if [xsi].pFont != NULL
    Destroy [xsi].pFont
    mov [xsi].pFont, NULL
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Render
; Purpose:    Draw the triangle 2 units in front of the origin and the help text.
; Arguments:  None.
; Return:     Nothing.

Method Application.Render, uses xbx xdi xsi
  local pContext:POINTER, mWorld:DXMATRIX, mTrans:DXMATRIX, dStride:DWORD, dOffset:DWORD

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  mov xdi, [xsi].pCamera

  invoke DXM_MatrixRotationY, addr mWorld, [xsi].r4Angle
  invoke DXM_MatrixTranslation, addr mTrans, $CReal4(0.0), $CReal4(0.0), $CReal4(2.0)
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr mTrans
  invoke DXM_MatrixMultiply, addr mWorld, addr mWorld, addr [xdi].$Obj(D3D11Camera).mViewProj
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, addr mWorld, 0, 0

  mov dStride, sizeof VERTEX
  mov dOffset, 0
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pVB, addr dStride, \
                                                          addr dOffset
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRS
  ICall pContext::ID3D11DeviceContext.Draw, 3, 0

  mov xdi, [xsi].pFont
  OCall xdi::D3D11Font.BeginText
  OCall xdi::D3D11Font.DrawAt, 10, 10, $OfsCStr("Use the arrow keys to move the camera"), \
                              0FF8080FFh
  OCall xdi::D3D11Font.DrawAt, 10, 34, $OfsCStr("View/Lua script: run a Lua script"), \
                              0FF8080FFh
  OCall xdi::D3D11Font.EndText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.ResizeScene
; Purpose:    Adapt the camera projection to the new back buffer size.
; Arguments:  None.
; Return:     Nothing.

Method Application.ResizeScene, uses xsi
  SetObject xsi
  OCall [xsi].pCamera::D3D11Camera.SetProjection, [xsi].dWidth, [xsi].dHeight
  OCall [xsi].pCamera::D3D11Camera.Update, $CReal4(0.0)
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.SetBackground
; Purpose:    Set the clear color. Called by the script thread too: the 3 floats are written one
;             by one, a frame may show a mix of the old and the new color.
; Arguments:  Arg1: COLORREF (0BBGGRRh).
; Return:     Nothing.

Method Application.SetBackground,, dColor:DWORD
  SetObject xcx
  mov eax, dColor
  and eax, 00FFFFFFh
  mov [xcx].dBackground, eax
  movzx edx, al                                         ;Red
  cvtsi2ss xmm0, edx
  mulss xmm0, r4By255
  movss [xcx].r4ClearColor[0], xmm0
  movzx edx, ah                                         ;Green
  cvtsi2ss xmm0, edx
  mulss xmm0, r4By255
  movss [xcx].r4ClearColor[4], xmm0
  shr eax, 16                                           ;Blue
  cvtsi2ss xmm0, eax
  mulss xmm0, r4By255
  movss [xcx].r4ClearColor[8], xmm0
MethodEnd

; ==================================================================================================
;    DialogScript implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.Done
; Purpose:    Stop a running script, wait for its thread and release the resources.
; Arguments:  None.
; Return:     Nothing.

Method DialogScript.Done, uses xsi
  SetObject xsi
  OCall xsi.WaitForThread
  .if [xsi].hStopEvent != 0
    invoke CloseHandle, [xsi].hStopEvent
  .endif
  .if [xsi].hEditFont != 0
    invoke DeleteObject, [xsi].hEditFont
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.EnableControls
; Purpose:    Enable the controls for editing or for a running script.
; Arguments:  Arg1: TRUE while a script runs.
; Return:     Nothing.

Method DialogScript.EnableControls, uses xbx xsi, bRunning:DWORD
  SetObject xsi
  xor ebx, ebx
  .if bRunning == FALSE
    inc ebx                                             ;ebx = editing enabled
  .endif
  invoke GetDlgItem, [xsi].hWnd, IDC_BTN_LOAD
  invoke EnableWindow, xax, ebx
  invoke GetDlgItem, [xsi].hWnd, IDC_BTN_SAVE
  invoke EnableWindow, xax, ebx
  invoke GetDlgItem, [xsi].hWnd, IDC_BTN_RUN
  invoke EnableWindow, xax, ebx
  invoke GetDlgItem, [xsi].hWnd, IDC_BTN_STOP
  invoke EnableWindow, xax, bRunning
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_RED_SCRIPT, EM_SETREADONLY, bRunning, 0
  .if bRunning != FALSE
    invoke GetDlgItem, [xsi].hWnd, IDC_BTN_STOP
  .else
    invoke GetDlgItem, [xsi].hWnd, IDC_BTN_RUN
  .endif
  invoke SendMessage, [xsi].hWnd, WM_NEXTDLGCTL, xax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.FileLoad
; Purpose:    Load a script file (UTF-8, ANSI as fallback) into the script editor.
; Arguments:  Arg1: -> File name.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method DialogScript.FileLoad, uses xbx xdi xsi, pFileName:PSTRING
  local hFile:HANDLE, dFileSize:DWORD, dBytesRead:DWORD, pWide:POINTER, cBuffer[MAX_PATH + 32]:CHR

  SetObject xsi
  xor ebx, ebx
  invoke CreateFile, pFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, \
                     FILE_ATTRIBUTE_NORMAL, 0
  .if xax != INVALID_HANDLE_VALUE
    mov hFile, xax
    invoke GetFileSize, xax, NULL
    .if eax != -1
      mov dFileSize, eax
      inc eax                                           ;Room for the ZTC
      MemAlloc eax
      .if xax != NULL
        mov xdi, xax
        invoke ReadFile, hFile, xdi, dFileSize, addr dBytesRead, NULL
        mov ecx, dBytesRead
        .if eax != FALSE && ecx == dFileSize
          mov BYTE ptr [xdi + xcx], 0                   ;ZTC
          ;Skip a UTF-8 BOM
          mov xax, xdi
          .if ecx >= 3 && BYTE ptr [xax] == 0EFh && BYTE ptr [xax + 1] == 0BBh && \
                          BYTE ptr [xax + 2] == 0BFh
            add xax, 3
          .endif
          invoke MbToNewWide, CP_UTF8, MB_ERR_INVALID_CHARS, xax
          .if xax == NULL
            invoke MbToNewWide, CP_ACP, 0, xdi          ;Not UTF-8
          .endif
          .if xax != NULL
            mov pWide, xax
            invoke SetDlgItemTextW, [xsi].hWnd, IDC_RED_SCRIPT, pWide
            MemFree pWide
            invoke StrCCopy, addr cBuffer, offset szScriptCaption, lengthof cBuffer
            invoke PathFindFileName, pFileName
            lea xcx, cBuffer
            invoke StrCECat, xcx, xax, lengthof cBuffer
            invoke SetWindowText, [xsi].hWnd, addr cBuffer
            inc ebx
          .endif
        .endif
        MemFree xdi
      .endif
    .endif
    invoke CloseHandle, hFile
  .endif
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.FileSave
; Purpose:    Save the script editor content as UTF-8 file (no BOM).
; Arguments:  Arg1: -> File name.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method DialogScript.FileSave, uses xbx xdi xsi, pFileName:PSTRING
  local hFile:HANDLE, dBytesWritten:DWORD, dLength:DWORD

  SetObject xsi
  xor ebx, ebx
  invoke GetDlgItem, [xsi].hWnd, IDC_RED_SCRIPT
  invoke CtrlGetTextUtf8, xax
  .if xax != NULL
    mov xdi, xax
    invoke CreateFile, pFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, \
                       FILE_ATTRIBUTE_NORMAL, 0
    .if xax != INVALID_HANDLE_VALUE
      mov hFile, xax
      mov dLength, $32($invoke(StrLengthA, xdi))
      invoke WriteFile, hFile, xdi, dLength, addr dBytesWritten, NULL
      mov ebx, eax
      invoke CloseHandle, hFile
    .endif
    MemFree xdi
  .endif
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.OnCommand
; Purpose:    Event procedure for WM_COMMAND.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method DialogScript.OnCommand, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local OFN:OPENFILENAME, cFile[MAX_PATH]:CHR

  SetObject xsi
  mov xax, wParam
  .if ax == IDCANCEL                                    ;Close and [X] only hide the window
    invoke ShowWindow, [xsi].hWnd, SW_HIDE
    xor eax, eax

  .elseif ax == IDC_BTN_LOAD || ax == IDC_BTN_SAVE
    mov ebx, eax
    invoke MemZero, addr OFN, sizeof OFN
    mov OFN.lStructSize, sizeof OPENFILENAME
    m2m OFN.hwndOwner, [xsi].hWnd, xax
    c2m OFN.lpstrFilter, offset szLoadFilter, xax
    lea xax, cFile
    mov OFN.lpstrFile, xax
    mov OFN.nMaxFile, lengthof cFile
    c2m OFN.lpstrDefExt, $OfsCStr("lua"), xax
    mov cFile, 0
    .if bx == IDC_BTN_LOAD
      c2m OFN.lpstrTitle, $OfsCStr("Load a Lua script"), xax
      mov OFN.Flags, OFN_EXPLORER or OFN_FILEMUSTEXIST or OFN_HIDEREADONLY
      invoke GetOpenFileName, addr OFN
      .if eax != FALSE
        OCall xsi.FileLoad, addr cFile
      .endif
    .else
      c2m OFN.lpstrTitle, $OfsCStr("Save the Lua script"), xax
      mov OFN.Flags, OFN_EXPLORER or OFN_OVERWRITEPROMPT or OFN_HIDEREADONLY
      invoke GetSaveFileName, addr OFN
      .if eax != FALSE
        OCall xsi.FileSave, addr cFile
      .endif
    .endif
    xor eax, eax

  .elseif ax == IDC_BTN_RUN
    .if [xsi].hThread == 0
      invoke GetDlgItem, [xsi].hWnd, IDC_RED_SCRIPT
      invoke CtrlGetTextUtf8, xax                       ;The script thread frees it
      .if xax != NULL
        mov [xsi].pScriptText, xax
        mov [xsi].bStop, FALSE
        invoke ResetEvent, [xsi].hStopEvent
        OCall xsi.EnableControls, TRUE
        invoke CreateThread, NULL, 0, offset ScriptThread, xsi, 0, NULL
        .if xax != 0
          mov [xsi].hThread, xax
        .else
          MemFree [xsi].pScriptText
          mov [xsi].pScriptText, NULL
          OCall xsi.EnableControls, FALSE
        .endif
      .endif
    .endif
    xor eax, eax

  .elseif ax == IDC_BTN_STOP
    mov [xsi].bStop, TRUE
    invoke SetEvent, [xsi].hStopEvent
    xor eax, eax

  .else
    xor eax, eax
    inc eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.OnDropFiles
; Purpose:    Event procedure for WM_DROPFILES: load a dropped .lua file.
; Arguments:  Arg1: HDROP.
;             Arg2: Unused.
; Return:     eax = Zero.

Method DialogScript.OnDropFiles, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  local cFile[MAX_PATH]:CHR

  SetObject xsi
  .if [xsi].hThread == 0                                ;Not while a script runs
    invoke DragQueryFile, wParam, 0, addr cFile, lengthof cFile
    .if eax != 0
      invoke PathFindExtension, addr cFile
      invoke StrIComp, xax, offset szLuaExt
      .if eax == 0
        OCall xsi.FileLoad, addr cFile
      .endif
    .endif
  .endif
  invoke DragFinish, wParam
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.OnInitDialog
; Purpose:    Event procedure for WM_INITDIALOG: editor font, stop event and MyScript.lua.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = FALSE (the focus is not set).

Method DialogScript.OnInitDialog, uses xsi, wParam:WPARAM, lParam:LPARAM
  local LogFnt:LOGFONT, hDC:HDC, cFile[MAX_PATH]:CHR

  SetObject xsi
  mov [xsi].hStopEvent, $invoke(CreateEvent, NULL, TRUE, FALSE, NULL)

  ;Script editor font: Lucida Console 10 pt
  invoke MemZero, addr LogFnt, sizeof LogFnt
  FillString LogFnt.lfFaceName, <Lucida Console>
  mov hDC, $invoke(GetDC, [xsi].hWnd)
  invoke GetDeviceCaps, hDC, LOGPIXELSY
  invoke MulDiv, 10, eax, -72
  mov LogFnt.lfHeight, eax
  mov LogFnt.lfCharSet, DEFAULT_CHARSET
  mov LogFnt.lfQuality, CLEARTYPE_QUALITY
  mov [xsi].hEditFont, $invoke(CreateFontIndirect, addr LogFnt)
  invoke ReleaseDC, [xsi].hWnd, hDC
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_RED_SCRIPT, WM_SETFONT, [xsi].hEditFont, FALSE
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_RED_SCRIPT, EM_SETTEXTMODE, TM_PLAINTEXT, 0

  OCall xsi.OutputText, NULL, TRUE, FALSE               ;Default output format
  OCall xsi.EnableControls, FALSE

  invoke DX_ModulePath, addr cFile, offset szScriptFile
  OCall xsi.FileLoad, addr cFile
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.OnScriptDone
; Purpose:    Event procedure for WM_SCRIPT_DONE: the script thread ended.
; Arguments:  Arg1: Lua result.
;             Arg2: -> Error message (UTF-8, StrNewA) or NULL.
; Return:     eax = Zero.

Method DialogScript.OnScriptDone, uses xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  .if [xsi].hThread != 0
    invoke WaitForSingleObject, [xsi].hThread, INFINITE ;Only has to return
    invoke CloseHandle, [xsi].hThread
    mov [xsi].hThread, 0
  .endif
  .if lParam != NULL
    OCall xsi.OutputText, $OfsCStrA(13, 10), FALSE, TRUE
    OCall xsi.OutputText, lParam, FALSE, TRUE
    OCall xsi.OutputText, $OfsCStrA(13, 10), FALSE, TRUE
    invoke StrDispose, lParam
  .endif
  OCall xsi.EnableControls, FALSE
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.OutputText
; Purpose:    Append UTF-8 text to the output window. Called by the script thread too: the
;             SendMessage calls are executed by the GUI thread.
; Arguments:  Arg1: -> UTF-8 text or NULL.
;             Arg2: TRUE: clear the output window and reset the text format first.
;             Arg3: TRUE: red text (errors), the format of the script is not changed.
; Return:     Nothing.

Method DialogScript.OutputText, uses xbx xdi xsi, pText:PSTRINGA, bClear:DWORD, bError:DWORD
  local CF:CHARFORMAT2W

  SetObject xsi
  mov xbx, $invoke(GetDlgItem, [xsi].hWnd, IDC_RED_OUTPUT)
  .if bClear != FALSE
    invoke SendMessageW, xbx, WM_SETTEXT, 0, $OfsCStrW("")
    mov [xsi].CFD.dwMask, CFM_COLOR or CFM_FACE or CFM_SIZE or CFM_BOLD or CFM_ITALIC or \
                          CFM_STRIKEOUT or CFM_UNDERLINE
    mov [xsi].CFD.dwEffects, 0
    mov [xsi].CFD.yHeight, 10*20                        ;10 pt in twips
    mov [xsi].CFD.crTextColor, 0
    FillStringW [xsi].CFD.szFaceName, <Lucida Console>
  .endif
  .if pText != NULL
    invoke SendMessageW, xbx, EM_SETSEL, -1, -1         ;Caret to the end
    .if bError != FALSE
      invoke MemClone, addr CF, addr [xsi].CFD, sizeof CF
      mov CF.crTextColor, 000000C0h                     ;Red
      mov CF.dwEffects, 0
      invoke SendMessageW, xbx, EM_SETCHARFORMAT, SCF_SELECTION, addr CF
    .else
      invoke SendMessageW, xbx, EM_SETCHARFORMAT, SCF_SELECTION, addr [xsi].CFD
    .endif
    invoke MbToNewWide, CP_UTF8, 0, pText               ;Invalid sequences become U+FFFD
    .if xax != NULL
      mov xdi, xax
      invoke SendMessageW, xbx, EM_REPLACESEL, FALSE, xdi
      MemFree xdi
    .endif
    invoke SendMessageW, xbx, EM_SCROLLCARET, 0, 0
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogScript.WaitForThread
; Purpose:    Stop a running script and wait for its thread (max. 4 s). Messages sent by the
;             script thread to the output window are answered while waiting.
; Arguments:  None.
; Return:     Nothing.

Method DialogScript.WaitForThread, uses xbx xsi
  local Msg:MSG, dTimeLeft:DWORD

  SetObject xsi
  .if [xsi].hThread != 0
    mov [xsi].bStop, TRUE
    invoke SetEvent, [xsi].hStopEvent
    invoke GetTickCount
    lea ebx, [eax + 4000]
    .repeat
      invoke GetTickCount
      mov ecx, ebx
      sub ecx, eax
      .if SDWORD ptr ecx <= 0
        mov eax, WAIT_TIMEOUT
        .break
      .endif
      mov dTimeLeft, ecx
      lea xdx, [xsi].hThread
      invoke MsgWaitForMultipleObjects, 1, xdx, FALSE, dTimeLeft, QS_SENDMESSAGE
      .break .if eax != WAIT_OBJECT_0 + 1
      invoke PeekMessage, addr Msg, 0, 0, 0, PM_NOREMOVE or PM_QS_SENDMESSAGE
    .until FALSE
    .if eax == WAIT_TIMEOUT
      invoke TerminateThread, [xsi].hThread, -1         ;Last resort
    .endif
    invoke CloseHandle, [xsi].hThread
    mov [xsi].hThread, 0
    ;WM_SCRIPT_DONE may still be in the queue: free its error message
    .while TRUE
      invoke PeekMessage, addr Msg, 0, WM_SCRIPT_DONE, WM_SCRIPT_DONE, PM_REMOVE
      .break .if eax == FALSE
      .if Msg.lParam != 0
        invoke StrDispose, Msg.lParam
      .endif
    .endw
  .endif
MethodEnd


.code
start proc uses xbx                                     ;Program entry point
  SysInit                                               ;Runtime initialization of OOP model

  invoke InitCommonControls
  mov xbx, $invoke(LoadLibrary, $OfsCStr("RichEd20.dll"))
  invoke D3D11Setup_Default, offset Setup
  invoke D3D11Setup_Load, offset szSetupFile, offset Setup

  OCall $ObjTmpl(Application)::Application.Init, offset Setup
  OCall $ObjTmpl(Application)::Application.Run
  OCall $ObjTmpl(Application)::Application.Done

  invoke FreeLibrary, xbx
  SysDone                                               ;Runtime finalization of the OOP model
  invoke ExitProcess, 0                                 ;Exit program returning 0 to the OS
start endp

end
