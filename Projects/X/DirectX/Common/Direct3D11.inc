; ==================================================================================================
; Title:      Direct3D11.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Direct3D 11 render engine object of the DirectX demos.
; Notes:      Version C.1.0, December 2026
;               - Successor of the Direct3D 9 object "Direct3D". It creates the device, the
;                 immediate context and the swap chain from a D3D11_SETUP (DialogDX11Setup) and
;                 keeps the render target and depth/stencil views in step with the window size.
;               - The render state tracking of the D3D9 object (RS/SS/TSS tables) is gone: D3D11
;                 uses immutable state objects that the demos create once.
;               - Full screen is a borderless window over the chosen monitor at its desktop
;                 resolution (D3D11App.SetFullScreen). The display mode is never changed: no
;                 DXGI exclusive full screen, no DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH, and
;                 DXGI's own Alt+Enter is switched off (MakeWindowAssociation). A display mode
;                 change makes Explorer move the desktop icons of the other monitors.
;               - hMonitor is the monitor of the chosen output when the setup asks for full
;                 screen, otherwise 0.
;               - Flip model swap chain (DXGI_SWAP_EFFECT_FLIP_DISCARD, 2 buffers; FLIP_SEQUENTIAL
;                 and then the old DISCARD are the fallbacks). Windows can show the buffer without
;                 copying it into the desktop, also in the borderless full screen window.
;               - Flip model buffers cannot be multisampled or sRGB: with multisampling, pRTV is a
;                 separate multisampled texture that Present resolves into the back buffer. An
;                 sRGB setup format gets a UNORM back buffer with an sRGB render target view.
;               - Without vsync, Present allows tearing if the system supports it
;                 (DXGI_FEATURE_PRESENT_ALLOW_TEARING), so the frame rate is not capped.
;               - Shaders are compiled at runtime by D3DCompile (d3dcompiler_47.dll, part of
;                 Windows) with row major matrix packing, so DXMath matrices go to the GPU as they
;                 are.
;               - Requires COM.inc, D3D11.inc and D3D11Setup.inc.
; ==================================================================================================


ifdef DX_DEBUG_LAYER                                    ;Messages go to the debugger output
  D3D11_DEVICE_FLAGS  equ   D3D11_CREATE_DEVICE_BGRA_SUPPORT or D3D11_CREATE_DEVICE_DEBUG
else
  D3D11_DEVICE_FLAGS  equ   D3D11_CREATE_DEVICE_BGRA_SUPPORT
endif

ifndef IID_IDXGIFactory1
  DefGUID IID_IDXGIFactory1, %sIID_IDXGIFactory1
endif
ifndef IID_IDXGIFactory
  DefGUID IID_IDXGIFactory, %sIID_IDXGIFactory
endif
ifndef IID_IDXGIFactory5
  DefGUID IID_IDXGIFactory5, %sIID_IDXGIFactory5
endif
ifndef IID_IDXGIDevice
  DefGUID IID_IDXGIDevice, %sIID_IDXGIDevice
endif
ifndef IID_IDXGIDevice1
  DefGUID IID_IDXGIDevice1, %sIID_IDXGIDevice1
endif
ifndef IID_ID3D11Texture2D
  DefGUID IID_ID3D11Texture2D, %sIID_ID3D11Texture2D
endif

; --------------------------------------------------------------------------------------------------
; Object:     Direct3D11
; Purpose:    Direct3D 11 device, context and swap chain.

Object Direct3D11,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, HWND, PD3D11_SETUP

  VirtualMethod     Clear,          POINTER                 ;-> 4 REAL4 (RGBA)
  VirtualMethod     CompileShader,  POINTER, XWORD, POINTER, POINTER, POINTER
  VirtualMethod     CreateBuffer,   DWORD, DWORD, POINTER, DWORD, POINTER
  VirtualMethod     CreateShaders,  POINTER, XWORD, POINTER, DWORD, POINTER, POINTER, POINTER
  VirtualMethod     LoadTexture,    PSTRING
  VirtualMethod     Present
  VirtualMethod     Resize,         DWORD, DWORD

  DefineVariable    pDevice,        POINTER,      NULL      ;ID3D11Device
  DefineVariable    pContext,       POINTER,      NULL      ;ID3D11DeviceContext
  DefineVariable    pSwapChain,     POINTER,      NULL      ;IDXGISwapChain
  DefineVariable    pRTV,           POINTER,      NULL      ;ID3D11RenderTargetView
  DefineVariable    pDSV,           POINTER,      NULL      ;ID3D11DepthStencilView
  DefineVariable    pDepthBuffer,   POINTER,      NULL      ;ID3D11Texture2D
  DefineVariable    hWnd,           HWND,         0
  DefineVariable    dWidth,         DWORD,        0         ;Back buffer size
  DefineVariable    dHeight,        DWORD,        0
  DefineVariable    Viewport,       D3D11_VIEWPORT, {}
  DefineVariable    Setup,          D3D11_SETUP,  {}
  DefineVariable    hMonitor,       HMONITOR,     0         ;Full screen monitor or 0
  DefineVariable    pBackBuffer,    POINTER,      NULL      ;ID3D11Texture2D, buffer 0
  DefineVariable    pMsaaTarget,    POINTER,      NULL      ;ID3D11Texture2D or NULL
  DefineVariable    dSwapEffect,    DWORD,        DXGI_SWAP_EFFECT_FLIP_DISCARD
  DefineVariable    dSwapFormat,    DWORD,        0         ;Back buffer format
  DefineVariable    dSwapFlags,     DWORD,        0         ;DXGI_SWAP_CHAIN_FLAG_xxx
  DefineVariable    bTearing,       DWORD,        FALSE     ;Present may tear (no vsync)
