; ==================================================================================================
; Title:      D3D11SkyBox.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Direct3D 11 sky box of the DirectX demos.
; Notes:      Version C.1.0, December 2026
;               - Successor of D3D_SkyBox. A unit cube around the camera with one texture per
;                 face, drawn first without depth test and depth writes.
;               - The faces and texture coordinates are those of D3D_SkyBox. Seen from the
;                 inside, the triangles are clockwise, so the default culling keeps them.
;               - Draw it with the rasterizer state of the scene (culling, fill mode).
;               - Requires Direct3D11.inc, DXMath.inc and D3D11Camera.inc.
; ==================================================================================================


D3D11SB_FRONT   equ   0                                 ;Texture order of Init
D3D11SB_BACK    equ   1
D3D11SB_RIGHT   equ   2
D3D11SB_LEFT    equ   3
D3D11SB_UP      equ   4
D3D11SB_DOWN    equ   5

D3D11SB_VERTEX struct
  Pos       DXVECTOR3   <>
  r4U       REAL4       ?
  r4V       REAL4       ?
D3D11SB_VERTEX ends

.const
;Corners and their 3 sets of texture coordinates (from D3D_SkyBox)
D3D11SB_Corners label REAL4
  REAL4 -1.0, +1.0, -1.0,   1.0, 0.0,   0.0, 0.0,   0.0, 0.0   ;0
  REAL4 +1.0, +1.0, -1.0,   0.0, 0.0,   1.0, 0.0,   1.0, 0.0   ;1
  REAL4 +1.0, +1.0, +1.0,   1.0, 0.0,   0.0, 0.0,   1.0, 1.0   ;2
  REAL4 -1.0, +1.0, +1.0,   0.0, 0.0,   1.0, 0.0,   0.0, 1.0   ;3
  REAL4 -1.0, -1.0, -1.0,   1.0, 1.0,   0.0, 1.0,   0.0, 1.0   ;4
  REAL4 +1.0, -1.0, -1.0,   0.0, 1.0,   1.0, 1.0,   1.0, 1.0   ;5
  REAL4 +1.0, -1.0, +1.0,   1.0, 1.0,   0.0, 1.0,   1.0, 0.0   ;6
  REAL4 -1.0, -1.0, +1.0,   0.0, 1.0,   1.0, 1.0,   0.0, 0.0   ;7
D3D11SB_CORNER_SIZE equ 9*sizeof REAL4

;Per face: texture index, texture coordinate set, 6 corner indices
D3D11SB_Faces label BYTE
  BYTE D3D11SB_BACK,  0,   2, 6, 7,   2, 7, 3
  BYTE D3D11SB_FRONT, 0,   0, 4, 5,   1, 0, 5
  BYTE D3D11SB_LEFT,  1,   3, 7, 4,   0, 3, 4
  BYTE D3D11SB_RIGHT, 1,   1, 5, 6,   2, 1, 6
  BYTE D3D11SB_UP,    2,   3, 0, 1,   2, 3, 1
  BYTE D3D11SB_DOWN,  2,   6, 5, 4,   7, 6, 4

D3D11SB_Shader \
  CHRA "cbuffer Frame : register(b0) { float4x4 WorldViewProj; };", 13, 10
  CHRA "Texture2D Tex : register(t0);", 13, 10
  CHRA "SamplerState Smp : register(s0);", 13, 10
  CHRA "struct VS_IN { float3 Pos : POSITION; float2 Tex : TEXCOORD; };", 13, 10
  CHRA "struct PS_IN { float4 Pos : SV_POSITION; float2 Tex : TEXCOORD; };", 13, 10
  CHRA "PS_IN vs_main(VS_IN In) {", 13, 10
  CHRA "  PS_IN Out;", 13, 10
  CHRA "  Out.Pos = mul(float4(In.Pos, 1.0), WorldViewProj);", 13, 10
  CHRA "  Out.Tex = In.Tex; return Out; }", 13, 10
  CHRA "float4 ps_main(PS_IN In) : SV_TARGET { return Tex.Sample(Smp, In.Tex); }", 13, 10
D3D11SB_SHADER_SIZE equ $ - D3D11SB_Shader

D3D11SB_szPosition  CHRA  "POSITION", 0
D3D11SB_szTexCoord  CHRA  "TEXCOORD", 0
D3D11SB_Layout D3D11_INPUT_ELEMENT_DESC \
              {offset D3D11SB_szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11SB_VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11SB_szTexCoord, 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11SB_VERTEX.r4U, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}


