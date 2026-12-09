; ==================================================================================================
; Title:      DialogDX11Setup.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Direct3D 11 setup dialog.
; Notes:      Version C.1.0, December 2026
;               - Successor of the Direct3D 9 DialogDXSetup. The choices come from DXGI: adapters,
;                 outputs and their display modes, and from a temporary device: feature level,
;                 supported back buffer and depth formats and the multisampling levels.
;               - The DirectSound part of the old dialog is gone (the demos never used it).
;               - Full screen (Windowed unchecked) is a borderless window over the chosen monitor at
;                 its desktop resolution. The resolution and refresh rate lists stay disabled; the
;                 display mode is never changed (see Direct3D11.inc).
;               - Dialog template DIALOGDX11SETUP in Res\DX11Setup.rc.
;               - Requires D3D11.inc, D3D11Setup.inc, comdlg32 and a WIDE_STRING build (adapter and
;                 monitor names are UTF-16).
;               - Every combobox is filled by an Update method from the current D3D11_SETUP
;                 (CtlsSet) and read back by CtlsGet. A change of a combobox reads all controls
;                 and fills them again, so dependent lists (resolutions of a format, refresh rates
;                 of a resolution, ...) follow.
; ==================================================================================================


IDC_DX11_ADAPTERS         equ 300
IDC_DX11_DRIVER_TYPES     equ 301
IDC_DX11_FEATURE_LEVEL    equ 302
IDC_DX11_WINDOWED         equ 303
IDC_DX11_OUTPUTS          equ 304
IDC_DX11_FORMATS          equ 305
IDC_DX11_RESOLUTIONS      equ 306
IDC_DX11_REFRESH_RATES    equ 307
IDC_DX11_VSYNC            equ 308
IDC_DX11_DEPTH_FORMATS    equ 309
IDC_DX11_SAMPLE_COUNTS    equ 310
IDC_DX11_SAMPLE_QUALITY   equ 311
IDC_DX11_OPEN             equ 312
IDC_DX11_SAVE             equ 313

DX11S_MAX_SAMPLES         equ 8

; --------------------------------------------------------------------------------------------------
; Object:     DialogDX11Setup
; Purpose:    Setup dialog for a Direct3D 11 application.

Object DialogDX11Setup,, DialogModal
  RedefineMethod    CtlsGet
  RedefineMethod    CtlsSet
  RedefineMethod    Done
  RedefineMethod    Init,               POINTER, HWND, PD3D11_SETUP, PSTRING
                                        ;-> Owner, hParent, -> D3D11_SETUP, -> base path
  RedefineMethod    OnCommand,          WPARAM, LPARAM

  VirtualMethod     AddItem,            DWORD, PSTRING, XWORD   ;ID, -> text, data
  VirtualMethod     EnableCtl,          DWORD, DWORD            ;ID, TRUE/FALSE
  VirtualMethod     GetSelData,         DWORD                   ;ID => xax = data or CB_ERR
  VirtualMethod     LoadModes
  VirtualMethod     Open
  VirtualMethod     Refresh
  VirtualMethod     Save
  VirtualMethod     SelectItemByData,   DWORD, XWORD
  VirtualMethod     UpdateAdapters
  VirtualMethod     UpdateDevice
  VirtualMethod     UpdateDriverTypes
  VirtualMethod     UpdateOutputs
  VirtualMethod     UpdateFormats
  VirtualMethod     UpdateResolutions
  VirtualMethod     UpdateRefreshRates
  VirtualMethod     UpdateDepthFormats
  VirtualMethod     UpdateSampleCounts
  VirtualMethod     UpdateSampleQualities

  DefineVariable    pFactory,           POINTER,      NULL      ;IDXGIFactory1
  DefineVariable    pAdapter,           POINTER,      NULL      ;IDXGIAdapter1 of the selection
  DefineVariable    pDevice,            POINTER,      NULL      ;Temporary ID3D11Device
  DefineVariable    pModes,             POINTER,      NULL      ;-> DXGI_MODE_DESC array
  DefineVariable    dModeCount,         DWORD,        0
  DefineVariable    pSetup,             PD3D11_SETUP, NULL      ;Caller's structure
  DefineVariable    pBasePath,          PSTRING,      NULL
  DefineVariable    bUpdating,          DWORD,        FALSE     ;TRUE while the controls are filled
  DefineVariable    Setup,              D3D11_SETUP,  {}        ;Working copy
ObjectEnd


.const
;Candidate back buffer formats
DX11S_FORMATS       DWORD   DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_B8G8R8A8_UNORM, \
                            DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, \
                            DXGI_FORMAT_R10G10B10A2_UNORM, DXGI_FORMAT_R16G16B16A16_FLOAT
DX11S_FORMAT_COUNT  equ ($ - DX11S_FORMATS)/sizeof(DWORD)

;Candidate depth/stencil formats (DXGI_FORMAT_UNKNOWN = no depth buffer)
DX11S_DEPTHS        DWORD   DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_D16_UNORM, \
                            DXGI_FORMAT_D24_UNORM_S8_UINT, DXGI_FORMAT_D32_FLOAT, \
                            DXGI_FORMAT_D32_FLOAT_S8X24_UINT
