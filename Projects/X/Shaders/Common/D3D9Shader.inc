; ==================================================================================================
; Title:      D3D9Shader.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Purpose:    Minimal Direct3D 9 and D3DCompiler declarations for the ObjAsm shader demos.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             Version C.1.1, December 2026
;               - Render target textures, sampler states, Clear and pretransformed points added
;                 for Fireworks - GPU.
;               - Code\Inc\Windows\d3d9.inc is not used: its h2incX translation dropped arguments
;                 of many interface methods (e.g. SetPixelShaderConstantF, Reset, Present).
;               - The interface tables list the methods in vtable order up to the last one used.
;                 Methods that are not called are declared with the instance pointer only.
; ==================================================================================================


% includelib &LibPath&Windows\d3d9.lib
% includelib &LibPath&Windows\d3dcompiler.lib          ;d3dcompiler_47.dll

D3D_SDK_VERSION                         equ   32
D3DADAPTER_DEFAULT                      equ   0
D3DDEVTYPE_HAL                          equ   1
D3DCREATE_FPU_PRESERVE                  equ   00000002h ;The host uses the x87 FPU
D3DCREATE_SOFTWARE_VERTEXPROCESSING     equ   00000020h
D3DCREATE_HARDWARE_VERTEXPROCESSING     equ   00000040h
D3DFMT_UNKNOWN                          equ   0
D3DSWAPEFFECT_DISCARD                   equ   1
D3DPRESENT_INTERVAL_ONE                 equ   1
D3DPT_TRIANGLESTRIP                     equ   5
D3DFVF_XYZ                              equ   002h
D3DRS_ZENABLE                           equ   7
D3DRS_CULLMODE                          equ   22
D3DCULL_NONE                            equ   1
D3DERR_DEVICELOST                       equ   88760868h
D3DERR_DEVICENOTRESET                   equ   88760869h
D3DFMT_A8R8G8B8                         equ   21
D3DUSAGE_RENDERTARGET                   equ   00000001h
D3DPOOL_DEFAULT                         equ   0
D3DPT_POINTLIST                         equ   1
D3DFVF_XYZRHW                           equ   004h
D3DFVF_DIFFUSE                          equ   040h
D3DCLEAR_TARGET                         equ   00000001h
D3DSAMP_ADDRESSU                        equ   1
D3DSAMP_ADDRESSV                        equ   2
D3DSAMP_BORDERCOLOR                     equ   4
D3DSAMP_MAGFILTER                       equ   5
D3DSAMP_MINFILTER                       equ   6
D3DSAMP_MIPFILTER                       equ   7
D3DTADDRESS_BORDER                      equ   4
D3DTEXF_NONE                            equ   0
D3DTEXF_POINT                           equ   1

D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY equ 00001000h
D3DCOMPILE_OPTIMIZATION_LEVEL3          equ   00008000h

D3DPRESENT_PARAMETERS struct
  BackBufferWidth             DWORD     ?
  BackBufferHeight            DWORD     ?
  BackBufferFormat            DWORD     ?
  BackBufferCount             DWORD     ?
  MultiSampleType             DWORD     ?
  MultiSampleQuality          DWORD     ?
  SwapEffect                  DWORD     ?
if TARGET_BITNESS eq 64
  dPadding                    DWORD     ?               ;Align hDeviceWindow
endif
  hDeviceWindow               HWND      ?
  Windowed                    BOOL      ?
  EnableAutoDepthStencil      BOOL      ?
  AutoDepthStencilFormat      DWORD     ?
  Flags                       DWORD     ?
  FullScreen_RefreshRateInHz  DWORD     ?
  PresentationInterval        DWORD     ?
D3DPRESENT_PARAMETERS ends

Direct3DCreate9 proto WIN_STD_CALL_CONV :DWORD
D3DCompile proto WIN_STD_CALL_CONV :POINTER, :XWORD, :POINTER, :POINTER, :POINTER, \
                                   :POINTER, :POINTER, :DWORD, :DWORD, :POINTER, :POINTER

