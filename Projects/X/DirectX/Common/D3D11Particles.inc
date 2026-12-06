; ==================================================================================================
; Title:      D3D11Particles.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Direct3D 11 particle effects of the DirectX demos.
; Notes:      Version C.1.0, December 2026
;               - Successor of D3D_ParticleSystem, D3D_Smoke, D3D_Snowfall and D3D_LaserBeam.
;               - D3D11Quads draws batches of textured, colored quads in world space. Billboards
;                 face the camera (its right and up axes). Two blend modes, like the originals:
;                   D3D11Q_DARKEN   dest * (1 - src)        smoke
;                   D3D11Q_LIGHTEN  src + dest * (1 - src)  snow, laser beam
;                 The depth test is on, depth writes are off, no culling.
;               - D3D11Smoke, D3D11Snowfall and D3D11LaserBeam keep their particles in plain arrays
;                 and add them to a D3D11Quads batch. Each effect owns its texture.
;               - Requires Direct3D11.inc, DXMath.inc and D3D11Camera.inc.
; ==================================================================================================


D3D11Q_DARKEN     equ   0
D3D11Q_LIGHTEN    equ   1

D3D11Q_VERTEX struct
  Pos       DXVECTOR3   <>
  dColor    DWORD       ?                               ;D3DCOLOR = B8G8R8A8_UNORM
  r4U       REAL4       ?
  r4V       REAL4       ?
D3D11Q_VERTEX ends

.const
D3D11Q_Shader \
  CHRA "cbuffer Frame : register(b0) { float4x4 ViewProj; };", 13, 10
  CHRA "Texture2D Tex : register(t0);", 13, 10
  CHRA "SamplerState Smp : register(s0);", 13, 10
  CHRA "struct VS_IN { float3 Pos : POSITION; float4 Col : COLOR; float2 Tex : TEXCOORD; };", 13, 10
  CHRA "struct PS_IN { float4 Pos : SV_POSITION; float4 Col : COLOR; float2 Tex : TEXCOORD; };", 13, 10
  CHRA "PS_IN vs_main(VS_IN In) {", 13, 10
  CHRA "  PS_IN Out;", 13, 10
  CHRA "  Out.Pos = mul(float4(In.Pos, 1.0), ViewProj);", 13, 10
  CHRA "  Out.Col = In.Col; Out.Tex = In.Tex; return Out; }", 13, 10
  CHRA "float4 ps_main(PS_IN In) : SV_TARGET {", 13, 10
  CHRA "  return Tex.Sample(Smp, In.Tex) * In.Col; }", 13, 10
D3D11Q_SHADER_SIZE equ $ - D3D11Q_Shader