DX11S_DEPTH_COUNT   equ ($ - DX11S_DEPTHS)/sizeof(DWORD)

DX11S_DRIVERS       DWORD   D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP, D3D_DRIVER_TYPE_REFERENCE
DX11S_DRIVER_COUNT  equ ($ - DX11S_DRIVERS)/sizeof(DWORD)

.data
;Texts of the tables above, same order
DX11S_FORMAT_NAMES  POINTER $OfsCStr("R8G8B8A8 (32 bit)"), $OfsCStr("B8G8R8A8 (32 bit)"), \
                            $OfsCStr("R8G8B8A8 sRGB (32 bit)"), $OfsCStr("B8G8R8A8 sRGB (32 bit)"), \
                            $OfsCStr("R10G10B10A2 (32 bit)"), $OfsCStr("R16G16B16A16 float (64 bit)")
DX11S_DEPTH_NAMES   POINTER $OfsCStr("None"), $OfsCStr("D16"), $OfsCStr("D24 S8"), \
                            $OfsCStr("D32 float"), $OfsCStr("D32 float S8")
DX11S_DRIVER_NAMES  POINTER $OfsCStr("Hardware (GPU)"), $OfsCStr("WARP (software rasterizer)"), \
                            $OfsCStr("Reference (debug layer)")
;DXS file errors, indexed by DXS_xxx_ERROR - 1
DX11S_ERROR_TEXTS   POINTER $OfsCStr("The DX setup file could not be opened."), \
                            $OfsCStr("This file is not a valid DX setup."), \
                            $OfsCStr("This DX setup file was made for another Direct3D version."), \
                            $OfsCStr("Error while reading from the DX setup file."), \
                            $OfsCStr("Error while writing to the DX setup file.")

.const
CStr szDX11SError,        "DX setup Error"
CStr szDX11SFilter,       "DirectX Setup Files (*.dxs)", 0, "*.dxs", 0
CStr szDX11SDefExt,       "dxs"
CStr szDX11STemplate,     "DIALOGDX11SETUP"

ifndef IID_IDXGIFactory1
  DefGUID IID_IDXGIFactory1, %sIID_IDXGIFactory1
endif

.code
; ==================================================================================================
;    DialogDX11Setup implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.AddItem
; Purpose:    Add an item to a combobox.
; Arguments:  Arg1: Combobox ID.
;             Arg2: -> Text.
;             Arg3: Item data.
; Return:     eax = Item index or CB_ERR.

Method DialogDX11Setup.AddItem, uses xbx xsi, dID:DWORD, pText:PSTRING, xData:XWORD
  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, dID, CB_ADDSTRING, 0, pText
  mov ebx, eax
  .if SDWORD ptr eax >= 0
    invoke SendDlgItemMessage, [xsi].hWnd, dID, CB_SETITEMDATA, xbx, xData
  .endif
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.CtlsGet
; Purpose:    Read the controls into the working copy of the setup.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.CtlsGet, uses xsi
  SetObject xsi

  OCall xsi.GetSelData, IDC_DX11_ADAPTERS
  .if eax != CB_ERR
    mov [xsi].Setup.dAdapter, eax
  .endif
  OCall xsi.GetSelData, IDC_DX11_DRIVER_TYPES
  .if eax != CB_ERR
    mov [xsi].Setup.dDriverType, eax
  .endif
  invoke IsDlgButtonChecked, [xsi].hWnd, IDC_DX11_WINDOWED
  xor ecx, ecx
  .if eax == BST_CHECKED
    inc ecx
  .endif
  mov [xsi].Setup.bWindowed, ecx
  OCall xsi.GetSelData, IDC_DX11_OUTPUTS
  .if eax != CB_ERR
    mov [xsi].Setup.dOutput, eax
  .endif
  OCall xsi.GetSelData, IDC_DX11_FORMATS
  .if eax != CB_ERR
    mov [xsi].Setup.dFormat, eax
  .endif
  OCall xsi.GetSelData, IDC_DX11_RESOLUTIONS
  .if eax != CB_ERR
    movzx ecx, ax
    mov [xsi].Setup.dWidth, ecx
    shr eax, 16
    mov [xsi].Setup.dHeight, eax
  .endif
  OCall xsi.GetSelData, IDC_DX11_REFRESH_RATES
  .if eax != CB_ERR && eax < [xsi].dModeCount
    imul eax, sizeof DXGI_MODE_DESC
    add xax, [xsi].pModes
    m2m [xsi].Setup.dRefreshNum, [xax].DXGI_MODE_DESC.RefreshRate.Numerator, ecx
    m2m [xsi].Setup.dRefreshDen, [xax].DXGI_MODE_DESC.RefreshRate.Denominator, ecx
  .endif
  invoke IsDlgButtonChecked, [xsi].hWnd, IDC_DX11_VSYNC
  xor ecx, ecx
  .if eax == BST_CHECKED
    inc ecx
  .endif
  mov [xsi].Setup.bVSync, ecx
  OCall xsi.GetSelData, IDC_DX11_DEPTH_FORMATS
  .if eax != CB_ERR
    mov [xsi].Setup.dDepthFormat, eax
  .endif
  OCall xsi.GetSelData, IDC_DX11_SAMPLE_COUNTS
  .if eax != CB_ERR
    mov [xsi].Setup.dSampleCount, eax
  .endif
  OCall xsi.GetSelData, IDC_DX11_SAMPLE_QUALITY
  .if eax != CB_ERR
    mov [xsi].Setup.dSampleQuality, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.CtlsSet