ObjectEnd


.code
; ==================================================================================================
;    Direct3D11 implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Direct3D11.Clear
; Purpose:    Bind the render target and the depth buffer, set the viewport and clear both.
; Arguments:  Arg1: -> Color, 4 REAL4 (red, green, blue, alpha).
; Return:     Nothing.

Method Direct3D11.Clear, uses xsi, pColor:POINTER
  SetObject xsi
  .if [xsi].pRTV != NULL
    ICall [xsi].pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, addr [xsi].pRTV, [xsi].pDSV
    ICall [xsi].pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xsi].Viewport
    ICall [xsi].pContext::ID3D11DeviceContext.ClearRenderTargetView, [xsi].pRTV, pColor
    .if [xsi].pDSV != NULL
      ICall [xsi].pContext::ID3D11DeviceContext.ClearDepthStencilView, [xsi].pDSV, \
                             D3D11_CLEAR_DEPTH or D3D11_CLEAR_STENCIL, $CReal4(1.0), 0
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Direct3D11.CompileShader
; Purpose:    Compile HLSL source code. Errors are shown in a message box.
; Arguments:  Arg1: -> Source code (ANSI).
;             Arg2: Source code size in bytes.
;             Arg3: -> Entry point name (ANSI).
;             Arg4: -> Target profile (ANSI), e.g. "vs_4_0".
;             Arg5: -> Variable that receives the ID3D10Blob with the byte code.
; Return:     eax = HRESULT.

Method Direct3D11.CompileShader, uses xbx xsi, pSource:POINTER, xSize:XWORD, pEntry:POINTER, \
                                                pTarget:POINTER, ppCode:POINTER
  local pErrors:POINTER

  SetObject xsi
  mov pErrors, NULL
  invoke D3DCompile, pSource, xSize, $OfsCStrA("Shader"), NULL, NULL, pEntry, pTarget, \
                     D3DCOMPILE_OPTIMIZATION_LEVEL3 or D3DCOMPILE_PACK_MATRIX_ROW_MAJOR, 0, \
                     ppCode, addr pErrors
  mov ebx, eax
  .if pErrors != NULL
    .if FAILED(ebx)
      ICall pErrors::ID3D10Blob.GetBufferPointer
      invoke MessageBoxA, [xsi].hWnd, xax, $OfsCStrA("Shader compilation failed"), \
                          MB_OK or MB_ICONERROR
    .endif
    ICall pErrors::ID3D10Blob.Release                   ;Warnings are ignored
  .elseif FAILED(ebx)
    invoke MessageBox, [xsi].hWnd, $OfsCStr("D3DCompile failed."), $OfsCStr("Direct3D 11"), \
                       MB_OK or MB_ICONERROR
  .endif
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Direct3D11.CreateBuffer
; Purpose:    Create a buffer.
; Arguments:  Arg1: Bind flags (D3D11_BIND_xxx).
;             Arg2: Size in bytes.
;             Arg3: -> Initial data or NULL.
;             Arg4: Usage (D3D11_USAGE_xxx). D3D11_USAGE_DYNAMIC buffers get CPU write access.
;             Arg5: -> Variable that receives the ID3D11Buffer.
; Return:     eax = HRESULT.