IDirect3D9Vtbl struct
  BEGIN_INTERFACE
  ??Interface equ <IDirect3D9Vtbl>
  STD_METHOD QueryInterface,              :POINTER, :ptr GUID, :ptr POINTER
  STD_METHOD AddRef,                      :POINTER
  STD_METHOD Release,                     :POINTER
  STD_METHOD RegisterSoftwareDevice,      :POINTER                                    ;Not used
  STD_METHOD GetAdapterCount,             :POINTER                                    ;Not used
  STD_METHOD GetAdapterIdentifier,        :POINTER                                    ;Not used
  STD_METHOD GetAdapterModeCount,         :POINTER                                    ;Not used
  STD_METHOD EnumAdapterModes,            :POINTER                                    ;Not used
  STD_METHOD GetAdapterDisplayMode,       :POINTER                                    ;Not used
  STD_METHOD CheckDeviceType,             :POINTER                                    ;Not used
  STD_METHOD CheckDeviceFormat,           :POINTER                                    ;Not used
  STD_METHOD CheckDeviceMultiSampleType,  :POINTER                                    ;Not used
  STD_METHOD CheckDepthStencilMatch,      :POINTER                                    ;Not used
  STD_METHOD CheckDeviceFormatConversion, :POINTER                                    ;Not used
  STD_METHOD GetDeviceCaps,               :POINTER                                    ;Not used
  STD_METHOD GetAdapterMonitor,           :POINTER                                    ;Not used
  STD_METHOD CreateDevice,                :POINTER, :DWORD, :DWORD, :HWND, :DWORD, :ptr D3DPRESENT_PARAMETERS, :ptr POINTER
  ??Interface equ <>
  END_INTERFACE
IDirect3D9Vtbl ends