; Purpose:    Fill all controls from the working copy of the setup.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.CtlsSet, uses xbx xsi
  SetObject xsi
  mov [xsi].bUpdating, TRUE
  OCall xsi.UpdateAdapters
  OCall xsi.UpdateDriverTypes
  OCall xsi.UpdateDevice
  mov eax, BST_UNCHECKED
  .if [xsi].Setup.bWindowed != FALSE
    mov eax, BST_CHECKED
  .endif
  invoke CheckDlgButton, [xsi].hWnd, IDC_DX11_WINDOWED, eax
  mov eax, BST_UNCHECKED
  .if [xsi].Setup.bVSync != FALSE
    mov eax, BST_CHECKED
  .endif
  invoke CheckDlgButton, [xsi].hWnd, IDC_DX11_VSYNC, eax
  OCall xsi.UpdateOutputs
  OCall xsi.UpdateFormats
  OCall xsi.LoadModes
  OCall xsi.UpdateResolutions
  OCall xsi.UpdateRefreshRates
  OCall xsi.UpdateDepthFormats
  OCall xsi.UpdateSampleCounts
  OCall xsi.UpdateSampleQualities
  ;Full screen is a borderless window over the chosen monitor at its desktop resolution, so
  ;only the monitor matters. Resolution and refresh rate only show the modes of the monitor.
  xor ebx, ebx
  .if [xsi].Setup.bWindowed == FALSE
    inc ebx
  .endif
  OCall xsi.EnableCtl, IDC_DX11_OUTPUTS, ebx
  OCall xsi.EnableCtl, IDC_DX11_RESOLUTIONS, FALSE
  OCall xsi.EnableCtl, IDC_DX11_REFRESH_RATES, FALSE
  mov [xsi].bUpdating, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.Done
; Purpose:    Finalize the object.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.Done, uses xsi
  SetObject xsi
  SAFE_RELEASE [xsi].pDevice
  SAFE_RELEASE [xsi].pAdapter
  SAFE_RELEASE [xsi].pFactory
  .if [xsi].pModes != NULL
    MemFree [xsi].pModes
    mov [xsi].pModes, NULL
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.EnableCtl
; Purpose:    Enable or disable a control.
; Arguments:  Arg1: Control ID.
;             Arg2: TRUE = enable, FALSE = disable.
; Return:     Nothing.

Method DialogDX11Setup.EnableCtl, uses xsi, dID:DWORD, dEnable:DWORD
  SetObject xsi
  invoke GetDlgItem, [xsi].hWnd, dID
  invoke EnableWindow, xax, dEnable
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.GetSelData
; Purpose:    Return the item data of the selected combobox item.
; Arguments:  Arg1: Combobox ID.
; Return:     xax = Item data or CB_ERR if there is no selection.

Method DialogDX11Setup.GetSelData, uses xsi, dID:DWORD
  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, dID, CB_GETCURSEL, 0, 0
  .if eax != CB_ERR
    invoke SendDlgItemMessage, [xsi].hWnd, dID, CB_GETITEMDATA, xax, 0
  .else
    mov xax, CB_ERR
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.Init
; Purpose:    Initialize the dialog object.
; Arguments:  Arg1: -> Owner object.
;             Arg2: Parent window handle.
;             Arg3: -> D3D11_SETUP. It is updated when the dialog is closed with OK.
;             Arg4: -> Base path for the open and save file dialogs or NULL.
; Return:     Nothing.