Method Direct3D11.CreateBuffer, uses xsi, dBindFlags:DWORD, dSize:DWORD, pInitData:POINTER, \
                                          dUsage:DWORD, ppBuffer:POINTER
  local Desc:D3D11_BUFFER_DESC, Data:D3D11_SUBRESOURCE_DATA, pData:POINTER

  SetObject xsi
  m2m Desc.ByteWidth, dSize, eax
  m2m Desc.Usage, dUsage, eax
  m2m Desc.BindFlags, dBindFlags, eax
  xor eax, eax
  .if dUsage == D3D11_USAGE_DYNAMIC
    mov eax, D3D11_CPU_ACCESS_WRITE
  .endif
  mov Desc.CPUAccessFlags, eax
  mov Desc.MiscFlags, 0
  mov Desc.StructureByteStride, 0
  mov pData, NULL
  .if pInitData != NULL
    m2m Data.pSysMem, pInitData, xax
    mov Data.SysMemPitch, 0
    mov Data.SysMemSlicePitch, 0
    lea xax, Data
    mov pData, xax
  .endif
  ICall [xsi].pDevice::ID3D11Device.CreateBuffer, addr Desc, pData, ppBuffer
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Direct3D11.CreateShaders
; Purpose:    Compile the vertex shader "vs_main" and the pixel shader "ps_main" of an HLSL source
;             (shader model 4.0) and create them with the input layout of the vertex shader.
; Arguments:  Arg1: -> Source code (ANSI).
;             Arg2: Source code size in bytes.
;             Arg3: -> D3D11_INPUT_ELEMENT_DESC array.
;             Arg4: Number of elements.
;             Arg5: -> Variable that receives the ID3D11VertexShader.
;             Arg6: -> Variable that receives the ID3D11InputLayout.
;             Arg7: -> Variable that receives the ID3D11PixelShader.
; Return:     eax = HRESULT. On failure, nothing needs to be released.

Method Direct3D11.CreateShaders, uses xbx xdi xsi, pSource:POINTER, xSize:XWORD, pElements:POINTER,                      dCount:DWORD, ppVS:POINTER, ppLayout:POINTER, ppPS:POINTER
  local pBlob:POINTER, pCode:POINTER, xCodeSize:XWORD

  SetObject xsi
  OCall xsi.CompileShader, pSource, xSize, $OfsCStrA("vs_main"), $OfsCStrA("vs_4_0"), addr pBlob
  .if FAILED(eax)
    ExitMethod
  .endif
  mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
  mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
  ICall [xsi].pDevice::ID3D11Device.CreateVertexShader, pCode, xCodeSize, NULL, ppVS
  mov ebx, eax
  .if SUCCEEDED(eax)
    ICall [xsi].pDevice::ID3D11Device.CreateInputLayout, pElements, dCount, pCode, xCodeSize,                                                          ppLayout
    mov ebx, eax
    .if FAILED(eax)
      mov xdi, ppVS
      mov xcx, POINTER ptr [xdi]
      ICall xcx::IUnknown.Release
      mov POINTER ptr [xdi], NULL
    .endif
  .endif
  ICall pBlob::ID3D10Blob.Release
  .if FAILED(ebx)
    mov eax, ebx
    ExitMethod
  .endif

  OCall xsi.CompileShader, pSource, xSize, $OfsCStrA("ps_main"), $OfsCStrA("ps_4_0"), addr pBlob
  mov ebx, eax
  .if SUCCEEDED(eax)
    mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
    mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
    ICall [xsi].pDevice::ID3D11Device.CreatePixelShader, pCode, xCodeSize, NULL, ppPS
    mov ebx, eax
    ICall pBlob::ID3D10Blob.Release
  .endif
  .if FAILED(ebx)
    mov xdi, ppVS
    mov xcx, POINTER ptr [xdi]
    ICall xcx::IUnknown.Release
    mov POINTER ptr [xdi], NULL
    mov xdi, ppLayout
    mov xcx, POINTER ptr [xdi]
    ICall xcx::IUnknown.Release
    mov POINTER ptr [xdi], NULL
  .endif
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Direct3D11.Done
; Purpose:    Release all interfaces. A full screen swap chain is switched back first (only
;             for safety, the demos never use DXGI full screen).
; Arguments:  None.
; Return:     Nothing.

