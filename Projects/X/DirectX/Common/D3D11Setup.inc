; ==================================================================================================
; Title:      D3D11Setup.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    Direct3D 11 setup information of the ObjAsm DirectX demos and its DXS file format.
; Notes:      Version C.1.0, December 2026
;               - Replaces the D3D9 D3D_SETUP structure. DialogDX11Setup edits it, Direct3D11
;                 creates the device and the swap chain from it.
;               - DXS file: "DXS" signature, version "2.0", then the D3D11_SETUP structure.
;                 The D3D9 DXS files (version 1.0) are rejected with DXS_VERSION_ERROR.
; ==================================================================================================


D3D11_SETUP struct
  dAdapter          DWORD   ?           ;Adapter index (IDXGIFactory1.EnumAdapters1)
  dDriverType       DWORD   ?           ;D3D_DRIVER_TYPE_HARDWARE, _WARP or _REFERENCE
  dOutput           DWORD   ?           ;Output (monitor) index for full screen mode
  bWindowed         DWORD   ?           ;TRUE = windowed, FALSE = full screen
  dFormat           DWORD   ?           ;Back buffer format (DXGI_FORMAT_xxx)
  dWidth            DWORD   ?           ;Full screen resolution
  dHeight           DWORD   ?
  dRefreshNum       DWORD   ?           ;Full screen refresh rate = dRefreshNum / dRefreshDen
  dRefreshDen       DWORD   ?
  bVSync            DWORD   ?           ;TRUE = present on vertical blank
  dDepthFormat      DWORD   ?           ;Depth/stencil format or DXGI_FORMAT_UNKNOWN for none
  dSampleCount      DWORD   ?           ;Multisampling: samples per pixel (1 = off)
  dSampleQuality    DWORD   ?           ;Multisampling quality level
  dFeatureLevel     DWORD   ?           ;Set by Direct3D11.Init (D3D_FEATURE_LEVEL_xxx)
D3D11_SETUP ends
PD3D11_SETUP typedef ptr D3D11_SETUP

DXS_SIGNATURE     equ   00535844h       ;"DXS",0
DXS_VERSION       equ   00302E32h       ;"2.0",0

DXS_OK              equ   0
DXS_OPEN_ERROR      equ   1
DXS_FORMAT_ERROR    equ   2
DXS_VERSION_ERROR   equ   3
DXS_READ_ERROR      equ   4
DXS_WRITE_ERROR     equ   5

DXS_HEADER struct
  dSignature        DWORD   ?
  dVersion          DWORD   ?
DXS_HEADER ends

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11Setup_Default
; Purpose:    Fill a D3D11_SETUP with defaults: first adapter, hardware driver, windowed,
;             R8G8B8A8, vsync, D24S8 depth buffer, no multisampling.
; Arguments:  Arg1: -> D3D11_SETUP.
; Return:     Nothing.

D3D11Setup_Default proc pSetup:PD3D11_SETUP
  invoke MemZero, pSetup, sizeof D3D11_SETUP
  mov xax, pSetup
  mov [xax].D3D11_SETUP.dDriverType, D3D_DRIVER_TYPE_HARDWARE
  mov [xax].D3D11_SETUP.bWindowed, TRUE
  mov [xax].D3D11_SETUP.dFormat, DXGI_FORMAT_R8G8B8A8_UNORM
  mov [xax].D3D11_SETUP.dWidth, 1024
  mov [xax].D3D11_SETUP.dHeight, 768
  mov [xax].D3D11_SETUP.dRefreshNum, 60
  mov [xax].D3D11_SETUP.dRefreshDen, 1
  mov [xax].D3D11_SETUP.bVSync, TRUE
  mov [xax].D3D11_SETUP.dDepthFormat, DXGI_FORMAT_D24_UNORM_S8_UINT
  mov [xax].D3D11_SETUP.dSampleCount, 1
  ret
D3D11Setup_Default endp

; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11Setup_Load
; Purpose:    Read a D3D11_SETUP from a DXS file.
; Arguments:  Arg1: -> File name.
;             Arg2: -> D3D11_SETUP. It is only changed if the whole file is valid.
; Return:     eax = DXS_OK or DXS_xxx_ERROR.

D3D11Setup_Load proc uses xbx pFileName:PSTRING, pSetup:PD3D11_SETUP
  local hFile:HANDLE, dRead:DWORD, Header:DXS_HEADER, Buffer:D3D11_SETUP

  invoke CreateFile, pFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, \
                     FILE_ATTRIBUTE_NORMAL, 0
  .if xax == INVALID_HANDLE_VALUE
    mov eax, DXS_OPEN_ERROR
    ret
  .endif
  mov hFile, xax
  mov ebx, DXS_FORMAT_ERROR
  invoke ReadFile, hFile, addr Header, sizeof Header, addr dRead, NULL
  .if eax != FALSE && dRead == sizeof Header && Header.dSignature == DXS_SIGNATURE
    mov ebx, DXS_VERSION_ERROR
    .if Header.dVersion == DXS_VERSION
      mov ebx, DXS_READ_ERROR
      invoke ReadFile, hFile, addr Buffer, sizeof Buffer, addr dRead, NULL
      .if eax != FALSE && dRead == sizeof Buffer
        invoke MemClone, pSetup, addr Buffer, sizeof D3D11_SETUP
        mov ebx, DXS_OK
      .endif
    .endif
  .endif
  invoke CloseHandle, hFile
  mov eax, ebx
  ret
D3D11Setup_Load endp

; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11Setup_Save
; Purpose:    Write a D3D11_SETUP to a DXS file.
; Arguments:  Arg1: -> File name.
;             Arg2: -> D3D11_SETUP.
; Return:     eax = DXS_OK or DXS_xxx_ERROR.

D3D11Setup_Save proc uses xbx pFileName:PSTRING, pSetup:PD3D11_SETUP
  local hFile:HANDLE, dWritten:DWORD, Header:DXS_HEADER

  invoke CreateFile, pFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0
  .if xax == INVALID_HANDLE_VALUE
    mov eax, DXS_OPEN_ERROR
    ret
  .endif
  mov hFile, xax
  mov ebx, DXS_WRITE_ERROR
  mov Header.dSignature, DXS_SIGNATURE
  mov Header.dVersion, DXS_VERSION
  invoke WriteFile, hFile, addr Header, sizeof Header, addr dWritten, NULL
  .if eax != FALSE && dWritten == sizeof Header
    invoke WriteFile, hFile, pSetup, sizeof D3D11_SETUP, addr dWritten, NULL
    .if eax != FALSE && dWritten == sizeof D3D11_SETUP
      mov ebx, DXS_OK
    .endif
  .endif
  invoke CloseHandle, hFile
  mov eax, ebx
  ret
D3D11Setup_Save endp
