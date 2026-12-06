; ==================================================================================================
; Title:      D3D11Vectors.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Direct3D 11 vector arrows of the DirectX demos.
; Notes:      Version C.1.0, December 2026
;               - Successor of D3D_VectorManager / D3D_VectorGroup. A group holds vectors that
;                 share an arrow size and two colors. Each vector is a line from its position to
;                 position + direction, with a hexagonal pyramid as arrow head.
;               - The old manager only held the groups in a collection; the application now owns
;                 the groups directly.
;               - The vectors are copied by AddVector (the original kept pointers). After adding
;                 or changing vectors, call Update to rebuild the vertex buffer.
;               - The arrow heads are computed on the CPU in body space, so a group needs one
;                 draw call for the lines and one for the heads.
;               - Drawn solid, without culling and with depth test, like the original.
;               - Requires Direct3D11.inc and DXMath.inc.
; ==================================================================================================


D3D11V_VECTOR struct
  vPos      DXVECTOR3   <>
  vDir      DXVECTOR3   <>
D3D11V_VECTOR ends

D3D11V_VERTEX struct
  Pos       DXVECTOR3   <>
  dColor    DWORD       ?                               ;D3DCOLOR (ARGB)
D3D11V_VERTEX ends

D3D11V_LINE_VERTICES  equ   2
D3D11V_HEAD_VERTICES  equ   6*3                         ;6 triangles
D3D11V_VERTICES       equ   D3D11V_LINE_VERTICES + D3D11V_HEAD_VERTICES

.const
;Hexagonal pyramid of the arrow head (from D3D_VectorManager): tip at the origin, pointing to +x
D3D11V_Pyramid label REAL4
  REAL4  0.000,  0.000,  0.000
  REAL4 -2.000,  0.500,  0.000
  REAL4 -2.000,  0.250,  0.433
  REAL4 -2.000, -0.250,  0.433
  REAL4 -2.000, -0.500,  0.000
  REAL4 -2.000, -0.250, -0.433
  REAL4 -2.000,  0.250, -0.433
  REAL4 -2.000,  0.500,  0.000

D3D11V_Shader \
  CHRA "cbuffer Frame : register(b0) { float4x4 WorldViewProj; };", 13, 10
  CHRA "struct VS_IN { float3 Pos : POSITION; float4 Col : COLOR; };", 13, 10
  CHRA "struct PS_IN { float4 Pos : SV_POSITION; float4 Col : COLOR; };", 13, 10
  CHRA "PS_IN vs_main(VS_IN In) {", 13, 10
  CHRA "  PS_IN Out;", 13, 10
  CHRA "  Out.Pos = mul(float4(In.Pos, 1.0), WorldViewProj);", 13, 10
  CHRA "  Out.Col = In.Col.bgra; return Out; }", 13, 10    ;D3DCOLOR bytes are B, G, R, A
  CHRA "float4 ps_main(PS_IN In) : SV_TARGET { return In.Col; }", 13, 10
D3D11V_SHADER_SIZE equ $ - D3D11V_Shader