Method Direct3D11.Done, uses xsi
  SetObject xsi
  .if [xsi].pSwapChain != NULL
    ICall [xsi].pSwapChain::IDXGISwapChain.SetFullscreenState, FALSE, NULL
  .endif
  .if [xsi].pContext != NULL
    ICall [xsi].pContext::ID3D11DeviceContext.ClearState
  .endif
  SAFE_RELEASE_AND_NULLIFY [xsi].pDSV
  SAFE_RELEASE_AND_NULLIFY [xsi].pDepthBuffer
  SAFE_RELEASE_AND_NULLIFY [xsi].pRTV
  SAFE_RELEASE_AND_NULLIFY [xsi].pMsaaTarget
  SAFE_RELEASE_AND_NULLIFY [xsi].pBackBuffer
  SAFE_RELEASE_AND_NULLIFY [xsi].pSwapChain
  SAFE_RELEASE_AND_NULLIFY [xsi].pContext
  SAFE_RELEASE_AND_NULLIFY [xsi].pDevice
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Direct3D11.Init
; Purpose:    Create the device, the immediate context and the swap chain.
; Arguments:  Arg1: -> Owner.
;             Arg2: Render window handle.
;             Arg3: -> D3D11_SETUP. Its dFeatureLevel member is set.
; Return:     eax = HRESULT (S_OK if succeeded).