Method DialogDX11Setup.Init, uses xsi, pOwner:POINTER, hParentWnd:HWND, pSetup:PD3D11_SETUP, \
                                       pBasePath:PSTRING
  SetObject xsi
  ACall xsi.Init, pOwner, hParentWnd, offset szDX11STemplate
  m2m [xsi].pBasePath, pBasePath, xax
  m2m [xsi].pSetup, pSetup, xax
  .if xax != NULL
    invoke MemClone, addr [xsi].Setup, xax, sizeof D3D11_SETUP
  .else
    invoke D3D11Setup_Default, addr [xsi].Setup
  .endif
  invoke CreateDXGIFactory1, offset IID_IDXGIFactory1, addr [xsi].pFactory
  .if FAILED(eax)
    mov [xsi].pFactory, NULL
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.LoadModes
; Purpose:    Read the display modes of the selected output and format.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.LoadModes, uses xsi
  local pOutput:POINTER, dCount:DWORD

  SetObject xsi
  .if [xsi].pModes != NULL
    MemFree [xsi].pModes
    mov [xsi].pModes, NULL
  .endif
  mov [xsi].dModeCount, 0
  .if [xsi].pAdapter != NULL
    ICall [xsi].pAdapter::IDXGIAdapter1.EnumOutputs, [xsi].Setup.dOutput, addr pOutput
    .if SUCCEEDED(eax)
      mov dCount, 0
      ICall pOutput::IDXGIOutput.GetDisplayModeList, [xsi].Setup.dFormat, 0, addr dCount, NULL
      .if SUCCEEDED(eax) && dCount != 0
        mov eax, dCount
        imul eax, sizeof DXGI_MODE_DESC
        MemAlloc eax
        .if xax != NULL
          mov [xsi].pModes, xax
          ICall pOutput::IDXGIOutput.GetDisplayModeList, [xsi].Setup.dFormat, 0, addr dCount, \
                                                         [xsi].pModes
          .if SUCCEEDED(eax)
            m2m [xsi].dModeCount, dCount, eax
          .endif
        .endif
      .endif
      ICall pOutput::IDXGIOutput.Release
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.OnCommand
; Purpose:    Event procedure for the WM_COMMAND message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method DialogDX11Setup.OnCommand, uses xbx xsi, wParam:WPARAM, lParam:LPARAM
  SetObject xsi
  movzx ebx, WORD ptr wParam                            ;Control ID
  mov ecx, DWORD ptr wParam
  shr ecx, 16                                           ;Notification code
  .if ebx == IDOK
    OCall xsi.CtlsGet
    .if [xsi].pSetup != NULL
      invoke MemClone, [xsi].pSetup, addr [xsi].Setup, sizeof D3D11_SETUP
    .endif
    OCall xsi.DestroyDialog, xbx
  .elseif ebx == IDCANCEL
    OCall xsi.DestroyDialog, xbx
  .elseif ebx == IDC_DX11_SAVE
    OCall xsi.CtlsGet
    OCall xsi.Save
  .elseif ebx == IDC_DX11_OPEN
    OCall xsi.Open
    OCall xsi.Refresh
  .elseif [xsi].bUpdating == FALSE
    .if ecx == CBN_SELCHANGE
      .if ebx >= IDC_DX11_ADAPTERS && ebx <= IDC_DX11_SAMPLE_QUALITY
        OCall xsi.CtlsGet
        OCall xsi.Refresh
      .endif
    .elseif ecx == BN_CLICKED
      .if ebx == IDC_DX11_WINDOWED || ebx == IDC_DX11_VSYNC
        OCall xsi.CtlsGet
        OCall xsi.Refresh
      .endif
    .endif
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.Open
; Purpose:    Load the setup from a DXS file chosen in a file dialog.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.Open, uses xsi
  local OFN:OPENFILENAME, cFileName[MAX_PATH]:CHR, pText:PSTRING

  SetObject xsi
  invoke MemZero, addr OFN, sizeof OFN
  mov OFN.lStructSize, sizeof OFN
  m2m OFN.hwndOwner, [xsi].hWnd, xax
  lea xax, szDX11SFilter
  mov OFN.lpstrFilter, xax
  mov OFN.nFilterIndex, 1
  lea xax, cFileName
  mov CHR ptr [xax], 0
  mov OFN.lpstrFile, xax
  mov OFN.nMaxFile, lengthof cFileName
  m2m OFN.lpstrInitialDir, [xsi].pBasePath, xax
  mov xax, $OfsCStr("Open a DirectX Setup File...")
  mov OFN.lpstrTitle, xax
  mov OFN.Flags, OFN_EXPLORER or OFN_FILEMUSTEXIST or OFN_LONGNAMES or OFN_HIDEREADONLY
  lea xax, szDX11SDefExt
  mov OFN.lpstrDefExt, xax
  invoke GetOpenFileName, addr OFN
  .if eax != FALSE
    invoke D3D11Setup_Load, addr cFileName, addr [xsi].Setup
    .if eax != DXS_OK
      lea xcx, DX11S_ERROR_TEXTS
      mov xax, POINTER ptr [xcx + sizeof(POINTER)*xax - sizeof(POINTER)]
      mov pText, xax
      invoke MessageBox, [xsi].hWnd, pText, offset szDX11SError, MB_OK or MB_ICONEXCLAMATION
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.Refresh
; Purpose:    Fill the controls again without flicker.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.Refresh, uses xsi
  SetObject xsi
  invoke SendMessage, [xsi].hWnd, WM_SETREDRAW, FALSE, 0
  OCall xsi.CtlsSet
  invoke SendMessage, [xsi].hWnd, WM_SETREDRAW, TRUE, 0
  invoke RedrawWindow, [xsi].hWnd, NULL, 0, RDW_ERASE or RDW_FRAME or RDW_INVALIDATE or RDW_ALLCHILDREN
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.Save
; Purpose:    Save the setup to a DXS file chosen in a file dialog.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.Save, uses xsi
  local OFN:OPENFILENAME, cFileName[MAX_PATH]:CHR, pText:PSTRING

  SetObject xsi
  invoke MemZero, addr OFN, sizeof OFN
  mov OFN.lStructSize, sizeof OFN
  m2m OFN.hwndOwner, [xsi].hWnd, xax
  lea xax, szDX11SFilter
  mov OFN.lpstrFilter, xax
  mov OFN.nFilterIndex, 1
  lea xax, cFileName
  mov CHR ptr [xax], 0
  mov OFN.lpstrFile, xax
  mov OFN.nMaxFile, lengthof cFileName
  m2m OFN.lpstrInitialDir, [xsi].pBasePath, xax
  mov xax, $OfsCStr("Save the DirectX Setup File...")
  mov OFN.lpstrTitle, xax
  mov OFN.Flags, OFN_EXPLORER or OFN_LONGNAMES or OFN_OVERWRITEPROMPT or OFN_HIDEREADONLY
  lea xax, szDX11SDefExt
  mov OFN.lpstrDefExt, xax
  invoke GetSaveFileName, addr OFN
  .if eax != FALSE
    invoke D3D11Setup_Save, addr cFileName, addr [xsi].Setup
    .if eax != DXS_OK
      lea xcx, DX11S_ERROR_TEXTS
      mov xax, POINTER ptr [xcx + sizeof(POINTER)*xax - sizeof(POINTER)]
      mov pText, xax
      invoke MessageBox, [xsi].hWnd, pText, offset szDX11SError, MB_OK or MB_ICONEXCLAMATION
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.SelectItemByData
; Purpose:    Select the combobox item with the given data. If there is none, the last item is
;             selected (the lists are sorted from small to large, so this is the "best" one).
; Arguments:  Arg1: Combobox ID.
;             Arg2: Item data.
; Return:     xax = Data of the selected item or CB_ERR if the combobox is empty.