D3D11V_szPosition   CHRA  "POSITION", 0
D3D11V_szColor      CHRA  "COLOR", 0
D3D11V_Layout D3D11_INPUT_ELEMENT_DESC \
              {offset D3D11V_szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11V_VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11V_szColor, 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, D3D11V_VERTEX.dColor, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11V_PutVertex
; Purpose:    Store a vertex and advance the write pointer.
; Arguments:  Arg1: -> Write pointer (-> D3D11V_VERTEX).
;             Arg2: -> Position.
;             Arg3: Color.
; Return:     Nothing.

D3D11V_PutVertex proc ppVertex:POINTER, pPos:POINTER, dColor:DWORD
  mov xcx, ppVertex
  mov xax, POINTER ptr [xcx]
  add POINTER ptr [xcx], sizeof D3D11V_VERTEX
  mov xcx, pPos
  mov edx, [xcx].DXVECTOR3.x
  mov [xax].D3D11V_VERTEX.Pos.x, edx
  mov edx, [xcx].DXVECTOR3.y
  mov [xax].D3D11V_VERTEX.Pos.y, edx
  mov edx, [xcx].DXVECTOR3.z
  mov [xax].D3D11V_VERTEX.Pos.z, edx
  mov edx, dColor
  mov [xax].D3D11V_VERTEX.dColor, edx
  ret
D3D11V_PutVertex endp


; --------------------------------------------------------------------------------------------------
; Object:     D3D11VectorGroup
; Purpose:    Vectors drawn as arrows.

Object D3D11VectorGroup,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, $ObjPtr(Direct3D11), DWORD, REAL4, DWORD, DWORD

  VirtualMethod     AddVector,      POINTER, POINTER
  VirtualMethod     Render,         POINTER, POINTER
  VirtualMethod     Update

  DefineVariable    pD3D,           $ObjPtr(Direct3D11),  NULL
  DefineVariable    pVS,            POINTER,    NULL
  DefineVariable    pPS,            POINTER,    NULL
  DefineVariable    pLayout,        POINTER,    NULL
  DefineVariable    pVB,            POINTER,    NULL
  DefineVariable    pCB,            POINTER,    NULL
  DefineVariable    pRaster,        POINTER,    NULL    ;Solid, no culling
  DefineVariable    pVectors,       POINTER,    NULL    ;-> D3D11V_VECTOR array
  DefineVariable    dCount,         DWORD,      0
  DefineVariable    dMaxCount,      DWORD,      0
  DefineVariable    dDrawCount,     DWORD,      0       ;Vectors in the vertex buffer
  DefineVariable    r4ArrowSize,    REAL4,      1.0
  DefineVariable    dColor1,        DWORD,      0FFFFFFFFh    ;Line and arrow tip
  DefineVariable    dColor2,        DWORD,      0FF7F7F7Fh    ;Arrow base
ObjectEnd


; ==================================================================================================
;    D3D11VectorGroup implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11VectorGroup.AddVector
; Purpose:    Add a vector to the group. Call Update afterwards.
; Arguments:  Arg1: -> Position (DXVECTOR3).
;             Arg2: -> Direction (DXVECTOR3), must not be zero.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11VectorGroup.AddVector, uses xdi xsi, pPos:POINTER, pDir:POINTER
  SetObject xsi
  xor eax, eax
  mov ecx, [xsi].dCount
  .if (ecx < [xsi].dMaxCount) && (pPos != NULL) && (pDir != NULL)
    mov xdx, pDir
    mov eax, [xdx].DXVECTOR3.x
    or eax, [xdx].DXVECTOR3.y
    or eax, [xdx].DXVECTOR3.z
    and eax, 7FFFFFFFh                                  ;Ignore -0.0
    .if !ZERO?
      imul edi, ecx, sizeof D3D11V_VECTOR
      add xdi, [xsi].pVectors
      invoke MemClone, addr [xdi].D3D11V_VECTOR.vPos, pPos, sizeof DXVECTOR3
      invoke MemClone, addr [xdi].D3D11V_VECTOR.vDir, pDir, sizeof DXVECTOR3
      inc [xsi].dCount
      mov eax, TRUE
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11VectorGroup.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method D3D11VectorGroup.Done, uses xsi
  SetObject xsi
  .if [xsi].pVectors != NULL
    MemFree [xsi].pVectors
    mov [xsi].pVectors, NULL
  .endif
  SAFE_RELEASE_AND_NULLIFY [xsi].pRaster
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pLayout
  SAFE_RELEASE_AND_NULLIFY [xsi].pPS
  SAFE_RELEASE_AND_NULLIFY [xsi].pVS
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11VectorGroup.Init
; Purpose:    Create the shaders and the states.
; Arguments:  Arg1: -> Owner.
;             Arg2: -> Direct3D11.
;             Arg3: Maximum number of vectors.
;             Arg4: Arrow size.
;             Arg5: Color of the lines and the arrow tips (ARGB).
;             Arg6: Color of the arrow bases (ARGB) or 0 for the half of Arg5.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11VectorGroup.Init, uses xbx xsi, pOwner:POINTER, pD3D:$ObjPtr(Direct3D11), \
                                            dMaxCount:DWORD, r4ArrowSize:REAL4, \
                                            dColor1:DWORD, dColor2:DWORD
  local pDevice:POINTER, RD:D3D11_RASTERIZER_DESC, dSize:DWORD

  SetObject xsi
  ACall xsi.Init, pOwner
  mov xbx, pD3D
  mov [xsi].pD3D, xbx
  m2m pDevice, [xbx].$Obj(Direct3D11).pDevice, xax
  m2m [xsi].r4ArrowSize, r4ArrowSize, eax
  mov eax, dColor1
  or eax, 0FF000000h                                    ;Opaque
  mov [xsi].dColor1, eax
  mov ecx, dColor2
  .if ecx == 0
    mov ecx, eax
    shr ecx, 1
    and ecx, 007F7F7Fh
  .endif
  or ecx, 0FF000000h
  mov [xsi].dColor2, ecx

  m2m [xsi].dMaxCount, dMaxCount, eax
  imul eax, sizeof D3D11V_VECTOR
  mov dSize, eax
  mov [xsi].pVectors, $MemAlloc(dSize, MEM_INIT_ZERO)
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif

  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_CONSTANT_BUFFER, sizeof DXMATRIX, NULL, \
                                      D3D11_USAGE_DEFAULT, addr [xsi].pCB
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateShaders, offset D3D11V_Shader, D3D11V_SHADER_SIZE, \
                                       offset D3D11V_Layout, lengthof D3D11V_Layout, \
                                       addr [xsi].pVS, addr [xsi].pLayout, addr [xsi].pPS
  .if FAILED(eax)
    xor eax, eax
    ExitMethod
  .endif

  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_SOLID
  mov RD.CullMode, D3D11_CULL_NONE
  mov RD.DepthClipEnable, TRUE
  .if [xbx].$Obj(Direct3D11).Setup.dSampleCount > 1
    mov RD.MultisampleEnable, TRUE
  .endif
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRaster
  .if FAILED(eax)
    xor eax, eax
  .else
    mov eax, TRUE
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11VectorGroup.Render
; Purpose:    Draw the vectors.
; Arguments:  Arg1: -> World matrix (body to world) or NULL if the vectors are in world space.
;             Arg2: -> View * projection matrix.
; Return:     Nothing.

Method D3D11VectorGroup.Render, uses xsi, pWorld:POINTER, pViewProj:POINTER
  local pContext:POINTER, mWVP:DXMATRIX, dStride:DWORD, dOffset:DWORD
  local dLineVertices:DWORD, dHeadVertices:DWORD

  SetObject xsi
  .if ([xsi].pVB == NULL) || ([xsi].dDrawCount == 0)
    ExitMethod
  .endif
  mov xax, [xsi].pD3D
  m2m pContext, [xax].$Obj(Direct3D11).pContext, xcx

  .if pWorld != NULL
    invoke DXM_MatrixMultiply, addr mWVP, pWorld, pViewProj
  .else
    invoke MemClone, addr mWVP, pViewProj, sizeof DXMATRIX
  .endif
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, addr mWVP, 0, 0

  mov eax, [xsi].dDrawCount
  imul ecx, eax, D3D11V_LINE_VERTICES
  mov dLineVertices, ecx
  imul eax, D3D11V_HEAD_VERTICES
  mov dHeadVertices, eax

  mov dStride, sizeof D3D11V_VERTEX
  mov dOffset, 0
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pVB, addr dStride, \
                                                          addr dOffset
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRaster

  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_LINELIST
  ICall pContext::ID3D11DeviceContext.Draw, dLineVertices, 0
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, \
                                      D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.Draw, dHeadVertices, dLineVertices

  ICall pContext::ID3D11DeviceContext.RSSetState, NULL
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11VectorGroup.Update
; Purpose:    Build the vertex buffer from the vectors.
; Arguments:  None.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11VectorGroup.Update, uses xbx xdi xsi
  local pVertices:POINTER, pLine:POINTER, pHead:POINTER, dSize:DWORD, dIndex:DWORD
  local vEnd:DXVECTOR3, vHelp:DXVECTOR3, mArrow:DXMATRIX, Points[8]:DXVECTOR3

  SetObject xsi
  SAFE_RELEASE_AND_NULLIFY [xsi].pVB
  mov [xsi].dDrawCount, 0
  mov eax, TRUE
  .if [xsi].dCount == 0
    ExitMethod
  .endif

  imul eax, [xsi].dCount, D3D11V_VERTICES*sizeof D3D11V_VERTEX
  mov dSize, eax
  mov pVertices, $MemAlloc(dSize)
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov pLine, xax                                        ;All lines first, then all heads
  imul ecx, [xsi].dCount, D3D11V_LINE_VERTICES*sizeof D3D11V_VERTEX
  add xax, xcx
  mov pHead, xax

  mov xbx, [xsi].pVectors
  mov dIndex, 0
  .while TRUE
    mov eax, dIndex
    .break .if eax >= [xsi].dCount
    invoke DXM_Vec3Add, addr vEnd, addr [xbx].D3D11V_VECTOR.vPos, addr [xbx].D3D11V_VECTOR.vDir
    invoke D3D11V_PutVertex, addr pLine, addr [xbx].D3D11V_VECTOR.vPos, [xsi].dColor1
    invoke D3D11V_PutVertex, addr pLine, addr vEnd, [xsi].dColor1

    ;Arrow head frame: x = direction, y and z perpendicular to it, all scaled; origin = end
    invoke DXM_Vec3Normalize, addr mArrow._11, addr [xbx].D3D11V_VECTOR.vDir
    xor eax, eax
    mov vHelp.x, eax
    mov vHelp.y, eax
    mov vHelp.z, eax
    mov eax, mArrow._12
    and eax, 7FFFFFFFh
    .if eax < 3F666666h                                 ;|y| < 0.9
      mov vHelp.y, 3F800000h                            ;Up = (0, 1, 0)
    .else
      mov vHelp.x, 3F800000h                            ;(1, 0, 0)
    .endif
    invoke DXM_Vec3Cross, addr vEnd, addr vHelp, addr mArrow._11  ;vEnd as temporary
    invoke DXM_Vec3Normalize, addr mArrow._21, addr vEnd
    invoke DXM_Vec3Cross, addr mArrow._31, addr mArrow._11, addr mArrow._21
    invoke DXM_Vec3Scale, addr mArrow._11, addr mArrow._11, [xsi].r4ArrowSize
    invoke DXM_Vec3Scale, addr mArrow._21, addr mArrow._21, [xsi].r4ArrowSize
    invoke DXM_Vec3Scale, addr mArrow._31, addr mArrow._31, [xsi].r4ArrowSize
    invoke DXM_Vec3Add, addr mArrow._41, addr [xbx].D3D11V_VECTOR.vPos, \
                        addr [xbx].D3D11V_VECTOR.vDir
    xor eax, eax
    mov mArrow._14, eax
    mov mArrow._24, eax
    mov mArrow._34, eax
    mov mArrow._44, 3F800000h                           ;1.0

    ;Pyramid corners
    xor edi, edi
    .while edi < 8
      imul eax, edi, sizeof DXVECTOR3
      lea xcx, Points
      add xcx, xax
      lea xdx, D3D11V_Pyramid
      add xdx, xax
      invoke DXM_Vec3TransformCoord, xcx, xdx, addr mArrow
      inc edi
    .endw

    ;6 triangles: tip, corner i, corner i + 1
    mov edi, 1
    .while edi < 7
      invoke D3D11V_PutVertex, addr pHead, addr Points, [xsi].dColor1
      imul eax, edi, sizeof DXVECTOR3
      lea xdx, Points
      add xdx, xax
      invoke D3D11V_PutVertex, addr pHead, xdx, [xsi].dColor2
      lea eax, [edi + 1]
      imul eax, sizeof DXVECTOR3
      lea xdx, Points
      add xdx, xax
      invoke D3D11V_PutVertex, addr pHead, xdx, [xsi].dColor2
      inc edi
    .endw

    add xbx, sizeof D3D11V_VECTOR
    inc dIndex
  .endw

  mov xbx, [xsi].pD3D
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, dSize, pVertices, \
                                      D3D11_USAGE_IMMUTABLE, addr [xsi].pVB
  mov edi, eax
  MemFree pVertices
  .if SDWORD ptr edi < 0
    xor eax, eax
  .else
    m2m [xsi].dDrawCount, [xsi].dCount, eax
    mov eax, TRUE
  .endif
MethodEnd