Method Direct3D11.Init, uses xbx xdi xsi, pOwner:POINTER, hWnd:HWND, pSetup:PD3D11_SETUP
  local pFactory:POINTER, pAdapter:POINTER, pDXGIDevice:POINTER, pOutput:POINTER
  local pDXGIDevice1:POINTER
  local dDriverType:DWORD, dFeatureLevel:DWORD, Rct:RECT
  local SCD:DXGI_SWAP_CHAIN_DESC, OutDesc:DXGI_OUTPUT_DESC
  local pFactory5:POINTER, bAllow:DWORD

  SetObject xsi
  ACall xsi.Init, pOwner
  m2m [xsi].hWnd, hWnd, xax
  invoke MemClone, addr [xsi].Setup, pSetup, sizeof D3D11_SETUP
  mov pFactory, NULL
  mov pAdapter, NULL
  mov pOutput, NULL

  ;Adapter: a given adapter requires D3D_DRIVER_TYPE_UNKNOWN
  mov eax, [xsi].Setup.dDriverType
  mov dDriverType, eax
  .if eax == D3D_DRIVER_TYPE_HARDWARE
    invoke CreateDXGIFactory1, offset IID_IDXGIFactory1, addr pFactory
    .if SUCCEEDED(eax)
      ICall pFactory::IDXGIFactory1.EnumAdapters1, [xsi].Setup.dAdapter, addr pAdapter
      .if SUCCEEDED(eax)
        mov dDriverType, D3D_DRIVER_TYPE_UNKNOWN
      .else
        mov pAdapter, NULL                              ;Use the default adapter
      .endif
      ICall pFactory::IDXGIFactory1.Release
      mov pFactory, NULL
    .endif
  .endif

  invoke D3D11CreateDevice, pAdapter, dDriverType, NULL, D3D11_DEVICE_FLAGS, \
                            NULL, 0, D3D11_SDK_VERSION, addr [xsi].pDevice, addr dFeatureLevel, \
                            addr [xsi].pContext
  .if FAILED(eax)
    mov ebx, eax
    mov [xsi].pDevice, NULL
    mov [xsi].pContext, NULL
    jmp @@Exit
  .endif
  mov eax, dFeatureLevel
  mov [xsi].Setup.dFeatureLevel, eax
  mov xcx, pSetup
  mov [xcx].D3D11_SETUP.dFeatureLevel, eax

  ;At most 1 frame queued: the input of a frame is seen at the next vertical blank
  ;(the default of 3 frames adds up to 50 ms of lag at 60 Hz)
  ICall [xsi].pDevice::ID3D11Device.QueryInterface, offset IID_IDXGIDevice1, addr pDXGIDevice1
  .if SUCCEEDED(eax)
    ICall pDXGIDevice1::IDXGIDevice1.SetMaximumFrameLatency, 1
    ICall pDXGIDevice1::IDXGIDevice1.Release
  .endif

  ;The swap chain must come from the factory that created the device
  ICall [xsi].pDevice::ID3D11Device.QueryInterface, offset IID_IDXGIDevice, addr pDXGIDevice
  mov ebx, eax
  .if SUCCEEDED(eax)
    .if pAdapter == NULL
      ICall pDXGIDevice::IDXGIDevice.GetAdapter, addr pAdapter
    .endif
    ICall pDXGIDevice::IDXGIDevice.Release
    ICall pAdapter::IDXGIAdapter.GetParent, offset IID_IDXGIFactory, addr pFactory
    mov ebx, eax
  .endif
  .if FAILED(ebx)
    mov pFactory, NULL
    jmp @@Exit
  .endif

  ;Swap chain, created windowed with the client size
  invoke GetClientRect, hWnd, addr Rct
  invoke MemZero, addr SCD, sizeof SCD
  m2m SCD.BufferDesc.Width_, Rct.right, eax
  m2m SCD.BufferDesc.Height, Rct.bottom, eax
  m2m SCD.BufferDesc.RefreshRate.Numerator, [xsi].Setup.dRefreshNum, eax
  m2m SCD.BufferDesc.RefreshRate.Denominator, [xsi].Setup.dRefreshDen, eax
  .if [xsi].Setup.dSampleCount == 0
    mov [xsi].Setup.dSampleCount, 1
  .endif

  ;Flip model: no sRGB back buffer (the render target view is sRGB) and no multisampling
  ;(a separate multisampled target is resolved in Present)
  mov eax, [xsi].Setup.dFormat
  .if eax == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
    mov eax, DXGI_FORMAT_R8G8B8A8_UNORM
  .elseif eax == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB
    mov eax, DXGI_FORMAT_B8G8R8A8_UNORM
  .endif
  mov [xsi].dSwapFormat, eax
  m2m SCD.BufferDesc.Format, [xsi].dSwapFormat, eax
  mov SCD.SampleDesc.Count, 1
  mov SCD.SampleDesc.Quality, 0
  mov SCD.BufferUsage, DXGI_USAGE_RENDER_TARGET_OUTPUT
  mov SCD.BufferCount, 2
  m2m SCD.OutputWindow, hWnd, xax
  mov SCD.Windowed, TRUE                                ;Never DXGI exclusive full screen

  ;Tearing (variable refresh, no frame cap without vsync)
  mov [xsi].bTearing, FALSE
  mov [xsi].dSwapFlags, 0
  ICall pFactory::IDXGIFactory.QueryInterface, offset IID_IDXGIFactory5, addr pFactory5
  .if SUCCEEDED(eax)
    mov bAllow, FALSE
    ICall pFactory5::IDXGIFactory5.CheckFeatureSupport, DXGI_FEATURE_PRESENT_ALLOW_TEARING, \
                                                        addr bAllow, sizeof(DWORD)
    .if SUCCEEDED(eax) && bAllow != FALSE
      mov [xsi].bTearing, TRUE
      mov [xsi].dSwapFlags, DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING
    .endif
    ICall pFactory5::IDXGIFactory5.Release
  .endif

  ;Flip discard (Windows 10), flip sequential (Windows 8), discard (Windows 7)
  mov [xsi].dSwapEffect, DXGI_SWAP_EFFECT_FLIP_DISCARD
  .while TRUE
    m2m SCD.SwapEffect, [xsi].dSwapEffect, eax
    m2m SCD.Flags, [xsi].dSwapFlags, eax
    ICall pFactory::IDXGIFactory.CreateSwapChain, [xsi].pDevice, addr SCD, addr [xsi].pSwapChain
    mov ebx, eax
    .break .if SUCCEEDED(eax)
    mov [xsi].pSwapChain, NULL
    .if [xsi].dSwapEffect == DXGI_SWAP_EFFECT_FLIP_DISCARD
      mov [xsi].dSwapEffect, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL
    .elseif [xsi].dSwapEffect == DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL
      ;Old blt model: one buffer, any format, no tearing
      mov [xsi].dSwapEffect, DXGI_SWAP_EFFECT_DISCARD
      mov [xsi].bTearing, FALSE
      mov [xsi].dSwapFlags, 0
      mov SCD.BufferCount, 1
      m2m [xsi].dSwapFormat, [xsi].Setup.dFormat, eax
      m2m SCD.BufferDesc.Format, [xsi].dSwapFormat, eax
    .else
      jmp @@Exit
    .endif
  .endw

  ;No DXGI exclusive full screen: Alt+Enter is handled by D3D11App (borderless window)
  ICall pFactory::IDXGIFactory.MakeWindowAssociation, hWnd, DXGI_MWA_NO_ALT_ENTER

  OCall xsi.Resize, 0, 0

  ;Full screen: remember the monitor of the chosen output, D3D11App covers it with the window
  .if [xsi].Setup.bWindowed == FALSE
    ICall pAdapter::IDXGIAdapter.EnumOutputs, [xsi].Setup.dOutput, addr pOutput
    .if SUCCEEDED(eax)
      ICall pOutput::IDXGIOutput.GetDesc, addr OutDesc
      .if SUCCEEDED(eax)
        m2m [xsi].hMonitor, OutDesc.Monitor_, xax
      .endif
    .else
      mov pOutput, NULL
    .endif
    .if [xsi].hMonitor == 0                             ;Output gone: monitor of the window
      mov [xsi].hMonitor, $invoke(MonitorFromWindow, hWnd, MONITOR_DEFAULTTONEAREST)
    .endif
  .endif
  xor ebx, ebx                                          ;S_OK

