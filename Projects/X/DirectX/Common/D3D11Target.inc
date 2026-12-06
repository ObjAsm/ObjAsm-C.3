; ==================================================================================================
; Title:      D3D11Target.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    Render targets and single shaders for the Direct3D 11 demos 14 and up.
; Notes:      Version C.1.0, December 2026
;               - RENDER_TARGET holds a 2D texture with its views and a viewport of its size.
;                 DXGI_FORMAT_D32_FLOAT makes a depth target that shaders can read
;                 (R32_TYPELESS texture, D32_FLOAT depth view, R32_FLOAT resource view),
;                 every other format a color target (render target view and resource view).
;               - DX_CreateShader compiles one entry point of an HLSL source and creates the
;                 shader of the stage that the profile names (vs, ps, gs, hs, ds or cs).
;               - Requires Direct3D11.inc.
; ==================================================================================================


RENDER_TARGET struct
  pTexture      POINTER         ?                       ;ID3D11Texture2D
  pRTV          POINTER         ?                       ;ID3D11RenderTargetView (color target)
  pDSV          POINTER         ?                       ;ID3D11DepthStencilView (depth target)
  pSRV          POINTER         ?                       ;ID3D11ShaderResourceView
  dWidth        DWORD           ?
  dHeight       DWORD           ?
  Viewport      D3D11_VIEWPORT  <>
RENDER_TARGET ends
PRENDER_TARGET typedef ptr RENDER_TARGET

RT_Release proto :PRENDER_TARGET

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  RT_Create
; Purpose:    Create a render target with its views. A target that exists is released first.
; Arguments:  Arg1: -> ID3D11Device.
;             Arg2: -> RENDER_TARGET.
;             Arg3: Width in pixels.
;             Arg4: Height in pixels.
;             Arg5: DXGI_FORMAT_xxx. DXGI_FORMAT_D32_FLOAT makes a depth target.
; Return:     eax = HRESULT. On failure the RENDER_TARGET is empty.

RT_Create proc uses xbx xdi pDevice:POINTER, pTarget:PRENDER_TARGET, dWidth:DWORD, \
                           dHeight:DWORD, dFormat:DWORD
  local TD:D3D11_TEXTURE2D_DESC, DSVD:D3D11_DEPTH_STENCIL_VIEW_DESC
  local SRVD:D3D11_SHADER_RESOURCE_VIEW_DESC, pSRVD:POINTER

  invoke RT_Release, pTarget
  mov xbx, pTarget
  m2m [xbx].RENDER_TARGET.dWidth, dWidth, eax
  m2m [xbx].RENDER_TARGET.dHeight, dHeight, eax
  mov [xbx].RENDER_TARGET.Viewport.TopLeftX, 0
  mov [xbx].RENDER_TARGET.Viewport.TopLeftY, 0
  fild dWidth
  fstp [xbx].RENDER_TARGET.Viewport.Width_
  fild dHeight
  fstp [xbx].RENDER_TARGET.Viewport.Height
  mov [xbx].RENDER_TARGET.Viewport.MinDepth, 0
  mov [xbx].RENDER_TARGET.Viewport.MaxDepth, 3F800000h     ;1.0

  invoke MemZero, addr TD, sizeof TD
  m2m TD.Width_, dWidth, eax
  m2m TD.Height, dHeight, eax
  mov TD.MipLevels, 1
  mov TD.ArraySize, 1
  mov TD.SampleDesc.Count, 1
  mov TD.Usage, D3D11_USAGE_DEFAULT
  mov pSRVD, NULL
  .if dFormat == DXGI_FORMAT_D32_FLOAT
    mov TD.Format, DXGI_FORMAT_R32_TYPELESS
    mov TD.BindFlags, D3D11_BIND_DEPTH_STENCIL or D3D11_BIND_SHADER_RESOURCE
  .else
    m2m TD.Format, dFormat, eax
    mov TD.BindFlags, D3D11_BIND_RENDER_TARGET or D3D11_BIND_SHADER_RESOURCE
  .endif
  ICall pDevice::ID3D11Device.CreateTexture2D, addr TD, NULL, addr [xbx].RENDER_TARGET.pTexture
  .if FAILED(eax)
    jmp @@Error
  .endif

  .if dFormat == DXGI_FORMAT_D32_FLOAT
    invoke MemZero, addr DSVD, sizeof DSVD
    mov DSVD.Format, DXGI_FORMAT_D32_FLOAT
    mov DSVD.ViewDimension, D3D11_DSV_DIMENSION_TEXTURE2D
    ICall pDevice::ID3D11Device.CreateDepthStencilView, [xbx].RENDER_TARGET.pTexture, addr DSVD, \
                                                        addr [xbx].RENDER_TARGET.pDSV
    .if FAILED(eax)
      jmp @@Error
    .endif
    invoke MemZero, addr SRVD, sizeof SRVD
    mov SRVD.Format, DXGI_FORMAT_R32_FLOAT
    mov SRVD.ViewDimension, D3D11_SRV_DIMENSION_TEXTURE2D
    mov SRVD.Texture2D.MipLevels, 1
    lea xax, SRVD
    mov pSRVD, xax
  .else
    ICall pDevice::ID3D11Device.CreateRenderTargetView, [xbx].RENDER_TARGET.pTexture, NULL, \
                                                        addr [xbx].RENDER_TARGET.pRTV
    .if FAILED(eax)
      jmp @@Error
    .endif
  .endif
  ICall pDevice::ID3D11Device.CreateShaderResourceView, [xbx].RENDER_TARGET.pTexture, pSRVD, \
                                                        addr [xbx].RENDER_TARGET.pSRV
  .if SUCCEEDED(eax)
    ret
  .endif