D3D11Q_szPosition   CHRA  "POSITION", 0
D3D11Q_szColor      CHRA  "COLOR", 0
D3D11Q_szTexCoord   CHRA  "TEXCOORD", 0
D3D11Q_Layout D3D11_INPUT_ELEMENT_DESC \
              {offset D3D11Q_szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11Q_VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11Q_szColor, 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, D3D11Q_VERTEX.dColor, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11Q_szTexCoord, 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11Q_VERTEX.r4U, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  DX_Random
; Purpose:    Pseudo random number (xorshift32).
; Arguments:  Arg1: -> DWORD seed (not 0).
; Return:     xmm0 = REAL4 in [0, 1).

DX_Random proc pSeed:POINTER
  mov xcx, pSeed
  mov eax, [xcx]
  mov edx, eax
  shl edx, 13
  xor eax, edx
  mov edx, eax
  shr edx, 17
  xor eax, edx
  mov edx, eax
  shl edx, 5
  xor eax, edx
  mov [xcx], eax
  shr eax, 8                                            ;24 bits
  cvtsi2ss xmm0, eax
  mulss xmm0, $CReal4(0.000000059604645)                     ;1 / 2^24
  ret
DX_Random endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DX_RandomRange
; Purpose:    Pseudo random number in a range.
; Arguments:  Arg1: -> DWORD seed.
;             Arg2: Minimum.
;             Arg3: Maximum.
; Return:     xmm0 = REAL4 in [Minimum, Maximum).

DX_RandomRange proc pSeed:POINTER, r4Min:REAL4, r4Max:REAL4
  invoke DX_Random, pSeed
  movss xmm1, r4Max
  subss xmm1, r4Min
  mulss xmm0, xmm1
  addss xmm0, r4Min
  ret
DX_RandomRange endp


; --------------------------------------------------------------------------------------------------
; Object:     D3D11Quads
; Purpose:    Batch renderer of textured quads.

Object D3D11Quads,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, $ObjPtr(Direct3D11), DWORD

  VirtualMethod     AddBillboard,   POINTER, REAL4, REAL4, DWORD
  VirtualMethod     AddQuad,        POINTER
  VirtualMethod     Begin,          $ObjPtr(D3D11Camera)
  VirtualMethod     Flush,          POINTER, DWORD

  DefineVariable    pD3D,           $ObjPtr(Direct3D11),  NULL
  DefineVariable    pCamera,        $ObjPtr(D3D11Camera), NULL
  DefineVariable    pVS,            POINTER,    NULL
  DefineVariable    pPS,            POINTER,    NULL
  DefineVariable    pLayout,        POINTER,    NULL
  DefineVariable    pVB,            POINTER,    NULL    ;Dynamic vertex buffer
  DefineVariable    pIB,            POINTER,    NULL    ;Immutable index buffer
  DefineVariable    pCB,            POINTER,    NULL
  DefineVariable    pBlend,         POINTER,    2 dup(NULL)   ;D3D11Q_DARKEN, D3D11Q_LIGHTEN
  DefineVariable    pDepth,         POINTER,    NULL
  DefineVariable    pRaster,        POINTER,    NULL
  DefineVariable    pSampler,       POINTER,    NULL
  DefineVariable    pVertices,      POINTER,    NULL    ;-> D3D11Q_VERTEX array (CPU copy)
  DefineVariable    dCount,         DWORD,      0       ;Quads in the batch
  DefineVariable    dMaxQuads,      DWORD,      0
ObjectEnd


; --------------------------------------------------------------------------------------------------
; Object:     D3D11Smoke
; Purpose:    Smoke cloud: gray billboards that rise from an origin and fade out.

D3D11S_PARTICLE struct
  vPosition DXVECTOR3   <>
  vVelocity DXVECTOR3   <>
  r4Age     REAL4       ?                               ;Seconds
  dColor    DWORD       ?
D3D11S_PARTICLE ends

Object D3D11Smoke,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, $ObjPtr(Direct3D11), PSTRING, DWORD

  VirtualMethod     Render,         $ObjPtr(D3D11Quads)
  VirtualMethod     Respawn,        POINTER
  VirtualMethod     Setup
  VirtualMethod     Update,         REAL4

  DefineVariable    pSRV,           POINTER,    NULL    ;Texture
  DefineVariable    pParticles,     POINTER,    NULL    ;-> D3D11S_PARTICLE array
  DefineVariable    dCount,         DWORD,      0
  DefineVariable    dSeed,          DWORD,      12345678h
  DefineVariable    vOrigin,        DXVECTOR3,  {0.0, 0.0, 0.0}
  DefineVariable    r4MaxDistance,  REAL4,      2.0     ;Particles die at this distance
  DefineVariable    r4SizeX,        REAL4,      1.0     ;Half size
  DefineVariable    r4SizeY,        REAL4,      1.0
  DefineVariable    r4RcpTauGen,    REAL4,      1.0     ;1 / fade in time [1/s]
ObjectEnd


; --------------------------------------------------------------------------------------------------
; Object:     D3D11Snowfall
; Purpose:    Snow flakes that fall in a box and start again at the top.

D3D11F_FLAKE struct
  vPosition DXVECTOR3   <>
  vVelocity DXVECTOR3   <>
D3D11F_FLAKE ends

Object D3D11Snowfall,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, $ObjPtr(Direct3D11), PSTRING, DWORD

  VirtualMethod     Render,         $ObjPtr(D3D11Quads)
  VirtualMethod     Respawn,        POINTER, DWORD
  VirtualMethod     Setup
  VirtualMethod     Update,         REAL4

  DefineVariable    pSRV,           POINTER,    NULL
  DefineVariable    pFlakes,        POINTER,    NULL    ;-> D3D11F_FLAKE array
  DefineVariable    dCount,         DWORD,      0
  DefineVariable    dSeed,          DWORD,      87654321h
  DefineVariable    vOrigin,        DXVECTOR3,  {0.0, 0.0, 0.0}   ;Top left front corner
  DefineVariable    r4Width,        REAL4,      1.0     ;x extent
  DefineVariable    r4Depth,        REAL4,      1.0     ;z extent
  DefineVariable    r4Ground,       REAL4,      0.0     ;Bottom y
  DefineVariable    r4SizeX,        REAL4,      0.1     ;Half size
  DefineVariable    r4SizeY,        REAL4,      0.1
ObjectEnd


; --------------------------------------------------------------------------------------------------
; Object:     D3D11LaserBeam
; Purpose:    Laser beam: a quad between two points that always faces the camera.

Object D3D11LaserBeam,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, $ObjPtr(Direct3D11), PSTRING

  VirtualMethod     Render,         $ObjPtr(D3D11Quads)
  VirtualMethod     Update,         REAL4, DWORD

  DefineVariable    pSRV,           POINTER,    NULL
  DefineVariable    vOrigin,        DXVECTOR3,  {0.0, 0.0, 0.0}
  DefineVariable    vTarget,        DXVECTOR3,  {0.0, 0.0, 0.0}
  DefineVariable    r4Size,         REAL4,      1.0     ;Half width
  DefineVariable    dOriginColor,   DWORD,      0FFFF4000h
  DefineVariable    dTargetColor,   DWORD,      0FFFF0000h
  DefineVariable    r4Intensity,    REAL4,      0.0     ;0.0 .. 1.0
  DefineVariable    r4Tau,          REAL4,      7.5     ;1 / switching time [1/s]
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  DX_ScaleColor
; Purpose:    Scale the RGB components of a D3DCOLOR (alpha = 0FFh).
; Arguments:  Arg1: D3DCOLOR.
;             Arg2: Factor 0 .. 256.
; Return:     eax = Scaled color.

DX_ScaleColor proc dColor:DWORD, dFactor:DWORD
  mov ecx, dColor
  mov edx, ecx
  and ecx, 0000FF00h
  and edx, 00FF00FFh
  imul ecx, dFactor
  imul edx, dFactor
  shr ecx, 8
  shr edx, 8
  and ecx, 0000FF00h
  and edx, 00FF00FFh
  lea eax, [ecx + edx]
  or eax, 0FF000000h
  ret
DX_ScaleColor endp

; ==================================================================================================
;    D3D11Quads implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Quads.AddBillboard
; Purpose:    Add a quad around a point that faces the camera.
; Arguments:  Arg1: -> Center (DXVECTOR3).
;             Arg2: Half width.
;             Arg3: Half height.
;             Arg4: D3DCOLOR.
; Return:     Nothing.

Method D3D11Quads.AddBillboard, uses xbx xsi, pCenter:POINTER, r4SizeX:REAL4, r4SizeY:REAL4, \
                                              dColor:DWORD
  local Quad[4]:D3D11Q_VERTEX, vRight:DXVECTOR3, vUp:DXVECTOR3

  SetObject xsi
  mov xbx, [xsi].pCamera
  invoke DXM_Vec3Scale, addr vRight, addr [xbx].$Obj(D3D11Camera).vRight, r4SizeX
  invoke DXM_Vec3Scale, addr vUp, addr [xbx].$Obj(D3D11Camera).vUp, r4SizeY
  ;0 = bottom left, 1 = bottom right, 2 = top left, 3 = top right
  invoke DXM_Vec3Subtract, addr Quad[0*sizeof D3D11Q_VERTEX].Pos, pCenter, addr vRight
  invoke DXM_Vec3Subtract, addr Quad[0*sizeof D3D11Q_VERTEX].Pos, \
                           addr Quad[0*sizeof D3D11Q_VERTEX].Pos, addr vUp
  invoke DXM_Vec3Add, addr Quad[1*sizeof D3D11Q_VERTEX].Pos, pCenter, addr vRight
  invoke DXM_Vec3Subtract, addr Quad[1*sizeof D3D11Q_VERTEX].Pos, \
                           addr Quad[1*sizeof D3D11Q_VERTEX].Pos, addr vUp
  invoke DXM_Vec3Subtract, addr Quad[2*sizeof D3D11Q_VERTEX].Pos, pCenter, addr vRight
  invoke DXM_Vec3Add, addr Quad[2*sizeof D3D11Q_VERTEX].Pos, \
                      addr Quad[2*sizeof D3D11Q_VERTEX].Pos, addr vUp
  invoke DXM_Vec3Add, addr Quad[3*sizeof D3D11Q_VERTEX].Pos, pCenter, addr vRight
  invoke DXM_Vec3Add, addr Quad[3*sizeof D3D11Q_VERTEX].Pos, \
                      addr Quad[3*sizeof D3D11Q_VERTEX].Pos, addr vUp
  mov eax, dColor
  mov Quad[0*sizeof D3D11Q_VERTEX].dColor, eax
  mov Quad[1*sizeof D3D11Q_VERTEX].dColor, eax
  mov Quad[2*sizeof D3D11Q_VERTEX].dColor, eax
  mov Quad[3*sizeof D3D11Q_VERTEX].dColor, eax
  xor eax, eax
  mov ecx, 3F800000h                                    ;1.0
  mov Quad[0*sizeof D3D11Q_VERTEX].r4U, eax
  mov Quad[0*sizeof D3D11Q_VERTEX].r4V, ecx
  mov Quad[1*sizeof D3D11Q_VERTEX].r4U, ecx
  mov Quad[1*sizeof D3D11Q_VERTEX].r4V, ecx
  mov Quad[2*sizeof D3D11Q_VERTEX].r4U, eax
  mov Quad[2*sizeof D3D11Q_VERTEX].r4V, eax
  mov Quad[3*sizeof D3D11Q_VERTEX].r4U, ecx
  mov Quad[3*sizeof D3D11Q_VERTEX].r4V, eax
  OCall xsi.AddQuad, addr Quad
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Quads.AddQuad
; Purpose:    Add a quad to the batch.
; Arguments:  Arg1: -> 4 D3D11Q_VERTEX: bottom left, bottom right, top left, top right.
; Return:     Nothing.

Method D3D11Quads.AddQuad, uses xdi xsi, pQuad:POINTER
  SetObject xsi
  mov eax, [xsi].dCount
  .if eax < [xsi].dMaxQuads
    imul edi, eax, 4*sizeof D3D11Q_VERTEX
    add xdi, [xsi].pVertices
    invoke MemClone, xdi, pQuad, 4*sizeof D3D11Q_VERTEX
    inc [xsi].dCount
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Quads.Begin
; Purpose:    Start a batch seen by a camera.
; Arguments:  Arg1: -> D3D11Camera.
; Return:     Nothing.

Method D3D11Quads.Begin, uses xsi, pCamera:$ObjPtr(D3D11Camera)
  local pContext:POINTER, pViewProj:POINTER

  SetObject xsi
  mov xax, pCamera
  mov [xsi].pCamera, xax
  lea xax, [xax].$Obj(D3D11Camera).mViewProj
  mov pViewProj, xax
  mov xcx, [xsi].pD3D
  m2m pContext, [xcx].$Obj(Direct3D11).pContext, xdx
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, pViewProj, 0, 0
  mov [xsi].dCount, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Quads.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method D3D11Quads.Done, uses xsi
  SetObject xsi
  .if [xsi].pVertices != NULL
    MemFree [xsi].pVertices
  .endif
  SAFE_RELEASE_AND_NULLIFY [xsi].pSampler
  SAFE_RELEASE_AND_NULLIFY [xsi].pRaster
  SAFE_RELEASE_AND_NULLIFY [xsi].pDepth
  SAFE_RELEASE_AND_NULLIFY [xsi].pBlend[0]
  SAFE_RELEASE_AND_NULLIFY [xsi].pBlend[sizeof POINTER]
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pIB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pLayout
  SAFE_RELEASE_AND_NULLIFY [xsi].pPS
  SAFE_RELEASE_AND_NULLIFY [xsi].pVS
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Quads.Flush
; Purpose:    Draw the batch with a texture and a blend mode, then empty it.
; Arguments:  Arg1: -> ID3D11ShaderResourceView.
;             Arg2: D3D11Q_DARKEN or D3D11Q_LIGHTEN.
; Return:     Nothing.

Method D3D11Quads.Flush, uses xbx xsi, pSRV:POINTER, dBlend:DWORD
  local pContext:POINTER, MR:D3D11_MAPPED_SUBRESOURCE, dStride:DWORD, dOffset:DWORD
  local dIndices:DWORD

  SetObject xsi
  .if [xsi].dCount == 0
    ExitMethod
  .endif
  mov xax, [xsi].pD3D
  m2m pContext, [xax].$Obj(Direct3D11).pContext, xcx

  ICall pContext::ID3D11DeviceContext.Map, [xsi].pVB, 0, D3D11_MAP_WRITE_DISCARD, 0, addr MR
  .if SUCCEEDED(eax)
    mov eax, [xsi].dCount
    imul eax, 4*sizeof D3D11Q_VERTEX
    invoke MemClone, MR.pData, [xsi].pVertices, eax
    ICall pContext::ID3D11DeviceContext.Unmap, [xsi].pVB, 0

    mov dStride, sizeof D3D11Q_VERTEX
    mov dOffset, 0
    ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
    ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, \
                                        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
    ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pVB, \
                                        addr dStride, addr dOffset
    ICall pContext::ID3D11DeviceContext.IASetIndexBuffer, [xsi].pIB, DXGI_FORMAT_R16_UINT, 0
    ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
    ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
    ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
    ICall pContext::ID3D11DeviceContext.PSSetSamplers, 0, 1, addr [xsi].pSampler
    ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 1, addr pSRV
    mov eax, dBlend
    and eax, 1
    mov xbx, [xsi].pBlend[xax*sizeof(POINTER)]
    ICall pContext::ID3D11DeviceContext.OMSetBlendState, xbx, NULL, 0FFFFFFFFh
    ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, [xsi].pDepth, 0
    ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRaster
    imul eax, [xsi].dCount, 6
    mov dIndices, eax
    ICall pContext::ID3D11DeviceContext.DrawIndexed, dIndices, 0, 0
    ;Back to the defaults
    ICall pContext::ID3D11DeviceContext.OMSetBlendState, NULL, NULL, 0FFFFFFFFh
    ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, NULL, 0
    ICall pContext::ID3D11DeviceContext.RSSetState, NULL
  .endif
  mov [xsi].dCount, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Quads.Init
; Purpose:    Create the shaders, buffers and states.
; Arguments:  Arg1: -> Owner.
;             Arg2: -> Direct3D11.
;             Arg3: Maximal number of quads in a batch (<= 16384).
; Return:     eax = HRESULT.

Method D3D11Quads.Init, uses xbx xdi xsi, pOwner:POINTER, pD3D:$ObjPtr(Direct3D11), \
                                          dMaxQuads:DWORD
  local pDevice:POINTER, pIndices:POINTER, dSize:DWORD, hResult:DWORD
  local BD:D3D11_BLEND_DESC, DSD:D3D11_DEPTH_STENCIL_DESC, RD:D3D11_RASTERIZER_DESC
  local SmpD:D3D11_SAMPLER_DESC

  SetObject xsi
  ACall xsi.Init, pOwner
  mov xbx, pD3D
  mov [xsi].pD3D, xbx
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  mov eax, dMaxQuads
  .if eax > 16384
    mov eax, 16384
  .endif
  mov [xsi].dMaxQuads, eax

  OCall xbx::Direct3D11.CreateShaders, offset D3D11Q_Shader, D3D11Q_SHADER_SIZE, \
                                       offset D3D11Q_Layout, lengthof D3D11Q_Layout, \
                                       addr [xsi].pVS, addr [xsi].pLayout, addr [xsi].pPS
  .if FAILED(eax)
    ExitMethod
  .endif

  ;CPU vertices and the dynamic vertex buffer
  imul eax, [xsi].dMaxQuads, 4*sizeof D3D11Q_VERTEX
  mov dSize, eax
  mov [xsi].pVertices, $MemAlloc(dSize, MEM_INIT_ZERO)
  .if xax == NULL
    mov eax, E_OUTOFMEMORY
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, dSize, NULL, \
                                      D3D11_USAGE_DYNAMIC, addr [xsi].pVB
  .if FAILED(eax)
    ExitMethod
  .endif

  ;Indices 0 1 2, 2 1 3 for each quad
  imul eax, [xsi].dMaxQuads, 6*sizeof WORD
  mov dSize, eax
  mov pIndices, $MemAlloc(dSize)
  .if xax == NULL
    mov eax, E_OUTOFMEMORY
    ExitMethod
  .endif
  mov xdi, xax
  xor ecx, ecx
  .while ecx < [xsi].dMaxQuads
    lea eax, [4*ecx]
    mov [xdi + 0], ax
    inc eax
    mov [xdi + 2], ax
    mov [xdi + 8], ax
    inc eax
    mov [xdi + 4], ax
    mov [xdi + 6], ax
    inc eax
    mov [xdi + 10], ax
    add xdi, 6*sizeof WORD
    inc ecx
  .endw
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_INDEX_BUFFER, dSize, pIndices, \
                                      D3D11_USAGE_IMMUTABLE, addr [xsi].pIB
  mov hResult, eax
  MemFree pIndices
  .if SDWORD ptr hResult < 0
    mov eax, hResult
    ExitMethod
  .endif

  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_CONSTANT_BUFFER, sizeof DXMATRIX, NULL, \
                                      D3D11_USAGE_DEFAULT, addr [xsi].pCB
  .if FAILED(eax)
    ExitMethod
  .endif

  ;Blend states
  invoke MemZero, addr BD, sizeof BD
  mov BD.RenderTarget[0].BlendEnable, TRUE
  mov BD.RenderTarget[0].SrcBlend, D3D11_BLEND_ZERO
  mov BD.RenderTarget[0].DestBlend, D3D11_BLEND_INV_SRC_COLOR
  mov BD.RenderTarget[0].BlendOp, D3D11_BLEND_OP_ADD
  mov BD.RenderTarget[0].SrcBlendAlpha, D3D11_BLEND_ZERO
  mov BD.RenderTarget[0].DestBlendAlpha, D3D11_BLEND_ONE
  mov BD.RenderTarget[0].BlendOpAlpha, D3D11_BLEND_OP_ADD
  mov BD.RenderTarget[0].RenderTargetWriteMask, D3D11_COLOR_WRITE_ENABLE_ALL
  ICall pDevice::ID3D11Device.CreateBlendState, addr BD, addr [xsi].pBlend[0]
  .if FAILED(eax)
    ExitMethod
  .endif
  mov BD.RenderTarget[0].SrcBlend, D3D11_BLEND_ONE
  ICall pDevice::ID3D11Device.CreateBlendState, addr BD, addr [xsi].pBlend[sizeof POINTER]
  .if FAILED(eax)
    ExitMethod
  .endif

  ;Depth test without depth writes
  invoke MemZero, addr DSD, sizeof DSD
  mov DSD.DepthEnable, TRUE
  mov DSD.DepthWriteMask, D3D11_DEPTH_WRITE_MASK_ZERO
  mov DSD.DepthFunc, D3D11_COMPARISON_LESS
  mov DSD.StencilReadMask, 0FFh
  mov DSD.StencilWriteMask, 0FFh
  mov DSD.FrontFace.StencilFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilDepthFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilPassOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilFunc, D3D11_COMPARISON_ALWAYS
  invoke MemClone, addr DSD.BackFace, addr DSD.FrontFace, sizeof D3D11_DEPTH_STENCILOP_DESC
  ICall pDevice::ID3D11Device.CreateDepthStencilState, addr DSD, addr [xsi].pDepth
  .if FAILED(eax)
    ExitMethod
  .endif

  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_SOLID
  mov RD.CullMode, D3D11_CULL_NONE
  mov RD.DepthClipEnable, TRUE
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRaster
  .if FAILED(eax)
    ExitMethod
  .endif

  invoke MemZero, addr SmpD, sizeof SmpD
  mov SmpD.Filter, D3D11_FILTER_MIN_MAG_MIP_LINEAR
  mov SmpD.AddressU, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SmpD.AddressV, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SmpD.AddressW, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SmpD.ComparisonFunc, D3D11_COMPARISON_NEVER
  mov SmpD.MaxLOD, 7F7FFFFFh                           ;D3D11_FLOAT32_MAX
  ICall pDevice::ID3D11Device.CreateSamplerState, addr SmpD, addr [xsi].pSampler
MethodEnd

; ==================================================================================================
;    D3D11Smoke implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Smoke.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method D3D11Smoke.Done, uses xsi
  SetObject xsi
  .if [xsi].pParticles != NULL
    MemFree [xsi].pParticles
  .endif
  SAFE_RELEASE_AND_NULLIFY [xsi].pSRV
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Smoke.Init
; Purpose:    Load the texture and allocate the particles.
; Arguments:  Arg1: -> Owner.
;             Arg2: -> Direct3D11.
;             Arg3: -> Texture file name (.bmp).
;             Arg4: Number of particles.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11Smoke.Init, uses xsi, pOwner:POINTER, pD3D:$ObjPtr(Direct3D11), pFileName:PSTRING, \
                                  dCount:DWORD
  SetObject xsi
  ACall xsi.Init, pOwner
  OCall pD3D::Direct3D11.LoadTexture, pFileName
  mov [xsi].pSRV, xax
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  m2m [xsi].dCount, dCount, eax
  imul eax, sizeof D3D11S_PARTICLE
  mov [xsi].pParticles, $MemAlloc(eax, MEM_INIT_ZERO)
  .if xax != NULL
    mov eax, TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Smoke.Render
; Purpose:    Add the particles to a batch.
; Arguments:  Arg1: -> D3D11Quads.
; Return:     Nothing.

Method D3D11Smoke.Render, uses xbx xdi xsi, pQuads:$ObjPtr(D3D11Quads)
  SetObject xsi
  mov xdi, [xsi].pParticles
  xor ebx, ebx
  .while ebx < [xsi].dCount
    OCall pQuads::D3D11Quads.AddBillboard, addr [xdi].D3D11S_PARTICLE.vPosition, \
                    [xsi].r4SizeX, [xsi].r4SizeY, [xdi].D3D11S_PARTICLE.dColor
    add xdi, sizeof D3D11S_PARTICLE
    inc ebx
  .endw
  OCall pQuads::D3D11Quads.Flush, [xsi].pSRV, D3D11Q_DARKEN
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Smoke.Respawn
; Purpose:    Start a particle at the origin with a random velocity.
; Arguments:  Arg1: -> D3D11S_PARTICLE.
; Return:     Nothing.

Method D3D11Smoke.Respawn, uses xbx xsi, pParticle:POINTER
  SetObject xsi
  mov xbx, pParticle
  invoke MemClone, addr [xbx].D3D11S_PARTICLE.vPosition, addr [xsi].vOrigin, sizeof DXVECTOR3
  invoke DX_RandomRange, addr [xsi].dSeed, $CReal4(-0.2), $CReal4(0.2)   ;Units / s
  movss [xbx].D3D11S_PARTICLE.vVelocity.x, xmm0
  invoke DX_RandomRange, addr [xsi].dSeed, $CReal4(0.2), $CReal4(0.4)
  movss [xbx].D3D11S_PARTICLE.vVelocity.y, xmm0
  invoke DX_RandomRange, addr [xsi].dSeed, $CReal4(-0.2), $CReal4(0.2)
  movss [xbx].D3D11S_PARTICLE.vVelocity.z, xmm0
  mov [xbx].D3D11S_PARTICLE.r4Age, 0
  mov [xbx].D3D11S_PARTICLE.dColor, 0FF000000h
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Smoke.Setup
; Purpose:    Start all particles. Each one is advanced by a random time, so that they don't
;             start as a single puff.
; Arguments:  None.
; Return:     Nothing.

Method D3D11Smoke.Setup, uses xbx xdi xsi
  local r4Advance:REAL4

  SetObject xsi
  mov xdi, [xsi].pParticles
  xor ebx, ebx
  .while ebx < [xsi].dCount
    OCall xsi.Respawn, xdi
    ;Time to reach the maximal distance at the slowest speed (0.2 units / s)
    movss xmm0, [xsi].r4MaxDistance
    mulss xmm0, $CReal4(5.0)
    movss r4Advance, xmm0
    invoke DX_RandomRange, addr [xsi].dSeed, $CReal4(0.0), r4Advance
    movss r4Advance, xmm0
    invoke DXM_Vec3Scale, addr [xdi].D3D11S_PARTICLE.vPosition, \
                          addr [xdi].D3D11S_PARTICLE.vVelocity, r4Advance
    invoke DXM_Vec3Add, addr [xdi].D3D11S_PARTICLE.vPosition, \
                        addr [xdi].D3D11S_PARTICLE.vPosition, addr [xsi].vOrigin
    m2m [xdi].D3D11S_PARTICLE.r4Age, r4Advance, eax
    add xdi, sizeof D3D11S_PARTICLE
    inc ebx
  .endw
  OCall xsi.Update, $CReal4(0.0)
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Smoke.Update
; Purpose:    Move the particles. Their gray level grows with the age (fade in) and drops with
;             the distance to the origin (fade out).
; Arguments:  Arg1: Elapsed time in seconds.
; Return:     Nothing.

Method D3D11Smoke.Update, uses xbx xdi xsi, r4Delta:REAL4
  local vStep:DXVECTOR3, r4Dist:REAL4, dGray:DWORD

  SetObject xsi
  mov xdi, [xsi].pParticles
  xor ebx, ebx
  .while ebx < [xsi].dCount
    invoke DXM_Vec3Scale, addr vStep, addr [xdi].D3D11S_PARTICLE.vVelocity, r4Delta
    invoke DXM_Vec3Add, addr [xdi].D3D11S_PARTICLE.vPosition, \
                        addr [xdi].D3D11S_PARTICLE.vPosition, addr vStep
    invoke DXM_Vec3Subtract, addr vStep, addr [xdi].D3D11S_PARTICLE.vPosition, addr [xsi].vOrigin
    invoke DXM_Vec3Length, addr vStep
    movss r4Dist, xmm0
    comiss xmm0, [xsi].r4MaxDistance
    .if !CARRY?
      OCall xsi.Respawn, xdi
    .else
      movss xmm0, [xdi].D3D11S_PARTICLE.r4Age
      addss xmm0, r4Delta
      movss [xdi].D3D11S_PARTICLE.r4Age, xmm0
      mulss xmm0, [xsi].r4RcpTauGen
      minss xmm0, $CReal4(1.0)                          ;Fade in
      movss xmm1, r4Dist
      divss xmm1, [xsi].r4MaxDistance
      movss xmm2, $CReal4(1.0)
      subss xmm2, xmm1                                  ;Fade out
      mulss xmm0, xmm2
      mulss xmm0, $CReal4(256.0)
      cvttss2si eax, xmm0
      mov dGray, eax
      invoke DX_ScaleColor, 0FFFFFFFFh, dGray
      mov [xdi].D3D11S_PARTICLE.dColor, eax
    .endif
    add xdi, sizeof D3D11S_PARTICLE
    inc ebx
  .endw
MethodEnd

; ==================================================================================================
;    D3D11Snowfall implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Snowfall.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method D3D11Snowfall.Done, uses xsi
  SetObject xsi
  .if [xsi].pFlakes != NULL
    MemFree [xsi].pFlakes
  .endif
  SAFE_RELEASE_AND_NULLIFY [xsi].pSRV
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Snowfall.Init
; Purpose:    Load the texture and allocate the flakes.
; Arguments:  Arg1: -> Owner.
;             Arg2: -> Direct3D11.
;             Arg3: -> Texture file name (.bmp).
;             Arg4: Number of flakes.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11Snowfall.Init, uses xsi, pOwner:POINTER, pD3D:$ObjPtr(Direct3D11), \
                                     pFileName:PSTRING, dCount:DWORD
  SetObject xsi
  ACall xsi.Init, pOwner
  OCall pD3D::Direct3D11.LoadTexture, pFileName
  mov [xsi].pSRV, xax
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  m2m [xsi].dCount, dCount, eax
  imul eax, sizeof D3D11F_FLAKE
  mov [xsi].pFlakes, $MemAlloc(eax, MEM_INIT_ZERO)
  .if xax != NULL
    mov eax, TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Snowfall.Render
; Purpose:    Add the flakes to a batch.
; Arguments:  Arg1: -> D3D11Quads.
; Return:     Nothing.

Method D3D11Snowfall.Render, uses xbx xdi xsi, pQuads:$ObjPtr(D3D11Quads)
  SetObject xsi
  mov xdi, [xsi].pFlakes
  xor ebx, ebx
  .while ebx < [xsi].dCount
    OCall pQuads::D3D11Quads.AddBillboard, addr [xdi].D3D11F_FLAKE.vPosition, \
                    [xsi].r4SizeX, [xsi].r4SizeY, 0FFFFFFFFh
    add xdi, sizeof D3D11F_FLAKE
    inc ebx
  .endw
  OCall pQuads::D3D11Quads.Flush, [xsi].pSRV, D3D11Q_LIGHTEN
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Snowfall.Respawn
; Purpose:    Start a flake at a random place with a random velocity.
; Arguments:  Arg1: -> D3D11F_FLAKE.
;             Arg2: TRUE: random height, FALSE: at the top.
; Return:     Nothing.

Method D3D11Snowfall.Respawn, uses xbx xsi, pFlake:POINTER, bRandomHeight:DWORD
  local r4Max:REAL4

  SetObject xsi
  mov xbx, pFlake
  movss xmm0, [xsi].vOrigin.x
  addss xmm0, [xsi].r4Width
  movss r4Max, xmm0
  invoke DX_RandomRange, addr [xsi].dSeed, [xsi].vOrigin.x, r4Max
  movss [xbx].D3D11F_FLAKE.vPosition.x, xmm0
  .if bRandomHeight != FALSE
    invoke DX_RandomRange, addr [xsi].dSeed, [xsi].r4Ground, [xsi].vOrigin.y
    movss [xbx].D3D11F_FLAKE.vPosition.y, xmm0
  .else
    m2m [xbx].D3D11F_FLAKE.vPosition.y, [xsi].vOrigin.y, eax
  .endif
  movss xmm0, [xsi].vOrigin.z
  addss xmm0, [xsi].r4Depth
  movss r4Max, xmm0
  invoke DX_RandomRange, addr [xsi].dSeed, [xsi].vOrigin.z, r4Max
  movss [xbx].D3D11F_FLAKE.vPosition.z, xmm0
  invoke DX_RandomRange, addr [xsi].dSeed, $CReal4(-0.2), $CReal4(0.2)   ;Units / s
  movss [xbx].D3D11F_FLAKE.vVelocity.x, xmm0
  invoke DX_RandomRange, addr [xsi].dSeed, $CReal4(-0.4), $CReal4(-0.2)
  movss [xbx].D3D11F_FLAKE.vVelocity.y, xmm0
  invoke DX_RandomRange, addr [xsi].dSeed, $CReal4(-0.2), $CReal4(0.2)
  movss [xbx].D3D11F_FLAKE.vVelocity.z, xmm0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Snowfall.Setup
; Purpose:    Spread the flakes over the whole height.
; Arguments:  None.
; Return:     Nothing.

Method D3D11Snowfall.Setup, uses xbx xdi xsi
  SetObject xsi
  mov xdi, [xsi].pFlakes
  xor ebx, ebx
  .while ebx < [xsi].dCount
    OCall xsi.Respawn, xdi, TRUE
    add xdi, sizeof D3D11F_FLAKE
    inc ebx
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Snowfall.Update
; Purpose:    Move the flakes; a flake below the ground starts again at the top.
; Arguments:  Arg1: Elapsed time in seconds.
; Return:     Nothing.

Method D3D11Snowfall.Update, uses xbx xdi xsi, r4Delta:REAL4
  local vStep:DXVECTOR3

  SetObject xsi
  mov xdi, [xsi].pFlakes
  xor ebx, ebx
  .while ebx < [xsi].dCount
    invoke DXM_Vec3Scale, addr vStep, addr [xdi].D3D11F_FLAKE.vVelocity, r4Delta
    invoke DXM_Vec3Add, addr [xdi].D3D11F_FLAKE.vPosition, \
                        addr [xdi].D3D11F_FLAKE.vPosition, addr vStep
    movss xmm0, [xdi].D3D11F_FLAKE.vPosition.y
    comiss xmm0, [xsi].r4Ground
    .if CARRY? || ZERO?
      OCall xsi.Respawn, xdi, FALSE
    .endif
    add xdi, sizeof D3D11F_FLAKE
    inc ebx
  .endw
MethodEnd

; ==================================================================================================
;    D3D11LaserBeam implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11LaserBeam.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method D3D11LaserBeam.Done, uses xsi
  SetObject xsi
  SAFE_RELEASE_AND_NULLIFY [xsi].pSRV
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11LaserBeam.Init
; Purpose:    Load the texture.
; Arguments:  Arg1: -> Owner.
;             Arg2: -> Direct3D11.
;             Arg3: -> Texture file name (.bmp).
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11LaserBeam.Init, uses xsi, pOwner:POINTER, pD3D:$ObjPtr(Direct3D11), pFileName:PSTRING
  SetObject xsi
  ACall xsi.Init, pOwner
  OCall pD3D::Direct3D11.LoadTexture, pFileName
  mov [xsi].pSRV, xax
  .if xax != NULL
    mov eax, TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11LaserBeam.Render
; Purpose:    Add the beam to a batch. The quad is perpendicular to the view direction.
; Arguments:  Arg1: -> D3D11Quads.
; Return:     Nothing.

Method D3D11LaserBeam.Render, uses xbx xsi, pQuads:$ObjPtr(D3D11Quads)
  local Quad[4]:D3D11Q_VERTEX, vToEye:DXVECTOR3, vBeam:DXVECTOR3, vSide:DXVECTOR3
  local dFactor:DWORD, dColor0:DWORD, dColor1:DWORD

  SetObject xsi
  .if DWORD ptr [xsi].r4Intensity == 0
    ExitMethod
  .endif
  mov xax, pQuads
  mov xbx, [xax].$Obj(D3D11Quads).pCamera
  ;Side = (target - eye) x (target - origin), scaled to the half width
  invoke DXM_Vec3Subtract, addr vToEye, addr [xsi].vTarget, addr [xbx].$Obj(D3D11Camera).vPosition
  invoke DXM_Vec3Subtract, addr vBeam, addr [xsi].vTarget, addr [xsi].vOrigin
  invoke DXM_Vec3Cross, addr vSide, addr vToEye, addr vBeam
  invoke DXM_Vec3Normalize, addr vSide, addr vSide
  invoke DXM_Vec3Scale, addr vSide, addr vSide, [xsi].r4Size

  invoke DXM_Vec3Subtract, addr Quad[0*sizeof D3D11Q_VERTEX].Pos, addr [xsi].vOrigin, addr vSide
  invoke DXM_Vec3Subtract, addr Quad[1*sizeof D3D11Q_VERTEX].Pos, addr [xsi].vTarget, addr vSide
  invoke DXM_Vec3Add, addr Quad[2*sizeof D3D11Q_VERTEX].Pos, addr [xsi].vOrigin, addr vSide
  invoke DXM_Vec3Add, addr Quad[3*sizeof D3D11Q_VERTEX].Pos, addr [xsi].vTarget, addr vSide

  movss xmm0, [xsi].r4Intensity
  mulss xmm0, $CReal4(256.0)
  cvttss2si eax, xmm0
  mov dFactor, eax
  invoke DX_ScaleColor, [xsi].dOriginColor, dFactor
  mov dColor0, eax
  invoke DX_ScaleColor, [xsi].dTargetColor, dFactor
  mov dColor1, eax
  mov eax, dColor0
  mov ecx, dColor1
  mov Quad[0*sizeof D3D11Q_VERTEX].dColor, eax
  mov Quad[1*sizeof D3D11Q_VERTEX].dColor, ecx
  mov Quad[2*sizeof D3D11Q_VERTEX].dColor, eax
  mov Quad[3*sizeof D3D11Q_VERTEX].dColor, ecx
  xor eax, eax
  mov ecx, 3F800000h                                    ;1.0
  mov Quad[0*sizeof D3D11Q_VERTEX].r4U, eax
  mov Quad[0*sizeof D3D11Q_VERTEX].r4V, eax
  mov Quad[1*sizeof D3D11Q_VERTEX].r4U, ecx
  mov Quad[1*sizeof D3D11Q_VERTEX].r4V, eax
  mov Quad[2*sizeof D3D11Q_VERTEX].r4U, eax
  mov Quad[2*sizeof D3D11Q_VERTEX].r4V, ecx
  mov Quad[3*sizeof D3D11Q_VERTEX].r4U, ecx
  mov Quad[3*sizeof D3D11Q_VERTEX].r4V, ecx
  OCall pQuads::D3D11Quads.AddQuad, addr Quad
  OCall pQuads::D3D11Quads.Flush, [xsi].pSRV, D3D11Q_LIGHTEN
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11LaserBeam.Update
; Purpose:    Switch the beam smoothly on or off.
; Arguments:  Arg1: Elapsed time in seconds.
;             Arg2: TRUE = on, FALSE = off.
; Return:     Nothing.

Method D3D11LaserBeam.Update, uses xsi, r4Delta:REAL4, bActive:DWORD
  SetObject xsi
  movss xmm0, r4Delta
  mulss xmm0, [xsi].r4Tau
  movss xmm1, [xsi].r4Intensity
  .if bActive != FALSE
    addss xmm1, xmm0
    minss xmm1, $CReal4(1.0)
  .else
    subss xmm1, xmm0
    xorps xmm0, xmm0
    maxss xmm1, xmm0
  .endif
  movss [xsi].r4Intensity, xmm1
MethodEnd