@@Exit:
  SAFE_RELEASE pOutput
  SAFE_RELEASE pFactory
  SAFE_RELEASE pAdapter
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Direct3D11.LoadTexture
; Purpose:    Load a .bmp file as texture with a full mipmap chain (generated by the GPU).
;             The texture is opaque (alpha = 1).
; Arguments:  Arg1: -> File name.
; Return:     xax -> ID3D11ShaderResourceView or NULL.

Method Direct3D11.LoadTexture, uses xbx xsi, pFileName:PSTRING
  local hBmp:HBITMAP, BM:BITMAP, BMI:BITMAPINFO, pPixels:POINTER, hDC:HDC
  local TD:D3D11_TEXTURE2D_DESC, pDevice:POINTER, pContext:POINTER
  local pTexture:POINTER, pSRV:POINTER, dPitch:DWORD

  SetObject xsi
  mov pSRV, NULL
  invoke LoadImage, 0, pFileName, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE or LR_CREATEDIBSECTION
  .if xax == 0
    xor eax, eax
    ExitMethod
  .endif
  mov hBmp, xax
  invoke GetObject, hBmp, sizeof BM, addr BM

  ;32 bit top-down copy
  mov eax, BM.bmWidth
  shl eax, 2
  mov dPitch, eax
  mul BM.bmHeight
  mov pPixels, $MemAlloc(eax)
  .if xax != NULL
    invoke MemZero, addr BMI, sizeof BMI
    mov BMI.bmiHeader.biSize, sizeof BITMAPINFOHEADER
    m2m BMI.bmiHeader.biWidth, BM.bmWidth, eax
    mov eax, BM.bmHeight
    neg eax
    mov BMI.bmiHeader.biHeight, eax
    mov BMI.bmiHeader.biPlanes, 1
    mov BMI.bmiHeader.biBitCount, 32
    mov BMI.bmiHeader.biCompression, BI_RGB
    mov hDC, $invoke(GetDC, 0)
    invoke GetDIBits, hDC, hBmp, 0, BM.bmHeight, pPixels, addr BMI, DIB_RGB_COLORS
    mov ebx, eax
    invoke ReleaseDC, 0, hDC
    ;Opaque
    mov xcx, pPixels
    mov eax, BM.bmWidth
    mul BM.bmHeight
    .while eax != 0
      or DWORD ptr [xcx], 0FF000000h
      add xcx, 4
      dec eax
    .endw
  .endif
  invoke DeleteObject, hBmp
  .if pPixels == NULL
    xor eax, eax
    ExitMethod
  .endif
  .if ebx == 0
    MemFree pPixels
    xor eax, eax
    ExitMethod
  .endif

  ;Texture with a full mipmap chain
  m2m pDevice, [xsi].pDevice, xax
  m2m pContext, [xsi].pContext, xax
  invoke MemZero, addr TD, sizeof TD
  m2m TD.Width_, BM.bmWidth, eax
  m2m TD.Height, BM.bmHeight, eax
  mov TD.MipLevels, 0
  mov TD.ArraySize, 1
  mov TD.Format, DXGI_FORMAT_B8G8R8A8_UNORM
  mov TD.SampleDesc.Count, 1
  mov TD.Usage, D3D11_USAGE_DEFAULT
  mov TD.BindFlags, D3D11_BIND_SHADER_RESOURCE or D3D11_BIND_RENDER_TARGET
  mov TD.MiscFlags, D3D11_RESOURCE_MISC_GENERATE_MIPS
  ICall pDevice::ID3D11Device.CreateTexture2D, addr TD, NULL, addr pTexture
  .if SUCCEEDED(eax)
    ICall pContext::ID3D11DeviceContext.UpdateSubresource, pTexture, 0, NULL, pPixels, dPitch, 0
    ICall pDevice::ID3D11Device.CreateShaderResourceView, pTexture, NULL, addr pSRV
    .if SUCCEEDED(eax)
      ICall pContext::ID3D11DeviceContext.GenerateMips, pSRV
    .else
      mov pSRV, NULL
    .endif
    ICall pTexture::ID3D11Texture2D.Release
  .endif
  MemFree pPixels
  mov xax, pSRV
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Direct3D11.Present
; Purpose:    Show the back buffer.
; Arguments:  None.
; Return:     eax = HRESULT.