; --------------------------------------------------------------------------------------------------
; Object:     D3D11SkyBox
; Purpose:    Textured cube around the camera.

Object D3D11SkyBox,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, $ObjPtr(Direct3D11), POINTER

  VirtualMethod     Render,         $ObjPtr(D3D11Camera)

  DefineVariable    pD3D,           $ObjPtr(Direct3D11),  NULL
  DefineVariable    pVS,            POINTER,    NULL
  DefineVariable    pPS,            POINTER,    NULL
  DefineVariable    pLayout,        POINTER,    NULL
  DefineVariable    pVB,            POINTER,    NULL
  DefineVariable    pCB,            POINTER,    NULL
  DefineVariable    pDepth,         POINTER,    NULL    ;No depth test, no depth writes
  DefineVariable    pSampler,       POINTER,    NULL
  DefineVariable    pSRVs,          POINTER,    6 dup(NULL)   ;D3D11SB_FRONT .. D3D11SB_DOWN
  DefineVariable    bFaceTex,       BYTE,       6 dup(0)      ;Texture index of each face
ObjectEnd


.code
; ==================================================================================================
;    D3D11SkyBox implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkyBox.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method D3D11SkyBox.Done, uses xbx xsi
  SetObject xsi
  xor ebx, ebx
  .while ebx < 6
    SAFE_RELEASE_AND_NULLIFY [xsi].pSRVs[xbx*sizeof(POINTER)]
    inc ebx
  .endw
  SAFE_RELEASE_AND_NULLIFY [xsi].pSampler
  SAFE_RELEASE_AND_NULLIFY [xsi].pDepth
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pLayout
  SAFE_RELEASE_AND_NULLIFY [xsi].pPS
  SAFE_RELEASE_AND_NULLIFY [xsi].pVS
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkyBox.Init
; Purpose:    Create the cube and load the 6 textures.
; Arguments:  Arg1: -> Owner.
;             Arg2: -> Direct3D11.
;             Arg3: -> 6 file names (.bmp): front, back, right, left, up, down.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11SkyBox.Init, uses xbx xdi xsi, pOwner:POINTER, pD3D:$ObjPtr(Direct3D11), \
                                           pFileNames:POINTER
  local pDevice:POINTER, Vertices[36]:D3D11SB_VERTEX, dFace:DWORD, dSet:DWORD
  local DSD:D3D11_DEPTH_STENCIL_DESC, SmpD:D3D11_SAMPLER_DESC, pName:POINTER

  SetObject xsi
  ACall xsi.Init, pOwner
  mov xbx, pD3D
  mov [xsi].pD3D, xbx
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax

  ;Textures
  xor edi, edi
  .while edi < 6
    mov xax, pFileNames
    m2m pName, POINTER ptr [xax + xdi*sizeof(POINTER)], xcx
    OCall xbx::Direct3D11.LoadTexture, pName
    mov [xsi].pSRVs[xdi*sizeof(POINTER)], xax
    .if xax == NULL
      xor eax, eax
      ExitMethod
    .endif
    inc edi
  .endw

  ;36 vertices: 6 faces * 2 triangles
  lea xdi, Vertices
  mov dFace, 0
  .while dFace < 6
    imul eax, dFace, 8
    lea xdx, D3D11SB_Faces
    add xdx, xax                                        ;xdx -> face record
    movzx eax, BYTE ptr [xdx]
    mov ecx, dFace
    mov [xsi].bFaceTex[xcx], al
    movzx eax, BYTE ptr [xdx + 1]
    mov dSet, eax
    add xdx, 2
    mov ecx, 6
    .repeat
      movzx eax, BYTE ptr [xdx]                         ;Corner index
      imul eax, D3D11SB_CORNER_SIZE
      lea xbx, D3D11SB_Corners
      add xbx, xax
      mov eax, [xbx + 0]
      mov [xdi].D3D11SB_VERTEX.Pos.x, eax
      mov eax, [xbx + 4]
      mov [xdi].D3D11SB_VERTEX.Pos.y, eax
      mov eax, [xbx + 8]
      mov [xdi].D3D11SB_VERTEX.Pos.z, eax
      mov eax, dSet
      lea xbx, [xbx + 8*xax + 12]                       ;Texture coordinate set
      mov eax, [xbx]
      mov [xdi].D3D11SB_VERTEX.r4U, eax
      mov eax, [xbx + 4]
      mov [xdi].D3D11SB_VERTEX.r4V, eax
      add xdi, sizeof D3D11SB_VERTEX
      inc xdx
      dec ecx
    .until ZERO?
    inc dFace
  .endw

  mov xbx, [xsi].pD3D
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, 36*sizeof D3D11SB_VERTEX, \
                                      addr Vertices, D3D11_USAGE_IMMUTABLE, addr [xsi].pVB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_CONSTANT_BUFFER, sizeof DXMATRIX, NULL, \
                                      D3D11_USAGE_DEFAULT, addr [xsi].pCB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateShaders, offset D3D11SB_Shader, D3D11SB_SHADER_SIZE, \
                                       offset D3D11SB_Layout, lengthof D3D11SB_Layout, \
                                       addr [xsi].pVS, addr [xsi].pLayout, addr [xsi].pPS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  invoke MemZero, addr DSD, sizeof DSD
  mov DSD.DepthEnable, FALSE
  mov DSD.DepthWriteMask, D3D11_DEPTH_WRITE_MASK_ZERO
  mov DSD.DepthFunc, D3D11_COMPARISON_ALWAYS
  mov DSD.StencilReadMask, 0FFh
  mov DSD.StencilWriteMask, 0FFh
  mov DSD.FrontFace.StencilFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilDepthFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilPassOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilFunc, D3D11_COMPARISON_ALWAYS
  invoke MemClone, addr DSD.BackFace, addr DSD.FrontFace, sizeof D3D11_DEPTH_STENCILOP_DESC
  ICall pDevice::ID3D11Device.CreateDepthStencilState, addr DSD, addr [xsi].pDepth
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  invoke MemZero, addr SmpD, sizeof SmpD
  mov SmpD.Filter, D3D11_FILTER_MIN_MAG_MIP_LINEAR
  mov SmpD.AddressU, D3D11_TEXTURE_ADDRESS_CLAMP        ;No seams at the edges
  mov SmpD.AddressV, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SmpD.AddressW, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SmpD.ComparisonFunc, D3D11_COMPARISON_NEVER
  mov SmpD.MaxLOD, 7F7FFFFFh                           ;D3D11_FLOAT32_MAX
  ICall pDevice::ID3D11Device.CreateSamplerState, addr SmpD, addr [xsi].pSampler
  .if FAILED(eax)
    xor eax, eax
  .else
    mov eax, TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkyBox.Render