IDirect3DDevice9Vtbl struct
  BEGIN_INTERFACE
  ??Interface equ <IDirect3DDevice9Vtbl>
  STD_METHOD QueryInterface,              :POINTER, :ptr GUID, :ptr POINTER
  STD_METHOD AddRef,                      :POINTER
  STD_METHOD Release,                     :POINTER
  STD_METHOD TestCooperativeLevel,        :POINTER
  STD_METHOD GetAvailableTextureMem,      :POINTER                                    ;Not used
  STD_METHOD EvictManagedResources,       :POINTER                                    ;Not used
  STD_METHOD GetDirect3D,                 :POINTER                                    ;Not used
  STD_METHOD GetDeviceCaps,               :POINTER                                    ;Not used
  STD_METHOD GetDisplayMode,              :POINTER                                    ;Not used
  STD_METHOD GetCreationParameters,       :POINTER                                    ;Not used
  STD_METHOD SetCursorProperties,         :POINTER                                    ;Not used
  STD_METHOD SetCursorPosition,           :POINTER                                    ;Not used
  STD_METHOD ShowCursor,                  :POINTER                                    ;Not used
  STD_METHOD CreateAdditionalSwapChain,   :POINTER                                    ;Not used
  STD_METHOD GetSwapChain,                :POINTER                                    ;Not used
  STD_METHOD GetNumberOfSwapChains,       :POINTER                                    ;Not used
  STD_METHOD Reset,                       :POINTER, :ptr D3DPRESENT_PARAMETERS
  STD_METHOD Present,                     :POINTER, :ptr RECT, :ptr RECT, :HWND, :POINTER
  STD_METHOD GetBackBuffer,               :POINTER                                    ;Not used
  STD_METHOD GetRasterStatus,             :POINTER                                    ;Not used
  STD_METHOD SetDialogBoxMode,            :POINTER                                    ;Not used
  STD_METHOD SetGammaRamp,                :POINTER                                    ;Not used
  STD_METHOD GetGammaRamp,                :POINTER                                    ;Not used
  STD_METHOD CreateTexture,               :POINTER, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :DWORD, :ptr POINTER, :ptr HANDLE
  STD_METHOD CreateVolumeTexture,         :POINTER                                    ;Not used
  STD_METHOD CreateCubeTexture,           :POINTER                                    ;Not used
  STD_METHOD CreateVertexBuffer,          :POINTER                                    ;Not used
  STD_METHOD CreateIndexBuffer,           :POINTER                                    ;Not used
  STD_METHOD CreateRenderTarget,          :POINTER                                    ;Not used
  STD_METHOD CreateDepthStencilSurface,   :POINTER                                    ;Not used
  STD_METHOD UpdateSurface,               :POINTER                                    ;Not used
  STD_METHOD UpdateTexture,               :POINTER                                    ;Not used
  STD_METHOD GetRenderTargetData,         :POINTER                                    ;Not used
  STD_METHOD GetFrontBufferData,          :POINTER                                    ;Not used
  STD_METHOD StretchRect,                 :POINTER                                    ;Not used
  STD_METHOD ColorFill,                   :POINTER                                    ;Not used
  STD_METHOD CreateOffscreenPlainSurface, :POINTER                                    ;Not used
  STD_METHOD SetRenderTarget,             :POINTER, :DWORD, :POINTER
  STD_METHOD GetRenderTarget,             :POINTER, :DWORD, :ptr POINTER
  STD_METHOD SetDepthStencilSurface,      :POINTER                                    ;Not used
  STD_METHOD GetDepthStencilSurface,      :POINTER                                    ;Not used
  STD_METHOD BeginScene,                  :POINTER
  STD_METHOD EndScene,                    :POINTER
  STD_METHOD Clear,                       :POINTER, :DWORD, :POINTER, :DWORD, :DWORD, :DWORD, :DWORD   ;Z is a REAL4
  STD_METHOD SetTransform,                :POINTER                                    ;Not used
  STD_METHOD GetTransform,                :POINTER                                    ;Not used
  STD_METHOD MultiplyTransform,           :POINTER                                    ;Not used
  STD_METHOD SetViewport,                 :POINTER                                    ;Not used
  STD_METHOD GetViewport,                 :POINTER                                    ;Not used
  STD_METHOD SetMaterial,                 :POINTER                                    ;Not used
  STD_METHOD GetMaterial,                 :POINTER                                    ;Not used
  STD_METHOD SetLight,                    :POINTER                                    ;Not used
  STD_METHOD GetLight,                    :POINTER                                    ;Not used
  STD_METHOD LightEnable,                 :POINTER                                    ;Not used
  STD_METHOD GetLightEnable,              :POINTER                                    ;Not used
  STD_METHOD SetClipPlane,                :POINTER                                    ;Not used
  STD_METHOD GetClipPlane,                :POINTER                                    ;Not used
  STD_METHOD SetRenderState,              :POINTER, :DWORD, :DWORD
  STD_METHOD GetRenderState,              :POINTER                                    ;Not used
  STD_METHOD CreateStateBlock,            :POINTER                                    ;Not used
  STD_METHOD BeginStateBlock,             :POINTER                                    ;Not used
  STD_METHOD EndStateBlock,               :POINTER                                    ;Not used
  STD_METHOD SetClipStatus,               :POINTER                                    ;Not used
  STD_METHOD GetClipStatus,               :POINTER                                    ;Not used
  STD_METHOD GetTexture,                  :POINTER                                    ;Not used
  STD_METHOD SetTexture,                  :POINTER, :DWORD, :POINTER
  STD_METHOD GetTextureStageState,        :POINTER                                    ;Not used
  STD_METHOD SetTextureStageState,        :POINTER                                    ;Not used
  STD_METHOD GetSamplerState,             :POINTER                                    ;Not used
  STD_METHOD SetSamplerState,             :POINTER, :DWORD, :DWORD, :DWORD
  STD_METHOD ValidateDevice,              :POINTER                                    ;Not used
  STD_METHOD SetPaletteEntries,           :POINTER                                    ;Not used
  STD_METHOD GetPaletteEntries,           :POINTER                                    ;Not used
  STD_METHOD SetCurrentTexturePalette,    :POINTER                                    ;Not used
  STD_METHOD GetCurrentTexturePalette,    :POINTER                                    ;Not used
  STD_METHOD SetScissorRect,              :POINTER                                    ;Not used
  STD_METHOD GetScissorRect,              :POINTER                                    ;Not used
  STD_METHOD SetSoftwareVertexProcessing, :POINTER                                    ;Not used
  STD_METHOD GetSoftwareVertexProcessing, :POINTER                                    ;Not used
  STD_METHOD SetNPatchMode,               :POINTER                                    ;Not used
  STD_METHOD GetNPatchMode,               :POINTER                                    ;Not used
  STD_METHOD DrawPrimitive,               :POINTER                                    ;Not used
  STD_METHOD DrawIndexedPrimitive,        :POINTER                                    ;Not used
  STD_METHOD DrawPrimitiveUP,             :POINTER, :DWORD, :DWORD, :POINTER, :DWORD
  STD_METHOD DrawIndexedPrimitiveUP,      :POINTER                                    ;Not used
  STD_METHOD ProcessVertices,             :POINTER                                    ;Not used
  STD_METHOD CreateVertexDeclaration,     :POINTER                                    ;Not used
  STD_METHOD SetVertexDeclaration,        :POINTER                                    ;Not used
  STD_METHOD GetVertexDeclaration,        :POINTER                                    ;Not used
  STD_METHOD SetFVF,                      :POINTER, :DWORD
  STD_METHOD GetFVF,                      :POINTER                                    ;Not used
  STD_METHOD CreateVertexShader,          :POINTER, :ptr DWORD, :ptr POINTER
  STD_METHOD SetVertexShader,             :POINTER, :POINTER
  STD_METHOD GetVertexShader,             :POINTER                                    ;Not used
  STD_METHOD SetVertexShaderConstantF,    :POINTER                                    ;Not used
  STD_METHOD GetVertexShaderConstantF,    :POINTER                                    ;Not used
  STD_METHOD SetVertexShaderConstantI,    :POINTER                                    ;Not used
  STD_METHOD GetVertexShaderConstantI,    :POINTER                                    ;Not used
  STD_METHOD SetVertexShaderConstantB,    :POINTER                                    ;Not used
  STD_METHOD GetVertexShaderConstantB,    :POINTER                                    ;Not used
  STD_METHOD SetStreamSource,             :POINTER                                    ;Not used
  STD_METHOD GetStreamSource,             :POINTER                                    ;Not used
  STD_METHOD SetStreamSourceFreq,         :POINTER                                    ;Not used
  STD_METHOD GetStreamSourceFreq,         :POINTER                                    ;Not used
  STD_METHOD SetIndices,                  :POINTER                                    ;Not used
  STD_METHOD GetIndices,                  :POINTER                                    ;Not used
  STD_METHOD CreatePixelShader,           :POINTER, :ptr DWORD, :ptr POINTER
  STD_METHOD SetPixelShader,              :POINTER, :POINTER
  STD_METHOD GetPixelShader,              :POINTER                                    ;Not used
  STD_METHOD SetPixelShaderConstantF,     :POINTER, :DWORD, :ptr REAL4, :DWORD
  ??Interface equ <>
  END_INTERFACE