Method Direct3D11.Present, uses xsi
  local dSync:DWORD, dFlags:DWORD

  SetObject xsi
  .if [xsi].pSwapChain != NULL
    .if [xsi].pMsaaTarget != NULL
      ICall [xsi].pContext::ID3D11DeviceContext.ResolveSubresource, [xsi].pBackBuffer, 0, \
                                                  [xsi].pMsaaTarget, 0, [xsi].dSwapFormat
    .endif
    ;Sync interval 1 with vsync, otherwise 0 and tearing if allowed
    mov dSync, 0
    mov dFlags, 0
    .if [xsi].Setup.bVSync != FALSE
      mov dSync, 1
    .elseif [xsi].bTearing != FALSE
      mov dFlags, DXGI_PRESENT_ALLOW_TEARING
    .endif
    ICall [xsi].pSwapChain::IDXGISwapChain.Present, dSync, dFlags
  .else
    mov eax, E_POINTER
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Direct3D11.Resize
; Purpose:    Resize the swap chain buffers and create the render target and depth/stencil views.
; Arguments:  Arg1: New width or 0 to use the client area.
;             Arg2: New height or 0 to use the client area.
; Return:     eax = HRESULT.

Method Direct3D11.Resize, uses xbx xsi, dWidth:DWORD, dHeight:DWORD
  local Rct:RECT, TD:D3D11_TEXTURE2D_DESC, RTVD:D3D11_RENDER_TARGET_VIEW_DESC

  SetObject xsi
  .if [xsi].pSwapChain == NULL
    mov eax, E_POINTER
    ExitMethod
  .endif
  .if dWidth == 0 || dHeight == 0
    invoke GetClientRect, [xsi].hWnd, addr Rct
    m2m dWidth, Rct.right, eax
    m2m dHeight, Rct.bottom, eax
  .endif
  .if dWidth == 0 || dHeight == 0                       ;Minimized
    xor eax, eax
    ExitMethod
  .endif
  m2m [xsi].dWidth, dWidth, eax
  m2m [xsi].dHeight, dHeight, eax

  ;Release the views, then resize
  ICall [xsi].pContext::ID3D11DeviceContext.OMSetRenderTargets, 0, NULL, NULL
  SAFE_RELEASE_AND_NULLIFY [xsi].pDSV
  SAFE_RELEASE_AND_NULLIFY [xsi].pDepthBuffer
  SAFE_RELEASE_AND_NULLIFY [xsi].pRTV
  SAFE_RELEASE_AND_NULLIFY [xsi].pMsaaTarget
  SAFE_RELEASE_AND_NULLIFY [xsi].pBackBuffer
  ICall [xsi].pSwapChain::IDXGISwapChain.ResizeBuffers, 0, dWidth, dHeight, DXGI_FORMAT_UNKNOWN, \
                                                        [xsi].dSwapFlags
  mov ebx, eax
  .if FAILED(eax)
    ExitMethod
  .endif

  ;Back buffer, kept for the resolve in Present (with flip discard, buffer 0 is always the
  ;current back buffer)
  ICall [xsi].pSwapChain::IDXGISwapChain.GetBuffer, 0, offset IID_ID3D11Texture2D, \
                                                    addr [xsi].pBackBuffer
  mov ebx, eax
  .if FAILED(eax)
    mov [xsi].pBackBuffer, NULL
    ExitMethod
  .endif

  ;Render target view in the setup format (it may be sRGB while the back buffer is UNORM)
  invoke MemZero, addr RTVD, sizeof RTVD
  m2m RTVD.Format, [xsi].Setup.dFormat, eax
  .if [xsi].Setup.dSampleCount > 1
    ;Separate multisampled target. With an sRGB view it must be typeless, so that it can be
    ;resolved into the UNORM back buffer.
    invoke MemZero, addr TD, sizeof TD
    m2m TD.Width_, dWidth, eax
    m2m TD.Height, dHeight, eax
    mov TD.MipLevels, 1
    mov TD.ArraySize, 1
    mov eax, [xsi].Setup.dFormat
    .if eax == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
      mov eax, DXGI_FORMAT_R8G8B8A8_TYPELESS
    .elseif eax == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB
      mov eax, DXGI_FORMAT_B8G8R8A8_TYPELESS
    .endif
    mov TD.Format, eax
    m2m TD.SampleDesc.Count, [xsi].Setup.dSampleCount, eax
    m2m TD.SampleDesc.Quality, [xsi].Setup.dSampleQuality, eax
    mov TD.Usage, D3D11_USAGE_DEFAULT
    mov TD.BindFlags, D3D11_BIND_RENDER_TARGET
    ICall [xsi].pDevice::ID3D11Device.CreateTexture2D, addr TD, NULL, addr [xsi].pMsaaTarget
    mov ebx, eax
    .if FAILED(eax)
      mov [xsi].pMsaaTarget, NULL
      ExitMethod
    .endif
    mov RTVD.ViewDimension, D3D11_RTV_DIMENSION_TEXTURE2DMS
    ICall [xsi].pDevice::ID3D11Device.CreateRenderTargetView, [xsi].pMsaaTarget, addr RTVD, \
                                                              addr [xsi].pRTV
  .else
    mov RTVD.ViewDimension, D3D11_RTV_DIMENSION_TEXTURE2D
    ICall [xsi].pDevice::ID3D11Device.CreateRenderTargetView, [xsi].pBackBuffer, addr RTVD, \
                                                              addr [xsi].pRTV
  .endif
  mov ebx, eax
  .if FAILED(ebx)
    mov [xsi].pRTV, NULL
    mov eax, ebx
    ExitMethod
  .endif

  ;Depth/stencil buffer with the same multisampling as the render target
  .if [xsi].Setup.dDepthFormat != DXGI_FORMAT_UNKNOWN
    invoke MemZero, addr TD, sizeof TD
    m2m TD.Width_, dWidth, eax
    m2m TD.Height, dHeight, eax
    mov TD.MipLevels, 1
    mov TD.ArraySize, 1
    m2m TD.Format, [xsi].Setup.dDepthFormat, eax
    m2m TD.SampleDesc.Count, [xsi].Setup.dSampleCount, eax
    m2m TD.SampleDesc.Quality, [xsi].Setup.dSampleQuality, eax
    .if TD.SampleDesc.Count == 0
      mov TD.SampleDesc.Count, 1
    .endif
    mov TD.Usage, D3D11_USAGE_DEFAULT
    mov TD.BindFlags, D3D11_BIND_DEPTH_STENCIL
    ICall [xsi].pDevice::ID3D11Device.CreateTexture2D, addr TD, NULL, addr [xsi].pDepthBuffer
    mov ebx, eax
    .if SUCCEEDED(eax)
      ICall [xsi].pDevice::ID3D11Device.CreateDepthStencilView, [xsi].pDepthBuffer, NULL, \
                                                                addr [xsi].pDSV
      mov ebx, eax
      .if FAILED(eax)
        mov [xsi].pDSV, NULL
      .endif
    .else
      mov [xsi].pDepthBuffer, NULL
    .endif
  .endif

  ;Viewport covering the whole back buffer
  mov [xsi].Viewport.TopLeftX, 0
  mov [xsi].Viewport.TopLeftY, 0
  fild [xsi].dWidth
  fstp [xsi].Viewport.Width_
  fild [xsi].dHeight
  fstp [xsi].Viewport.Height
  mov [xsi].Viewport.MinDepth, 0
  m2m [xsi].Viewport.MaxDepth, $CReal4(1.0), eax
  ICall [xsi].pContext::ID3D11DeviceContext.OMSetRenderTargets, 1, addr [xsi].pRTV, [xsi].pDSV
  ICall [xsi].pContext::ID3D11DeviceContext.RSSetViewports, 1, addr [xsi].Viewport
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Procedure:  DX_GetResource
; Purpose:    Return the address and size of an RCDATA resource of the executable.
; Arguments:  Arg1: -> Resource name.
;             Arg2: -> XWORD that receives the size.
; Return:     xax -> Resource data or NULL.