Method DialogDX11Setup.SelectItemByData, uses xbx xdi xsi, dID:DWORD, xData:XWORD
  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, dID, CB_GETCOUNT, 0, 0
  .if SDWORD ptr eax <= 0
    mov xax, CB_ERR
    ExitMethod
  .endif
  mov edi, eax
  xor ebx, ebx
  .while ebx < edi
    invoke SendDlgItemMessage, [xsi].hWnd, dID, CB_GETITEMDATA, xbx, 0
    .break .if xax == xData
    inc ebx
  .endw
  .if ebx == edi
    lea ebx, [edi - 1]
  .endif
  invoke SendDlgItemMessage, [xsi].hWnd, dID, CB_SETCURSEL, xbx, 0
  invoke SendDlgItemMessage, [xsi].hWnd, dID, CB_GETITEMDATA, xbx, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateAdapters
; Purpose:    Fill the adapter combobox and select the adapter of the setup.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateAdapters, uses xbx xsi
  local pAdapter:POINTER, Desc:DXGI_ADAPTER_DESC1

  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_DX11_ADAPTERS, CB_RESETCONTENT, 0, 0
  .if [xsi].pFactory != NULL
    xor ebx, ebx
    .repeat
      ICall [xsi].pFactory::IDXGIFactory1.EnumAdapters1, ebx, addr pAdapter
      .break .if FAILED(eax)
      ICall pAdapter::IDXGIAdapter1.GetDesc1, addr Desc
      ICall pAdapter::IDXGIAdapter1.Release
      OCall xsi.AddItem, IDC_DX11_ADAPTERS, addr Desc.Description, xbx
      inc ebx
    .until FALSE
  .endif
  mov eax, [xsi].Setup.dAdapter
  OCall xsi.SelectItemByData, IDC_DX11_ADAPTERS, xax
  .if eax != CB_ERR
    mov [xsi].Setup.dAdapter, eax
  .endif
  ;Keep the selected adapter for the outputs and the device
  SAFE_RELEASE [xsi].pAdapter
  .if [xsi].pFactory != NULL
    ICall [xsi].pFactory::IDXGIFactory1.EnumAdapters1, [xsi].Setup.dAdapter, addr [xsi].pAdapter
    .if FAILED(eax)
      mov [xsi].pAdapter, NULL
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateDevice
; Purpose:    Create a temporary device for the selected adapter and driver type and show its
;             feature level. The device answers the format and multisampling questions.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateDevice, uses xbx xsi
  local dFeatureLevel:DWORD, pAdapter:POINTER, dDriverType:DWORD, cBuffer[64]:CHR

  SetObject xsi
  SAFE_RELEASE [xsi].pDevice
  ;A given adapter requires D3D_DRIVER_TYPE_UNKNOWN; WARP and reference use their own adapter
  .if [xsi].Setup.dDriverType == D3D_DRIVER_TYPE_HARDWARE
    m2m pAdapter, [xsi].pAdapter, xax
    mov dDriverType, D3D_DRIVER_TYPE_UNKNOWN
  .else
    mov pAdapter, NULL
    m2m dDriverType, [xsi].Setup.dDriverType, eax
  .endif
  invoke D3D11CreateDevice, pAdapter, dDriverType, NULL, 0, NULL, 0, D3D11_SDK_VERSION, \
                            addr [xsi].pDevice, addr dFeatureLevel, NULL
  .if SUCCEEDED(eax)
    mov eax, dFeatureLevel
    mov [xsi].Setup.dFeatureLevel, eax
    mov ecx, eax
    shr eax, 12                                         ;Major version
    and eax, 0Fh
    shr ecx, 8                                          ;Minor version
    and ecx, 0Fh
    mov dFeatureLevel, eax                              ;Reuse: major version
    mov dDriverType, ecx                                ;Reuse: minor version
    invoke wsprintf, addr cBuffer, $OfsCStr("%u_%u"), dFeatureLevel, dDriverType
  .else
    mov [xsi].pDevice, NULL
    mov [xsi].Setup.dFeatureLevel, 0
    invoke StrCopy, addr cBuffer, $OfsCStr("Not available")
  .endif
  invoke SetDlgItemText, [xsi].hWnd, IDC_DX11_FEATURE_LEVEL, addr cBuffer
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateDriverTypes
; Purpose:    Fill the driver type combobox.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateDriverTypes, uses xbx xsi
  local pText:PSTRING

  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_DX11_DRIVER_TYPES, CB_RESETCONTENT, 0, 0
  xor ebx, ebx
  .while ebx < DX11S_DRIVER_COUNT
    lea xax, DX11S_DRIVER_NAMES
    m2m pText, POINTER ptr [xax + sizeof(POINTER)*xbx], xcx
    lea xax, DX11S_DRIVERS
    mov eax, [xax + sizeof(DWORD)*xbx]
    OCall xsi.AddItem, IDC_DX11_DRIVER_TYPES, pText, xax
    inc ebx
  .endw
  mov eax, [xsi].Setup.dDriverType
  OCall xsi.SelectItemByData, IDC_DX11_DRIVER_TYPES, xax
  .if eax != CB_ERR
    mov [xsi].Setup.dDriverType, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateOutputs
; Purpose:    Fill the monitor combobox with the outputs of the selected adapter.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateOutputs, uses xbx xsi
  local pOutput:POINTER, Desc:DXGI_OUTPUT_DESC, cBuffer[64]:CHR, dWidth:DWORD, dHeight:DWORD
  local pName:PSTRING

  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_DX11_OUTPUTS, CB_RESETCONTENT, 0, 0
  .if [xsi].pAdapter != NULL
    xor ebx, ebx
    .repeat
      ICall [xsi].pAdapter::IDXGIAdapter1.EnumOutputs, ebx, addr pOutput
      .break .if FAILED(eax)
      ICall pOutput::IDXGIOutput.GetDesc, addr Desc
      ICall pOutput::IDXGIOutput.Release
      mov eax, Desc.DesktopCoordinates.right
      sub eax, Desc.DesktopCoordinates.left
      mov dWidth, eax
      mov eax, Desc.DesktopCoordinates.bottom
      sub eax, Desc.DesktopCoordinates.top
      mov dHeight, eax
      lea xax, Desc.DeviceName
      .if WORD ptr [xax] == "\" && WORD ptr [xax + 2] == "\"
        add xax, 8                                      ;Skip "\\.\"
      .endif
      mov pName, xax
      invoke wsprintf, addr cBuffer, $OfsCStr("%s  (%u x %u)"), pName, dWidth, dHeight
      OCall xsi.AddItem, IDC_DX11_OUTPUTS, addr cBuffer, xbx
      inc ebx
    .until FALSE
  .endif
  mov eax, [xsi].Setup.dOutput
  OCall xsi.SelectItemByData, IDC_DX11_OUTPUTS, xax
  .if eax != CB_ERR
    mov [xsi].Setup.dOutput, eax
  .else
    mov [xsi].Setup.dOutput, 0
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateFormats
; Purpose:    Fill the back buffer format combobox with the formats the device can display.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateFormats, uses xbx xdi xsi
  local dSupport:DWORD, dFormat:DWORD, pText:PSTRING

  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_DX11_FORMATS, CB_RESETCONTENT, 0, 0
  xor ebx, ebx
  .while ebx < DX11S_FORMAT_COUNT
    lea xax, DX11S_FORMATS
    mov eax, [xax + sizeof(DWORD)*xbx]
    mov dFormat, eax
    mov edi, TRUE
    .if [xsi].pDevice != NULL
      mov dSupport, 0
      ICall [xsi].pDevice::ID3D11Device.CheckFormatSupport, dFormat, addr dSupport
      mov eax, dSupport
      and eax, D3D11_FORMAT_SUPPORT_DISPLAY or D3D11_FORMAT_SUPPORT_RENDER_TARGET
      .if eax != D3D11_FORMAT_SUPPORT_DISPLAY or D3D11_FORMAT_SUPPORT_RENDER_TARGET
        xor edi, edi
      .endif
    .endif
    .if edi != FALSE
      lea xax, DX11S_FORMAT_NAMES
      m2m pText, POINTER ptr [xax + sizeof(POINTER)*xbx], xcx
      mov eax, dFormat
      OCall xsi.AddItem, IDC_DX11_FORMATS, pText, xax
    .endif
    inc ebx
  .endw
  mov eax, [xsi].Setup.dFormat
  OCall xsi.SelectItemByData, IDC_DX11_FORMATS, xax
  .if eax != CB_ERR
    mov [xsi].Setup.dFormat, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateResolutions
; Purpose:    Fill the resolution combobox with the distinct sizes of the display modes.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateResolutions, uses xbx xdi xsi
  local cBuffer[64]:CHR, dLast:DWORD, dWidth:DWORD, dHeight:DWORD

  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_DX11_RESOLUTIONS, CB_RESETCONTENT, 0, 0
  mov dLast, 0
  mov xdi, [xsi].pModes
  xor ebx, ebx
  .while ebx < [xsi].dModeCount
    m2m dWidth, [xdi].DXGI_MODE_DESC.Width_, eax
    m2m dHeight, [xdi].DXGI_MODE_DESC.Height, ecx
    shl ecx, 16
    or ecx, eax
    .if ecx != dLast                                    ;The modes are sorted by size
      mov dLast, ecx
      invoke wsprintf, addr cBuffer, $OfsCStr("%u x %u"), dWidth, dHeight
      mov eax, dLast
      OCall xsi.AddItem, IDC_DX11_RESOLUTIONS, addr cBuffer, xax
    .endif
    add xdi, sizeof DXGI_MODE_DESC
    inc ebx
  .endw
  mov eax, [xsi].Setup.dHeight
  shl eax, 16
  or eax, [xsi].Setup.dWidth
  OCall xsi.SelectItemByData, IDC_DX11_RESOLUTIONS, xax
  .if eax != CB_ERR
    movzx ecx, ax
    mov [xsi].Setup.dWidth, ecx
    shr eax, 16
    mov [xsi].Setup.dHeight, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateRefreshRates
; Purpose:    Fill the refresh rate combobox with the rates of the selected resolution.
;             The item data is the index of the display mode.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateRefreshRates, uses xbx xdi xsi
  local cBuffer[64]:CHR, dHz100:DWORD, dLast:DWORD, dSelect:DWORD, dHz:DWORD, dFrac:DWORD
  local dSetupHz:DWORD

  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_DX11_REFRESH_RATES, CB_RESETCONTENT, 0, 0
  mov dLast, 0
  mov dSelect, -1
  ;Refresh rate of the setup in whole Hz
  mov dSetupHz, 0
  mov ecx, [xsi].Setup.dRefreshDen
  .if ecx != 0
    mov eax, [xsi].Setup.dRefreshNum
    shr ecx, 1
    add eax, ecx                                        ;Round
    xor edx, edx
    div [xsi].Setup.dRefreshDen
    mov dSetupHz, eax
  .endif
  mov xdi, [xsi].pModes
  xor ebx, ebx
  .while ebx < [xsi].dModeCount
    mov eax, [xdi].DXGI_MODE_DESC.Width_
    mov ecx, [xdi].DXGI_MODE_DESC.Height
    .if eax == [xsi].Setup.dWidth && ecx == [xsi].Setup.dHeight && \
        [xdi].DXGI_MODE_DESC.RefreshRate.Denominator != 0
      ;Refresh rate in 1/100 Hz
      mov eax, [xdi].DXGI_MODE_DESC.RefreshRate.Numerator
      mov ecx, 100
      mul ecx
      div [xdi].DXGI_MODE_DESC.RefreshRate.Denominator
      mov dHz100, eax
      .if eax != dLast                                  ;Skip duplicates (scaling variants)
        mov dLast, eax
        xor edx, edx
        mov ecx, 100
        div ecx
        mov dHz, eax
        mov dFrac, edx
        invoke wsprintf, addr cBuffer, $OfsCStr("%u.%02u Hz"), dHz, dFrac
        OCall xsi.AddItem, IDC_DX11_REFRESH_RATES, addr cBuffer, xbx
        ;Remember the mode of the setup (same rate in whole Hz, the fractions differ)
        mov eax, dHz100
        add eax, 50
        xor edx, edx
        mov ecx, 100
        div ecx
        .if eax == dSetupHz
          mov dSelect, ebx
        .endif
      .endif
    .endif
    add xdi, sizeof DXGI_MODE_DESC
    inc ebx
  .endw
  mov eax, dSelect
  OCall xsi.SelectItemByData, IDC_DX11_REFRESH_RATES, xax
  .if eax != CB_ERR && eax < [xsi].dModeCount
    imul eax, sizeof DXGI_MODE_DESC
    add xax, [xsi].pModes
    m2m [xsi].Setup.dRefreshNum, [xax].DXGI_MODE_DESC.RefreshRate.Numerator, ecx
    m2m [xsi].Setup.dRefreshDen, [xax].DXGI_MODE_DESC.RefreshRate.Denominator, ecx
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateDepthFormats
; Purpose:    Fill the depth/stencil format combobox.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateDepthFormats, uses xbx xdi xsi
  local dSupport:DWORD, dFormat:DWORD, pText:PSTRING

  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_DX11_DEPTH_FORMATS, CB_RESETCONTENT, 0, 0
  xor ebx, ebx
  .while ebx < DX11S_DEPTH_COUNT
    lea xax, DX11S_DEPTHS
    mov eax, [xax + sizeof(DWORD)*xbx]
    mov dFormat, eax
    mov edi, TRUE
    .if [xsi].pDevice != NULL && eax != DXGI_FORMAT_UNKNOWN
      mov dSupport, 0
      ICall [xsi].pDevice::ID3D11Device.CheckFormatSupport, dFormat, addr dSupport
      .if !(dSupport & D3D11_FORMAT_SUPPORT_DEPTH_STENCIL)
        xor edi, edi
      .endif
    .endif
    .if edi != FALSE
      lea xax, DX11S_DEPTH_NAMES
      m2m pText, POINTER ptr [xax + sizeof(POINTER)*xbx], xcx
      mov eax, dFormat
      OCall xsi.AddItem, IDC_DX11_DEPTH_FORMATS, pText, xax
    .endif
    inc ebx
  .endw
  mov eax, [xsi].Setup.dDepthFormat
  OCall xsi.SelectItemByData, IDC_DX11_DEPTH_FORMATS, xax
  .if eax != CB_ERR
    mov [xsi].Setup.dDepthFormat, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateSampleCounts
; Purpose:    Fill the multisampling count combobox with the counts that the back buffer format
;             and the depth format both support.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateSampleCounts, uses xbx xdi xsi
  local dLevels:DWORD, cBuffer[32]:CHR

  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_DX11_SAMPLE_COUNTS, CB_RESETCONTENT, 0, 0
  OCall xsi.AddItem, IDC_DX11_SAMPLE_COUNTS, $OfsCStr("Off"), 1
  .if [xsi].pDevice != NULL
    mov ebx, 2
    .while ebx <= DX11S_MAX_SAMPLES
      mov dLevels, 0
      ICall [xsi].pDevice::ID3D11Device.CheckMultisampleQualityLevels, [xsi].Setup.dFormat, ebx, \
                                                                        addr dLevels
      mov edi, dLevels
      .if edi != 0 && [xsi].Setup.dDepthFormat != DXGI_FORMAT_UNKNOWN
        mov dLevels, 0
        ICall [xsi].pDevice::ID3D11Device.CheckMultisampleQualityLevels, \
                                          [xsi].Setup.dDepthFormat, ebx, addr dLevels
        mov edi, dLevels
      .endif
      .if edi != 0
        invoke wsprintf, addr cBuffer, $OfsCStr("%u x"), ebx
        OCall xsi.AddItem, IDC_DX11_SAMPLE_COUNTS, addr cBuffer, xbx
      .endif
      inc ebx
    .endw
  .endif
  mov eax, [xsi].Setup.dSampleCount
  OCall xsi.SelectItemByData, IDC_DX11_SAMPLE_COUNTS, xax
  .if eax != CB_ERR
    .if eax != [xsi].Setup.dSampleCount
      mov eax, 1                                        ;Not supported: switch it off
      OCall xsi.SelectItemByData, IDC_DX11_SAMPLE_COUNTS, xax
    .endif
    mov [xsi].Setup.dSampleCount, eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DialogDX11Setup.UpdateSampleQualities
; Purpose:    Fill the multisampling quality combobox for the selected sample count.
; Arguments:  None.
; Return:     Nothing.

Method DialogDX11Setup.UpdateSampleQualities, uses xbx xdi xsi
  local dLevels:DWORD, dDepthLevels:DWORD, cBuffer[32]:CHR

  SetObject xsi
  invoke SendDlgItemMessage, [xsi].hWnd, IDC_DX11_SAMPLE_QUALITY, CB_RESETCONTENT, 0, 0
  mov dLevels, 1
  .if [xsi].pDevice != NULL && [xsi].Setup.dSampleCount > 1
    ICall [xsi].pDevice::ID3D11Device.CheckMultisampleQualityLevels, [xsi].Setup.dFormat, \
                                      [xsi].Setup.dSampleCount, addr dLevels
    .if [xsi].Setup.dDepthFormat != DXGI_FORMAT_UNKNOWN
      mov dDepthLevels, 0
      ICall [xsi].pDevice::ID3D11Device.CheckMultisampleQualityLevels, \
                                        [xsi].Setup.dDepthFormat, [xsi].Setup.dSampleCount, \
                                        addr dDepthLevels
      mov eax, dDepthLevels
      .if eax < dLevels
        mov dLevels, eax
      .endif
    .endif
    .if dLevels == 0
      mov dLevels, 1
    .endif
  .endif
  xor ebx, ebx
  .while ebx < dLevels
    invoke wsprintf, addr cBuffer, $OfsCStr("%u"), ebx
    OCall xsi.AddItem, IDC_DX11_SAMPLE_QUALITY, addr cBuffer, xbx
    inc ebx
  .endw
  mov eax, [xsi].Setup.dSampleQuality
  OCall xsi.SelectItemByData, IDC_DX11_SAMPLE_QUALITY, xax
  .if eax != CB_ERR
    mov [xsi].Setup.dSampleQuality, eax
  .endif
  xor ebx, ebx
  .if dLevels > 1
    inc ebx
  .endif
  OCall xsi.EnableCtl, IDC_DX11_SAMPLE_QUALITY, ebx
MethodEnd