; Purpose:    Draw the cube centered at the camera position.
; Arguments:  Arg1: -> D3D11Camera.
; Return:     Nothing.

Method D3D11SkyBox.Render, uses xbx xdi xsi, pCamera:$ObjPtr(D3D11Camera)
  local pContext:POINTER, mWVP:DXMATRIX, dStride:DWORD, dOffset:DWORD, pSRV:POINTER
  local dStart:DWORD

  SetObject xsi
  mov xax, [xsi].pD3D
  m2m pContext, [xax].$Obj(Direct3D11).pContext, xcx

  mov xbx, pCamera
  invoke DXM_MatrixTranslation, addr mWVP, [xbx].$Obj(D3D11Camera).vPosition.x, \
                                [xbx].$Obj(D3D11Camera).vPosition.y, \
                                [xbx].$Obj(D3D11Camera).vPosition.z
  invoke DXM_MatrixMultiply, addr mWVP, addr mWVP, addr [xbx].$Obj(D3D11Camera).mViewProj
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, addr mWVP, 0, 0

  mov dStride, sizeof D3D11SB_VERTEX
  mov dOffset, 0
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pVB, addr dStride, \
                                                          addr dOffset
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetSamplers, 0, 1, addr [xsi].pSampler
  ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, [xsi].pDepth, 0

  xor edi, edi
  .while edi < 6
    movzx eax, [xsi].bFaceTex[xdi]
    mov xax, [xsi].pSRVs[xax*sizeof(POINTER)]
    mov pSRV, xax
    ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 1, addr pSRV
    imul eax, edi, 6
    mov dStart, eax
    ICall pContext::ID3D11DeviceContext.Draw, 6, dStart
    inc edi
  .endw
  ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, NULL, 0
MethodEnd