@@Error:
  mov edi, eax
  invoke RT_Release, pTarget
  mov eax, edi
  ret
RT_Create endp

; --------------------------------------------------------------------------------------------------
; Procedure:  RT_Release
; Purpose:    Release the texture and the views of a render target.
; Arguments:  Arg1: -> RENDER_TARGET.
; Return:     Nothing.

RT_Release proc uses xbx pTarget:PRENDER_TARGET
  mov xbx, pTarget
  SAFE_RELEASE_AND_NULLIFY [xbx].RENDER_TARGET.pSRV
  SAFE_RELEASE_AND_NULLIFY [xbx].RENDER_TARGET.pDSV
  SAFE_RELEASE_AND_NULLIFY [xbx].RENDER_TARGET.pRTV
  SAFE_RELEASE_AND_NULLIFY [xbx].RENDER_TARGET.pTexture
  ret
RT_Release endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DX_CreateShader
; Purpose:    Compile one entry point of an HLSL source and create the shader.
; Arguments:  Arg1: -> Direct3D11.
;             Arg2: -> Source code (ANSI).
;             Arg3: Source code size in bytes.
;             Arg4: -> Entry point name (ANSI).
;             Arg5: -> Profile (ANSI): "vs_5_0", "ps_5_0", "gs_5_0", "hs_5_0", "ds_5_0", "cs_5_0"
;                   or a 4_0 profile. The first letter selects the stage.
;             Arg6: -> Variable that receives the shader interface.
; Return:     eax = HRESULT.

DX_CreateShader proc uses xbx xdi pD3D:$ObjPtr(Direct3D11), pSource:POINTER, xSize:XWORD, \
                                  pEntry:POINTER, pProfile:POINTER, ppShader:POINTER
  local pDevice:POINTER, pBlob:POINTER, pCode:POINTER, xCodeSize:XWORD

  mov xbx, pD3D
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  OCall xbx::Direct3D11.CompileShader, pSource, xSize, pEntry, pProfile, addr pBlob
  .if FAILED(eax)
    ret
  .endif
  mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
  mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
  mov xax, pProfile
  movzx eax, CHRA ptr [xax]
  .if eax == "v"
    ICall pDevice::ID3D11Device.CreateVertexShader, pCode, xCodeSize, NULL, ppShader
  .elseif eax == "p"
    ICall pDevice::ID3D11Device.CreatePixelShader, pCode, xCodeSize, NULL, ppShader
  .elseif eax == "g"
    ICall pDevice::ID3D11Device.CreateGeometryShader, pCode, xCodeSize, NULL, ppShader
  .elseif eax == "h"
    ICall pDevice::ID3D11Device.CreateHullShader, pCode, xCodeSize, NULL, ppShader
  .elseif eax == "d"
    ICall pDevice::ID3D11Device.CreateDomainShader, pCode, xCodeSize, NULL, ppShader
  .elseif eax == "c"
    ICall pDevice::ID3D11Device.CreateComputeShader, pCode, xCodeSize, NULL, ppShader
  .else
    mov eax, E_INVALIDARG
  .endif
  mov edi, eax
  ICall pBlob::ID3D10Blob.Release
  mov eax, edi
  ret
DX_CreateShader endp