IDirect3DDevice9Vtbl ends

IDirect3DTexture9Vtbl struct
  BEGIN_INTERFACE
  ??Interface equ <IDirect3DTexture9Vtbl>
  STD_METHOD QueryInterface,              :POINTER, :ptr GUID, :ptr POINTER
  STD_METHOD AddRef,                      :POINTER
  STD_METHOD Release,                     :POINTER
  STD_METHOD GetDevice,                   :POINTER                                    ;Not used
  STD_METHOD SetPrivateData,              :POINTER                                    ;Not used
  STD_METHOD GetPrivateData,              :POINTER                                    ;Not used
  STD_METHOD FreePrivateData,             :POINTER                                    ;Not used
  STD_METHOD SetPriority,                 :POINTER                                    ;Not used
  STD_METHOD GetPriority,                 :POINTER                                    ;Not used
  STD_METHOD PreLoad,                     :POINTER                                    ;Not used
  STD_METHOD GetType,                     :POINTER                                    ;Not used
  STD_METHOD SetLOD,                      :POINTER                                    ;Not used
  STD_METHOD GetLOD,                      :POINTER                                    ;Not used
  STD_METHOD GetLevelCount,               :POINTER                                    ;Not used
  STD_METHOD SetAutoGenFilterType,        :POINTER                                    ;Not used
  STD_METHOD GetAutoGenFilterType,        :POINTER                                    ;Not used
  STD_METHOD GenerateMipSubLevels,        :POINTER                                    ;Not used
  STD_METHOD GetLevelDesc,                :POINTER                                    ;Not used
  STD_METHOD GetSurfaceLevel,             :POINTER, :DWORD, :ptr POINTER
  ??Interface equ <>
  END_INTERFACE
IDirect3DTexture9Vtbl ends

ID3DBlobVtbl struct
  BEGIN_INTERFACE
  ??Interface equ <ID3DBlobVtbl>
  STD_METHOD QueryInterface,              :POINTER, :ptr GUID, :ptr POINTER
  STD_METHOD AddRef,                      :POINTER
  STD_METHOD Release,                     :POINTER
  STD_METHOD GetBufferPointer,            :POINTER
  STD_METHOD GetBufferSize,               :POINTER
  ??Interface equ <>
  END_INTERFACE
ID3DBlobVtbl ends