DX_GetResource proc pName:PSTRING, pSize:POINTER
  local hRes:HANDLE

  invoke FindResource, hInstance, pName, RT_RCDATA
  .if xax == NULL
    ret
  .endif
  mov hRes, xax
  invoke SizeofResource, hInstance, hRes
  mov xcx, pSize
  mov [xcx], xax                                        ;Upper half is zero in 64 bit
  invoke LoadResource, hInstance, hRes
  .if xax != NULL
    invoke LockResource, xax
  .endif
  ret
DX_GetResource endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DX_ModulePath
; Purpose:    Build a path relative to the folder of the executable.
; Arguments:  Arg1: -> Buffer of MAX_PATH characters.
;             Arg2: -> Relative path, e.g. "..\..\..\..\Resources\BMP\Sky.bmp".
; Return:     Nothing.

DX_ModulePath proc uses xbx pBuffer:PSTRING, pRelPath:PSTRING
  invoke GetModuleFileName, 0, pBuffer, MAX_PATH
  mov xbx, pBuffer
  ;Cut after the last backslash
  xor ecx, ecx
  xor edx, edx
  .while CHR ptr [xbx + xcx*sizeof(CHR)] != 0
    .if CHR ptr [xbx + xcx*sizeof(CHR)] == "\"
      lea edx, [ecx + 1]
    .endif
    inc ecx
  .endw
  mov CHR ptr [xbx + xdx*sizeof(CHR)], 0
  invoke StrCCat, pBuffer, pRelPath, MAX_PATH
  ret
DX_ModulePath endp
