; ==================================================================================================
; Title:      D3D11SkinMesh.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Direct3D 11 animated (skinned) mesh of the DirectX demos.
; Notes:      Version C.1.0, December 2026
;               - Successor of D3D_SkinMesh, which used D3DXLoadMeshHierarchyFromX, ID3DXSkinInfo
;                 and ID3DXAnimationController. The mesh is read from a text .x file (XFile.inc).
;               - The frame hierarchy is kept in a flat array; a parent precedes its children.
;                 Frame 0 is the root of the file.
;               - Bones: each SkinWeights object of a mesh is a bone (frame + offset matrix). A mesh
;                 without SkinWeights gets a bone for its own frame, so all meshes are drawn the
;                 same way. A vertex keeps the 4 strongest influences. The skinning is done by the
;                 vertex shader with a palette of up to D3D11S_MAX_BONES matrices.
;               - Animation: each AnimationSet has a track like the D3DX animation controller had:
;                 weight, speed, position (seconds), enable flag and priority. Rotation, scaling,
;                 translation and matrix keys are read; matrix keys are split into the other three.
;                 The time unit of the keys is AnimTicksPerSecond (4800 when it is missing).
;               - Blending: the tracks of each priority group are mixed by their weights. The mix
;                 of the low priority group replaces the bind pose by the sum of its weights (max.
;                 1), then the high priority group replaces the result the same way. SetAnimation
;                 crossfades from the current track to another one (D3DX: KeyTrackWeight).
;               - The rotation keys of .x files are conjugated quaternions (like D3DX reads them).
;               - Requires D3D11Mesh.inc, which provides materials, textures and the face parser.
; ==================================================================================================


D3D11S_MAX_BONES      equ   128                         ;Must match the shader
D3D11S_TICKS          equ   4800                        ;Default AnimTicksPerSecond
D3D11S_PRIORITY_LOW   equ   0
D3D11S_PRIORITY_HIGH  equ   1

D3D11S_VERTEX struct
  Pos       DXVECTOR3   <>
  Normal    DXVECTOR3   <>
  r4U       REAL4       ?
  r4V       REAL4       ?
  bBones    BYTE        4 dup(?)                        ;Palette indices
  r4Weights REAL4       4 dup(?)
D3D11S_VERTEX ends

D3D11S_INFL struct                                      ;Influences of a mesh position
  bBones    BYTE        4 dup(?)
  r4Weights REAL4       4 dup(?)
D3D11S_INFL ends

D3D11S_SRT struct                                       ;Scaling, rotation, translation
  vS        DXVECTOR4   <>
  vQ        DXQUATERNION  <>
  vT        DXVECTOR4   <>
D3D11S_SRT ends

D3D11S_ACCUM struct                                     ;Weighted sum of the poses of a group
  SRT       D3D11S_SRT  <>
  r4W       REAL4       ?
  dPad      DWORD       3 dup(?)
D3D11S_ACCUM ends

D3D11S_FRAME struct
  mBind     DXMATRIX    <>                              ;FrameTransformMatrix
  mLocal    DXMATRIX    <>                              ;Animated local matrix
  mCombined DXMATRIX    <>                              ;Model space matrix
  Bind      D3D11S_SRT  <>                              ;mBind split into its parts
  pName     POINTER     ?                               ;-> ANSI name or NULL
  pXNode    POINTER     ?                               ;-> XNODE while loading
  dParent   DWORD       ?                               ;Parent frame or -1
D3D11S_FRAME ends

D3D11S_BONE struct
  mOffset   DXMATRIX    <>                              ;Mesh space to bone space
  dFrame    DWORD       ?
D3D11S_BONE ends

D3D11S_KEY struct
  r4Time    REAL4       ?                               ;Ticks
  v         DXVECTOR4   <>
D3D11S_KEY ends

D3D11S_ANIM struct                                      ;Keys of one frame
  dFrame    DWORD       ?
  dRot      DWORD       ?
  dScl      DWORD       ?
  dPos      DWORD       ?
  pRot      POINTER     ?                               ;-> D3D11S_KEY arrays
  pScl      POINTER     ?
  pPos      POINTER     ?
D3D11S_ANIM ends

D3D11S_ANIMSET struct
  pName     POINTER     ?                               ;-> ANSI name or NULL
  pAnims    POINTER     ?                               ;-> D3D11S_ANIM array
  dAnims    DWORD       ?
  r4Period  REAL4       ?                               ;Ticks
D3D11S_ANIMSET ends

D3D11S_TRACK struct
  r8Position  REAL8     ?                               ;Seconds
  r8RampStart REAL8     ?                               ;Animation time when the weight ramp starts
  dPriority   DWORD     ?                               ;D3D11S_PRIORITY_xxx
  bEnable     DWORD     ?
  r4Weight    REAL4     ?
  r4Speed     REAL4     ?
  bRamp       DWORD     ?                               ;TRUE while the weight changes
  bDisable    DWORD     ?                               ;Disable the track at the end of the ramp
  r4RampFrom  REAL4     ?
  r4RampTo    REAL4     ?
  r4RampLen   REAL4     ?                               ;Seconds
  dPad        DWORD     ?
D3D11S_TRACK ends

.const
D3D11S_Shader \
  CHRA "cbuffer Mesh : register(b0) {", 13, 10
  CHRA "  float4x4 WorldViewProj; float4x4 World;", 13, 10
  CHRA "  float4 LightDir; float4 Diffuse; float4 Ambient; uint4 Flags; };", 13, 10
  CHRA "cbuffer Bones : register(b1) { float4x4 Bones[128]; };", 13, 10
  CHRA "Texture2D Tex : register(t0);", 13, 10
  CHRA "SamplerState Smp : register(s0);", 13, 10
  CHRA "struct VS_IN { float3 Pos : POSITION; float3 Nrm : NORMAL; float2 Tex : TEXCOORD;", 13, 10
  CHRA "               uint4 Idx : BLENDINDICES; float4 Wgt : BLENDWEIGHT; };", 13, 10
  CHRA "struct PS_IN { float4 Pos : SV_POSITION; float3 Nrm : NORMAL; float2 Tex : TEXCOORD; };", 13, 10
  CHRA "PS_IN vs_main(VS_IN In) {", 13, 10
  CHRA "  PS_IN Out;", 13, 10
  CHRA "  float4x4 M = Bones[In.Idx.x] * In.Wgt.x + Bones[In.Idx.y] * In.Wgt.y +", 13, 10
  CHRA "               Bones[In.Idx.z] * In.Wgt.z + Bones[In.Idx.w] * In.Wgt.w;", 13, 10
  CHRA "  float4 P = mul(float4(In.Pos, 1.0), M);", 13, 10
  CHRA "  float3 N = mul(In.Nrm, (float3x3)M);", 13, 10
  CHRA "  Out.Pos = mul(P, WorldViewProj);", 13, 10
  CHRA "  Out.Nrm = mul(N, (float3x3)World);", 13, 10
  CHRA "  Out.Tex = In.Tex; return Out; }", 13, 10
  CHRA "float4 ps_main(PS_IN In) : SV_TARGET {", 13, 10
  CHRA "  float4 Col = Tex.Sample(Smp, In.Tex);", 13, 10
  CHRA "  if (Flags.y) Col *= Diffuse;", 13, 10
  CHRA "  if (Flags.x) Col.rgb *= saturate(Ambient.rgb + ", 13, 10
  CHRA "                         saturate(dot(normalize(In.Nrm), -LightDir.xyz)));", 13, 10
  CHRA "  return Col; }", 13, 10
D3D11S_SHADER_SIZE equ $ - D3D11S_Shader

D3D11S_szBlendIndices CHRA  "BLENDINDICES", 0
D3D11S_szBlendWeight  CHRA  "BLENDWEIGHT", 0
D3D11S_Layout D3D11_INPUT_ELEMENT_DESC \
              {offset D3D11M_szPosition, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11S_VERTEX.Pos, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11M_szNormal, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11S_VERTEX.Normal, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11M_szTexCoord, 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11S_VERTEX.r4U, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11S_szBlendIndices, 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, \
               D3D11S_VERTEX.bBones, D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11S_szBlendWeight, 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, \
               D3D11S_VERTEX.r4Weights, D3D11_INPUT_PER_VERTEX_DATA, 0}


; --------------------------------------------------------------------------------------------------
; Object:     D3D11SkinMesh
; Purpose:    Animated mesh with a frame hierarchy, loaded from a text .x file.

Object D3D11SkinMesh,, D3D11Mesh
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, $ObjPtr(Direct3D11)
  RedefineMethod    AddVertex,      POINTER, DWORD, DWORD
  RedefineMethod    BeginMesh,      $ObjPtr(XFile), POINTER
  RedefineMethod    EndMesh,        POINTER
  RedefineMethod    Load,           PSTRING
  RedefineMethod    Render,         PDXMATRIX, PDXMATRIX

  VirtualMethod     AddAnimSet,     $ObjPtr(XFile), PXNODE
  VirtualMethod     AddBone,        DWORD, PDXMATRIX
  VirtualMethod     AddFrames,      PXNODE, DWORD
  VirtualMethod     ComputeBounds
  VirtualMethod     FindFrame,      POINTER
  VirtualMethod     GetFrameMatrix, POINTER
  VirtualMethod     NewFrame,       PXNODE, DWORD
  VirtualMethod     SetAnimation,   DWORD, REAL4
  VirtualMethod     Update,         REAL4
  VirtualMethod     UpdateMatrices

  DefineVariable    pCBBones,       POINTER,    NULL    ;ID3D11Buffer (palette)
  DefineVariable    pPalette,       POINTER,    NULL    ;-> DXMATRIX[D3D11S_MAX_BONES]
  DefineVariable    pBones,         POINTER,    NULL    ;-> D3D11S_BONE[D3D11S_MAX_BONES]
  DefineVariable    dBoneCount,     DWORD,      0
  DefineVariable    pFrames,        POINTER,    NULL    ;-> D3D11S_FRAME array
  DefineVariable    dFrameCount,    DWORD,      0
  DefineVariable    dFrameCap,      DWORD,      0
  DefineVariable    pSets,          POINTER,    NULL    ;-> D3D11S_ANIMSET array
  DefineVariable    dSetCount,      DWORD,      0
  DefineVariable    dSetCap,        DWORD,      0
  DefineVariable    pTracks,        POINTER,    NULL    ;-> D3D11S_TRACK array, one per set
  DefineVariable    pAccum,         POINTER,    NULL    ;-> D3D11S_ACCUM array, 2 per frame
  DefineVariable    dCurrent,       DWORD,      0       ;Track of the current animation
  DefineVariable    r8Time,         REAL8,      0.0     ;Animation time in seconds
  DefineVariable    r4TicksPerSec,  REAL4,      4800.0
  DefineVariable    dMeshFrame,     DWORD,      0       ;Frame of the mesh being loaded
  DefineVariable    dMeshBone,      DWORD,      -1      ;Bone of that frame or -1
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11S_SampleKeys
; Purpose:    Interpolate a key list at a time.
; Arguments:  Arg1: -> D3D11S_KEY array (ascending times).
;             Arg2: Number of keys.
;             Arg3: Time in ticks.
;             Arg4: -> DXVECTOR4 that receives the value.
;             Arg5: TRUE for quaternions (shortest path, normalized).
; Return:     eax = TRUE if a value was written, FALSE if there are no keys.

D3D11S_SampleKeys proc uses xbx pKeys:POINTER, dCount:DWORD, r4Time:REAL4, pOut:POINTER, \
                       bQuat:DWORD
  local dLo:DWORD, dHi:DWORD

  mov ecx, dCount
  .if ecx == 0
    xor eax, eax
    ret
  .endif
  mov xbx, pKeys
  movss xmm0, r4Time
  xor eax, eax
  cmp ecx, 1
  je @@Copy
  comiss xmm0, [xbx].D3D11S_KEY.r4Time
  jbe @@Copy                                            ;Before the first key
  dec ecx
  imul eax, ecx, sizeof D3D11S_KEY
  comiss xmm0, [xbx + xax].D3D11S_KEY.r4Time
  jae @@Copy                                            ;After the last key

  ;Binary search of the key pair
  mov dLo, 0
  mov dHi, ecx
  .while TRUE
    mov eax, dHi
    sub eax, dLo
    .break .if eax <= 1
    mov eax, dHi
    add eax, dLo
    shr eax, 1
    mov ecx, eax
    imul edx, ecx, sizeof D3D11S_KEY
    comiss xmm0, [xbx + xdx].D3D11S_KEY.r4Time
    .if CARRY?
      mov dHi, ecx
    .else
      mov dLo, ecx
    .endif
  .endw

  imul eax, dLo, sizeof D3D11S_KEY
  lea xcx, [xbx + xax]
  lea xdx, [xcx + sizeof D3D11S_KEY]
  movss xmm1, [xdx].D3D11S_KEY.r4Time
  subss xmm1, [xcx].D3D11S_KEY.r4Time
  subss xmm0, [xcx].D3D11S_KEY.r4Time
  xorps xmm2, xmm2
  comiss xmm1, xmm2
  jbe @F
  divss xmm0, xmm1
  jmp @@Lerp
@@:
  xorps xmm0, xmm0
@@Lerp:
  shufps xmm0, xmm0, 0
  movups xmm1, [xcx].D3D11S_KEY.v
  movups xmm2, [xdx].D3D11S_KEY.v
  .if bQuat != FALSE
    movaps xmm3, xmm1
    mulps xmm3, xmm2
    movaps xmm4, xmm3
    shufps xmm4, xmm4, 04Eh
    addps xmm3, xmm4
    movaps xmm4, xmm3
    shufps xmm4, xmm4, 0B1h
    addps xmm3, xmm4
    xorps xmm4, xmm4
    comiss xmm3, xmm4
    .if CARRY?                                          ;Shortest path
      subps xmm4, xmm2
      movaps xmm2, xmm4
    .endif
  .endif
  subps xmm2, xmm1
  mulps xmm2, xmm0
  addps xmm1, xmm2
  mov xax, pOut
  movups [xax], xmm1
  .if bQuat != FALSE
    invoke DXM_QuaternionNormalize, pOut, pOut
  .endif
  mov eax, TRUE
  ret

@@Copy:                                                 ;xax = Offset of the key
  movups xmm1, [xbx + xax].D3D11S_KEY.v
  mov xax, pOut
  movups [xax], xmm1
  mov eax, TRUE
  ret
D3D11S_SampleKeys endp

; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11S_AppendKey
; Purpose:    Store a key at the end of a key list.
; Arguments:  Arg1: -> D3D11S_KEY array (large enough).
;             Arg2: -> Key count, incremented.
;             Arg3: Time in ticks.
;             Arg4: -> DXVECTOR4 value.
; Return:     Nothing.

D3D11S_AppendKey proc pKeys:POINTER, pCount:POINTER, r4Time:REAL4, pValue:POINTER
  mov xdx, pCount
  imul eax, DWORD ptr [xdx], sizeof D3D11S_KEY
  inc DWORD ptr [xdx]
  add xax, pKeys
  movss xmm0, r4Time
  movss [xax].D3D11S_KEY.r4Time, xmm0
  mov xcx, pValue
  movups xmm0, [xcx]
  movups [xax].D3D11S_KEY.v, xmm0
  ret
D3D11S_AppendKey endp

; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11S_AddInfluence
; Purpose:    Add a bone influence to a position, keeping the 4 strongest ones.
; Arguments:  Arg1: -> D3D11S_INFL.
;             Arg2: Bone index.
;             Arg3: Weight.
; Return:     Nothing.

D3D11S_AddInfluence proc pInfl:POINTER, dBone:DWORD, r4Weight:REAL4
  mov xax, pInfl
  xor ecx, ecx                                          ;Slot with the smallest weight
  movss xmm0, [xax].D3D11S_INFL.r4Weights[0]
  mov edx, 1
  .while edx < 4
    movss xmm1, [xax + 4*xdx].D3D11S_INFL.r4Weights
    comiss xmm1, xmm0
    .if CARRY?
      movss xmm0, xmm1
      mov ecx, edx
    .endif
    inc edx
  .endw
  movss xmm1, r4Weight
  comiss xmm1, xmm0
  jbe @F
  movss [xax + 4*xcx].D3D11S_INFL.r4Weights, xmm1
  mov edx, dBone
  mov [xax + xcx].D3D11S_INFL.bBones, dl
@@:
  ret
D3D11S_AddInfluence endp

; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11S_AccumAdd
; Purpose:    Add a weighted pose to an accumulator.
; Arguments:  Arg1: -> D3D11S_ACCUM.
;             Arg2: -> D3D11S_SRT.
;             Arg3: Weight.
; Return:     Nothing.

D3D11S_AccumAdd proc pAcc:POINTER, pSRT:POINTER, r4Weight:REAL4
  mov xax, pAcc
  mov xcx, pSRT
  movss xmm0, r4Weight
  shufps xmm0, xmm0, 0
  movups xmm1, [xcx].D3D11S_SRT.vS
  mulps xmm1, xmm0
  movups xmm2, [xax].D3D11S_ACCUM.SRT.vS
  addps xmm2, xmm1
  movups [xax].D3D11S_ACCUM.SRT.vS, xmm2
  movups xmm1, [xcx].D3D11S_SRT.vT
  mulps xmm1, xmm0
  movups xmm2, [xax].D3D11S_ACCUM.SRT.vT
  addps xmm2, xmm1
  movups [xax].D3D11S_ACCUM.SRT.vT, xmm2
  movups xmm1, [xcx].D3D11S_SRT.vQ
  movups xmm2, [xax].D3D11S_ACCUM.SRT.vQ
  movaps xmm3, xmm1
  mulps xmm3, xmm2
  movaps xmm4, xmm3
  shufps xmm4, xmm4, 04Eh
  addps xmm3, xmm4
  movaps xmm4, xmm3
  shufps xmm4, xmm4, 0B1h
  addps xmm3, xmm4
  xorps xmm4, xmm4
  comiss xmm3, xmm4
  .if CARRY?                                            ;Same hemisphere as the sum
    subps xmm4, xmm1
    movaps xmm1, xmm4
  .endif
  mulps xmm1, xmm0
  addps xmm2, xmm1
  movups [xax].D3D11S_ACCUM.SRT.vQ, xmm2
  movss xmm1, [xax].D3D11S_ACCUM.r4W
  addss xmm1, r4Weight
  movss [xax].D3D11S_ACCUM.r4W, xmm1
  ret
D3D11S_AccumAdd endp

; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11S_AccumResult
; Purpose:    Weighted mean of an accumulator (the weight sum must be > 0).
; Arguments:  Arg1: -> Output D3D11S_SRT.
;             Arg2: -> D3D11S_ACCUM.
; Return:     Nothing.

D3D11S_AccumResult proc pOut:POINTER, pAcc:POINTER
  mov xax, pOut
  mov xcx, pAcc
  movss xmm0, DXM_ONE
  divss xmm0, [xcx].D3D11S_ACCUM.r4W
  shufps xmm0, xmm0, 0
  movups xmm1, [xcx].D3D11S_ACCUM.SRT.vS
  mulps xmm1, xmm0
  movups [xax].D3D11S_SRT.vS, xmm1
  movups xmm1, [xcx].D3D11S_ACCUM.SRT.vT
  mulps xmm1, xmm0
  movups [xax].D3D11S_SRT.vT, xmm1
  lea xax, [xax].D3D11S_SRT.vQ
  lea xdx, [xcx].D3D11S_ACCUM.SRT.vQ
  invoke DXM_QuaternionNormalize, xax, xdx
  ret
D3D11S_AccumResult endp

; --------------------------------------------------------------------------------------------------
; Procedure:  D3D11S_LerpSRT
; Purpose:    Blend two poses: Out = A + (B - A) * f; the rotation takes the shortest path.
; Arguments:  Arg1: -> Output D3D11S_SRT (may be A).
;             Arg2: -> D3D11S_SRT A.
;             Arg3: -> D3D11S_SRT B.
;             Arg4: Factor f.
; Return:     Nothing.

D3D11S_LerpSRT proc pOut:POINTER, pA:POINTER, pB:POINTER, r4Factor:REAL4
  movss xmm0, r4Factor
  shufps xmm0, xmm0, 0
  mov xax, pOut
  mov xcx, pA
  mov xdx, pB
  movups xmm1, [xcx].D3D11S_SRT.vS
  movups xmm2, [xdx].D3D11S_SRT.vS
  subps xmm2, xmm1
  mulps xmm2, xmm0
  addps xmm1, xmm2
  movups [xax].D3D11S_SRT.vS, xmm1
  movups xmm1, [xcx].D3D11S_SRT.vT
  movups xmm2, [xdx].D3D11S_SRT.vT
  subps xmm2, xmm1
  mulps xmm2, xmm0
  addps xmm1, xmm2
  movups [xax].D3D11S_SRT.vT, xmm1
  movups xmm1, [xcx].D3D11S_SRT.vQ
  movups xmm2, [xdx].D3D11S_SRT.vQ
  movaps xmm3, xmm1
  mulps xmm3, xmm2
  movaps xmm4, xmm3
  shufps xmm4, xmm4, 04Eh
  addps xmm3, xmm4
  movaps xmm4, xmm3
  shufps xmm4, xmm4, 0B1h
  addps xmm3, xmm4
  xorps xmm4, xmm4
  comiss xmm3, xmm4
  .if CARRY?
    subps xmm4, xmm2
    movaps xmm2, xmm4
  .endif
  subps xmm2, xmm1
  mulps xmm2, xmm0
  addps xmm1, xmm2
  movups [xax].D3D11S_SRT.vQ, xmm1
  lea xax, [xax].D3D11S_SRT.vQ
  invoke DXM_QuaternionNormalize, xax, xax
  ret
D3D11S_LerpSRT endp

; ==================================================================================================
;    D3D11SkinMesh implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.AddAnimSet
; Purpose:    Read an AnimationSet object.
; Arguments:  Arg1: -> XFile.
;             Arg2: -> AnimationSet XNODE.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11SkinMesh.AddAnimSet, uses xbx xdi xsi, pXFile:$ObjPtr(XFile), pNode:PXNODE
  local pSet:POINTER, pAnim:POINTER, pKey:PXNODE, dType:DWORD, dKeys:DWORD, dKey:DWORD
  local dIdx:DWORD, dValues:DWORD, dCount:DWORD, dFrame:DWORD, r4Time:REAL4
  local mKey:DXMATRIX, vTmp:DXVECTOR4, vKey:DXVECTOR4, vS:DXVECTOR4, vQ:DXVECTOR4, vT:DXVECTOR4

  SetObject xsi
  ;New set
  mov eax, [xsi].dSetCount
  .if eax >= [xsi].dSetCap
    add eax, 8
    mov [xsi].dSetCap, eax
    imul eax, sizeof D3D11S_ANIMSET
    .if [xsi].pSets == NULL
      MemAlloc eax, MEM_INIT_ZERO
    .else
      MemReAlloc [xsi].pSets, eax, MEM_INIT_ZERO
    .endif
    .if xax == NULL
      ExitMethod
    .endif
    mov [xsi].pSets, xax
  .endif
  imul eax, [xsi].dSetCount, sizeof D3D11S_ANIMSET
  add xax, [xsi].pSets
  mov pSet, xax
  inc [xsi].dSetCount

  mov xbx, pNode
  .if [xbx].XNODE.pName != NULL
    invoke StrNewA, [xbx].XNODE.pName
    mov xcx, pSet
    mov [xcx].D3D11S_ANIMSET.pName, xax
  .endif

  ;Count the Animation objects
  mov dCount, 0
  mov xdi, [xbx].XNODE.pChild
  .while xdi != NULL
    invoke XF_IsType, xdi, $OfsCStrA("Animation")
    .if eax != FALSE
      inc dCount
    .endif
    mov xdi, [xdi].XNODE.pNext
  .endw
  .if dCount == 0
    mov eax, TRUE
    ExitMethod
  .endif
  mov eax, dCount
  imul eax, sizeof D3D11S_ANIM
  MemAlloc eax, MEM_INIT_ZERO
  .if xax == NULL
    ExitMethod
  .endif
  mov xcx, pSet
  mov [xcx].D3D11S_ANIMSET.pAnims, xax

  mov xax, pNode
  mov xdi, [xax].XNODE.pChild
  .while xdi != NULL
    invoke XF_IsType, xdi, $OfsCStrA("Animation")
    .if eax != FALSE
      ;Frame of the animation: "{ FrameName }"
      mov dFrame, -1
      mov xbx, [xdi].XNODE.pChild
      .while xbx != NULL
        .if [xbx].XNODE.bReference != FALSE && [xbx].XNODE.pName != NULL
          OCall xsi.FindFrame, [xbx].XNODE.pName
          mov dFrame, eax
          .break
        .endif
        mov xbx, [xbx].XNODE.pNext
      .endw

      .if dFrame != -1
        mov xcx, pSet
        imul eax, [xcx].D3D11S_ANIMSET.dAnims, sizeof D3D11S_ANIM
        add xax, [xcx].D3D11S_ANIMSET.pAnims
        mov pAnim, xax
        inc [xcx].D3D11S_ANIMSET.dAnims
        m2m [xax].D3D11S_ANIM.dFrame, dFrame, ecx

        ;Count the keys of each kind
        mov xbx, [xdi].XNODE.pChild
        .while xbx != NULL
          invoke XF_IsType, xbx, $OfsCStrA("AnimationKey")
          .if eax != FALSE
            invoke XF_Int, xbx, 0
            mov dType, eax
            invoke XF_Int, xbx, 1
            mov xdx, pAnim
            .if dType == 0
              add [xdx].D3D11S_ANIM.dRot, eax
            .elseif dType == 1
              add [xdx].D3D11S_ANIM.dScl, eax
            .elseif dType == 2
              add [xdx].D3D11S_ANIM.dPos, eax
            .elseif dType == 4
              add [xdx].D3D11S_ANIM.dRot, eax
              add [xdx].D3D11S_ANIM.dScl, eax
              add [xdx].D3D11S_ANIM.dPos, eax
            .endif
          .endif
          mov xbx, [xbx].XNODE.pNext
        .endw

        ;Allocate the key lists, the counts are rebuilt while filling them
        mov xbx, pAnim
        .if [xbx].D3D11S_ANIM.dRot != 0
          imul eax, [xbx].D3D11S_ANIM.dRot, sizeof D3D11S_KEY
          MemAlloc eax
          .if xax == NULL
            ExitMethod
          .endif
          mov [xbx].D3D11S_ANIM.pRot, xax
          mov [xbx].D3D11S_ANIM.dRot, 0
        .endif
        .if [xbx].D3D11S_ANIM.dScl != 0
          imul eax, [xbx].D3D11S_ANIM.dScl, sizeof D3D11S_KEY
          MemAlloc eax
          .if xax == NULL
            ExitMethod
          .endif
          mov [xbx].D3D11S_ANIM.pScl, xax
          mov [xbx].D3D11S_ANIM.dScl, 0
        .endif
        .if [xbx].D3D11S_ANIM.dPos != 0
          imul eax, [xbx].D3D11S_ANIM.dPos, sizeof D3D11S_KEY
          MemAlloc eax
          .if xax == NULL
            ExitMethod
          .endif
          mov [xbx].D3D11S_ANIM.pPos, xax
          mov [xbx].D3D11S_ANIM.dPos, 0
        .endif

        ;Fill the key lists
        mov xax, [xdi].XNODE.pChild
        mov pKey, xax
        .while pKey != NULL
          invoke XF_IsType, pKey, $OfsCStrA("AnimationKey")
          .if eax != FALSE
            invoke XF_Int, pKey, 0
            mov dType, eax
            invoke XF_Int, pKey, 1
            mov dKeys, eax
            mov dIdx, 2
            mov dKey, 0
            .while TRUE
              mov eax, dKey
              .break .if eax >= dKeys
              invoke XF_Float, pKey, dIdx
              movss r4Time, xmm0
              mov eax, dIdx
              inc eax
              invoke XF_Int, pKey, eax
              mov dValues, eax
              add dIdx, 2
              ;Period of the set
              mov xcx, pSet
              movss xmm0, r4Time
              maxss xmm0, [xcx].D3D11S_ANIMSET.r4Period
              movss [xcx].D3D11S_ANIMSET.r4Period, xmm0

              mov xbx, pAnim
              .if dType == 0
                ;w, x, y, z -> conjugate (x, y, z, -w)
                invoke XF_Floats, pKey, dIdx, 4, addr vTmp
                m2m vKey.x, vTmp.y, eax
                m2m vKey.y, vTmp.z, eax
                m2m vKey.z, vTmp.w, eax
                mov eax, DWORD ptr vTmp.x
                xor eax, 80000000h
                mov DWORD ptr vKey.w, eax
                invoke D3D11S_AppendKey, [xbx].D3D11S_ANIM.pRot, addr [xbx].D3D11S_ANIM.dRot, \
                                         r4Time, addr vKey
              .elseif dType == 1
                invoke MemZero, addr vKey, sizeof vKey
                invoke XF_Floats, pKey, dIdx, 3, addr vKey
                invoke D3D11S_AppendKey, [xbx].D3D11S_ANIM.pScl, addr [xbx].D3D11S_ANIM.dScl, \
                                         r4Time, addr vKey
              .elseif dType == 2
                invoke MemZero, addr vKey, sizeof vKey
                invoke XF_Floats, pKey, dIdx, 3, addr vKey
                invoke D3D11S_AppendKey, [xbx].D3D11S_ANIM.pPos, addr [xbx].D3D11S_ANIM.dPos, \
                                         r4Time, addr vKey
              .elseif dType == 4
                invoke XF_Floats, pKey, dIdx, 16, addr mKey
                invoke MemZero, addr vS, sizeof vS
                invoke MemZero, addr vT, sizeof vT
                invoke DXM_MatrixDecompose, addr vS, addr vQ, addr vT, addr mKey
                invoke D3D11S_AppendKey, [xbx].D3D11S_ANIM.pRot, addr [xbx].D3D11S_ANIM.dRot, \
                                         r4Time, addr vQ
                invoke D3D11S_AppendKey, [xbx].D3D11S_ANIM.pScl, addr [xbx].D3D11S_ANIM.dScl, \
                                         r4Time, addr vS
                invoke D3D11S_AppendKey, [xbx].D3D11S_ANIM.pPos, addr [xbx].D3D11S_ANIM.dPos, \
                                         r4Time, addr vT
              .endif
              mov eax, dValues
              add dIdx, eax
              inc dKey
            .endw
          .endif
          mov xax, pKey
          m2m pKey, [xax].XNODE.pNext, xcx
        .endw
      .endif
    .endif
    mov xdi, [xdi].XNODE.pNext
  .endw
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.AddBone
; Purpose:    Return the palette index of a bone, adding it if it is new.
; Arguments:  Arg1: Frame index.
;             Arg2: -> Offset matrix.
; Return:     eax = Bone index or -1 if the palette is full.

Method D3D11SkinMesh.AddBone, uses xbx xdi xsi, dFrame:DWORD, pOffset:PDXMATRIX
  SetObject xsi
  mov xdi, [xsi].pBones
  xor ebx, ebx
  .while ebx < [xsi].dBoneCount
    mov eax, dFrame
    .if eax == [xdi].D3D11S_BONE.dFrame
      invoke MemComp, xdi, pOffset, sizeof DXMATRIX
      .if eax == 0
        mov eax, ebx
        ExitMethod
      .endif
    .endif
    add xdi, sizeof D3D11S_BONE
    inc ebx
  .endw
  .if ebx >= D3D11S_MAX_BONES
    mov eax, -1
    ExitMethod
  .endif
  invoke MemClone, xdi, pOffset, sizeof DXMATRIX
  m2m [xdi].D3D11S_BONE.dFrame, dFrame, eax
  inc [xsi].dBoneCount
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.AddFrames
; Purpose:    Add the child frames of a node and their children.
; Arguments:  Arg1: -> XNODE.
;             Arg2: Index of the frame of the node.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11SkinMesh.AddFrames, uses xbx xsi, pNode:PXNODE, dParent:DWORD
  SetObject xsi
  mov xbx, pNode
  mov xbx, [xbx].XNODE.pChild
  .while xbx != NULL
    .if [xbx].XNODE.bReference == FALSE
      invoke XF_IsType, xbx, $OfsCStrA("Frame")
      .if eax != FALSE
        OCall xsi.NewFrame, xbx, dParent
        .if eax == -1
          xor eax, eax
          ExitMethod
        .endif
        OCall xsi.AddFrames, xbx, eax
        .if eax == FALSE
          ExitMethod
        .endif
      .endif
    .endif
    mov xbx, [xbx].XNODE.pNext
  .endw
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.AddVertex
; Purpose:    Append a vertex in mesh space with its bone influences.
; Arguments:  Arg1: -> D3D11M_MESHCTX.
;             Arg2: Position index.
;             Arg3: Normal index.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11SkinMesh.AddVertex, uses xbx xdi xsi, pCtx:POINTER, dPos:DWORD, dNrm:DWORD
  local Vtx:D3D11S_VERTEX, dIdx:DWORD

  SetObject xsi
  mov xbx, pCtx
  invoke MemZero, addr Vtx, sizeof Vtx
  invoke D3D11M_GetVec3, [xbx].D3D11M_MESHCTX.pMesh, dPos, addr Vtx.Pos

  .if [xbx].D3D11M_MESHCTX.pNormals != NULL
    invoke D3D11M_GetVec3, [xbx].D3D11M_MESHCTX.pNormals, dNrm, addr Vtx.Normal
  .elseif [xbx].D3D11M_MESHCTX.pSmooth != NULL
    mov eax, dPos
    .if eax < [xbx].D3D11M_MESHCTX.dPositions
      imul edi, eax, sizeof DXVECTOR3
      add xdi, [xbx].D3D11M_MESHCTX.pSmooth
      invoke MemClone, addr Vtx.Normal, xdi, sizeof DXVECTOR3
    .endif
  .endif
  invoke DXM_Vec3Normalize, addr Vtx.Normal, addr Vtx.Normal

  .if [xbx].D3D11M_MESHCTX.pTexCoords != NULL
    mov eax, dPos
    lea eax, [2*eax + 1]
    mov dIdx, eax
    invoke XF_Floats, [xbx].D3D11M_MESHCTX.pTexCoords, dIdx, 2, addr Vtx.r4U
  .endif

  mov eax, dPos
  .if eax < [xbx].D3D11M_MESHCTX.dPositions && [xbx].D3D11M_MESHCTX.pSkin != NULL
    imul edi, eax, sizeof D3D11S_INFL
    add xdi, [xbx].D3D11M_MESHCTX.pSkin
    invoke MemClone, addr Vtx.bBones, xdi, sizeof D3D11S_INFL
  .endif

  ;Append
  mov eax, [xsi].dVertexCount
  .if eax >= [xsi].dVertexCap
    mov ebx, [xsi].dVertexCap
    shl ebx, 1
    .if ebx < 4096
      mov ebx, 4096
    .endif
    mov eax, ebx
    imul eax, sizeof D3D11S_VERTEX
    .if [xsi].pVertices == NULL
      MemAlloc eax
    .else
      MemReAlloc [xsi].pVertices, eax
    .endif
    .if xax == NULL
      ExitMethod
    .endif
    mov [xsi].pVertices, xax
    mov [xsi].dVertexCap, ebx
  .endif
  imul edi, [xsi].dVertexCount, sizeof D3D11S_VERTEX
  add xdi, [xsi].pVertices
  invoke MemClone, xdi, addr Vtx, sizeof D3D11S_VERTEX
  inc [xsi].dVertexCount
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.BeginMesh
; Purpose:    Read the SkinWeights of a mesh into an influence list per position.
; Arguments:  Arg1: -> XFile.
;             Arg2: -> D3D11M_MESHCTX.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11SkinMesh.BeginMesh, uses xbx xdi xsi, pXFile:$ObjPtr(XFile), pCtx:POINTER
  local pNode:PXNODE, dBone:DWORD, dCount:DWORD, dIdx:DWORD, dPos:DWORD, r4Weight:REAL4
  local mOffset:DXMATRIX

  SetObject xsi
  mov xbx, pCtx
  mov eax, [xbx].D3D11M_MESHCTX.dPositions
  .if eax == 0
    mov eax, TRUE
    ExitMethod
  .endif
  imul eax, sizeof D3D11S_INFL
  MemAlloc eax, MEM_INIT_ZERO
  .if xax == NULL
    ExitMethod
  .endif
  mov [xbx].D3D11M_MESHCTX.pSkin, xax

  invoke XF_FindChild, [xbx].D3D11M_MESHCTX.pMesh, $OfsCStrA("SkinWeights"), NULL
  .while xax != NULL
    mov pNode, xax
    mov xdi, xax
    .if [xdi].XNODE.dStrings != 0
      mov xax, [xdi].XNODE.pStrings
      OCall xsi.FindFrame, POINTER ptr [xax]
      .if eax != -1
        mov dBone, eax                                  ;Frame of the bone
        invoke XF_Int, xdi, 0
        mov dCount, eax
        lea eax, [2*eax + 1]
        mov dIdx, eax
        invoke XF_Floats, xdi, dIdx, 16, addr mOffset
        OCall xsi.AddBone, dBone, addr mOffset
        .if eax == -1
          ExitMethod
        .endif
        mov dBone, eax
        mov dIdx, 0
        .while TRUE
          mov eax, dIdx
          .break .if eax >= dCount
          inc eax
          invoke XF_Int, xdi, eax
          mov dPos, eax
          mov eax, dIdx
          add eax, dCount
          inc eax
          invoke XF_Float, xdi, eax
          movss r4Weight, xmm0
          mov eax, dPos
          .if eax < [xbx].D3D11M_MESHCTX.dPositions
            imul eax, sizeof D3D11S_INFL
            add xax, [xbx].D3D11M_MESHCTX.pSkin
            invoke D3D11S_AddInfluence, xax, dBone, r4Weight
          .endif
          inc dIdx
        .endw
      .endif
    .endif
    invoke XF_FindChild, [xbx].D3D11M_MESHCTX.pMesh, $OfsCStrA("SkinWeights"), pNode
  .endw

  ;Normalize the weights; a position without influences follows the frame of the mesh
  mov xdi, [xbx].D3D11M_MESHCTX.pSkin
  mov dIdx, 0
  .while TRUE
    mov eax, dIdx
    .break .if eax >= [xbx].D3D11M_MESHCTX.dPositions
    movups xmm0, XMMWORD ptr [xdi].D3D11S_INFL.r4Weights
    movaps xmm1, xmm0
    shufps xmm1, xmm1, 04Eh
    addps xmm1, xmm0
    movaps xmm2, xmm1
    shufps xmm2, xmm2, 0B1h
    addps xmm1, xmm2                                    ;Sum in all lanes
    comiss xmm1, DXM_EPSILON
    .if CARRY?
      .if [xsi].dMeshBone == -1
        OCall xsi.AddBone, [xsi].dMeshFrame, offset DXM_IDENTITY
        .if eax == -1
          ExitMethod
        .endif
        mov [xsi].dMeshBone, eax
      .endif
      mov eax, [xsi].dMeshBone
      mov [xdi].D3D11S_INFL.bBones[0], al
      m2m [xdi].D3D11S_INFL.r4Weights[0], DXM_ONE, eax
    .else
      divps xmm0, xmm1
      movups XMMWORD ptr [xdi].D3D11S_INFL.r4Weights, xmm0
    .endif
    add xdi, sizeof D3D11S_INFL
    inc dIdx
  .endw
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.ComputeBounds
; Purpose:    Bounding box and sphere of the vertices in the current pose (first bone only).
; Arguments:  None.
; Return:     Nothing.

Method D3D11SkinMesh.ComputeBounds, uses xbx xdi xsi
  local vPos:DXVECTOR3, pMatrix:POINTER

  SetObject xsi
  mov xdi, [xsi].pVertices
  xor ebx, ebx
  .while ebx < [xsi].dVertexCount
    movzx eax, [xdi].D3D11S_VERTEX.bBones[0]
    shl eax, 6                                          ;sizeof DXMATRIX
    add xax, [xsi].pPalette
    mov pMatrix, xax
    invoke DXM_Vec3TransformCoord, addr vPos, addr [xdi].D3D11S_VERTEX.Pos, pMatrix
    movss xmm0, vPos.x
    movss xmm1, vPos.y
    movss xmm2, vPos.z
    .if ebx == 0
      movss [xsi].vMin.x, xmm0
      movss [xsi].vMin.y, xmm1
      movss [xsi].vMin.z, xmm2
      movss [xsi].vMax.x, xmm0
      movss [xsi].vMax.y, xmm1
      movss [xsi].vMax.z, xmm2
    .else
      movss xmm3, [xsi].vMin.x
      minss xmm3, xmm0
      movss [xsi].vMin.x, xmm3
      movss xmm3, [xsi].vMin.y
      minss xmm3, xmm1
      movss [xsi].vMin.y, xmm3
      movss xmm3, [xsi].vMin.z
      minss xmm3, xmm2
      movss [xsi].vMin.z, xmm3
      movss xmm3, [xsi].vMax.x
      maxss xmm3, xmm0
      movss [xsi].vMax.x, xmm3
      movss xmm3, [xsi].vMax.y
      maxss xmm3, xmm1
      movss [xsi].vMax.y, xmm3
      movss xmm3, [xsi].vMax.z
      maxss xmm3, xmm2
      movss [xsi].vMax.z, xmm3
    .endif
    add xdi, sizeof D3D11S_VERTEX
    inc ebx
  .endw

  movss xmm0, [xsi].vMin.x
  addss xmm0, [xsi].vMax.x
  mulss xmm0, DXM_HALF
  movss [xsi].vCenter.x, xmm0
  movss xmm0, [xsi].vMin.y
  addss xmm0, [xsi].vMax.y
  mulss xmm0, DXM_HALF
  movss [xsi].vCenter.y, xmm0
  movss xmm0, [xsi].vMin.z
  addss xmm0, [xsi].vMax.z
  mulss xmm0, DXM_HALF
  movss [xsi].vCenter.z, xmm0
  movss xmm0, [xsi].vMax.x
  subss xmm0, [xsi].vMin.x
  mulss xmm0, xmm0
  movss xmm1, [xsi].vMax.y
  subss xmm1, [xsi].vMin.y
  mulss xmm1, xmm1
  addss xmm0, xmm1
  movss xmm1, [xsi].vMax.z
  subss xmm1, [xsi].vMin.z
  mulss xmm1, xmm1
  addss xmm0, xmm1
  sqrtss xmm0, xmm0
  mulss xmm0, DXM_HALF
  movss [xsi].r4Radius, xmm0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method D3D11SkinMesh.Done, uses xbx xdi xsi
  local pAnim:POINTER, dAnims:DWORD

  SetObject xsi
  .if [xsi].pFrames != NULL
    mov xdi, [xsi].pFrames
    xor ebx, ebx
    .while ebx < [xsi].dFrameCount
      .if [xdi].D3D11S_FRAME.pName != NULL
        invoke StrDispose, [xdi].D3D11S_FRAME.pName
      .endif
      add xdi, sizeof D3D11S_FRAME
      inc ebx
    .endw
    MemFree [xsi].pFrames
  .endif

  .if [xsi].pSets != NULL
    mov xdi, [xsi].pSets
    xor ebx, ebx
    .while ebx < [xsi].dSetCount
      .if [xdi].D3D11S_ANIMSET.pName != NULL
        invoke StrDispose, [xdi].D3D11S_ANIMSET.pName
      .endif
      .if [xdi].D3D11S_ANIMSET.pAnims != NULL
        m2m dAnims, [xdi].D3D11S_ANIMSET.dAnims, eax
        m2m pAnim, [xdi].D3D11S_ANIMSET.pAnims, xax
        .while dAnims != 0
          mov xax, pAnim
          .if [xax].D3D11S_ANIM.pRot != NULL
            MemFree [xax].D3D11S_ANIM.pRot
          .endif
          mov xax, pAnim
          .if [xax].D3D11S_ANIM.pScl != NULL
            MemFree [xax].D3D11S_ANIM.pScl
          .endif
          mov xax, pAnim
          .if [xax].D3D11S_ANIM.pPos != NULL
            MemFree [xax].D3D11S_ANIM.pPos
          .endif
          add pAnim, sizeof D3D11S_ANIM
          dec dAnims
        .endw
        MemFree [xdi].D3D11S_ANIMSET.pAnims
      .endif
      add xdi, sizeof D3D11S_ANIMSET
      inc ebx
    .endw
    MemFree [xsi].pSets
  .endif

  .if [xsi].pTracks != NULL
    MemFree [xsi].pTracks
  .endif
  .if [xsi].pAccum != NULL
    MemFree [xsi].pAccum
  .endif
  .if [xsi].pBones != NULL
    MemFree [xsi].pBones
  .endif
  .if [xsi].pPalette != NULL
    MemFree [xsi].pPalette
  .endif
  SAFE_RELEASE_AND_NULLIFY [xsi].pCBBones
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.EndMesh
; Purpose:    Free the influence list of a mesh.
; Arguments:  Arg1: -> D3D11M_MESHCTX.
; Return:     Nothing.

Method D3D11SkinMesh.EndMesh,, pCtx:POINTER
  mov xax, pCtx
  .if [xax].D3D11M_MESHCTX.pSkin != NULL
    MemFree [xax].D3D11M_MESHCTX.pSkin
    mov xax, pCtx
    mov [xax].D3D11M_MESHCTX.pSkin, NULL
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.FindFrame
; Purpose:    Find a frame by name.
; Arguments:  Arg1: -> ANSI name.
; Return:     eax = Frame index or -1.

Method D3D11SkinMesh.FindFrame, uses xbx xdi xsi, pName:POINTER
  SetObject xsi
  mov xdi, [xsi].pFrames
  xor ebx, ebx
  .while ebx < [xsi].dFrameCount
    .if [xdi].D3D11S_FRAME.pName != NULL
      invoke lstrcmpA, [xdi].D3D11S_FRAME.pName, pName
      .if eax == 0
        mov eax, ebx
        ExitMethod
      .endif
    .endif
    add xdi, sizeof D3D11S_FRAME
    inc ebx
  .endw
  mov eax, -1
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.GetFrameMatrix
; Purpose:    Model space matrix of a frame (to attach other meshes).
; Arguments:  Arg1: -> ANSI name.
; Return:     xax -> DXMATRIX or NULL.

Method D3D11SkinMesh.GetFrameMatrix, uses xsi, pName:POINTER
  SetObject xsi
  OCall xsi.FindFrame, pName
  .if eax == -1
    xor eax, eax
  .else
    imul eax, sizeof D3D11S_FRAME
    add xax, [xsi].pFrames
    lea xax, [xax].D3D11S_FRAME.mCombined
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.Init
; Purpose:    Create the shaders, the constant buffers and the bone arrays.
; Arguments:  Arg1: -> Owner.
;             Arg2: -> Direct3D11.
; Return:     eax = HRESULT.

Method D3D11SkinMesh.Init, uses xbx xsi, pOwner:POINTER, pD3D:$ObjPtr(Direct3D11)
  SetObject xsi
  ACall xsi.Init, pOwner, pD3D
  .if FAILED(eax)
    ExitMethod
  .endif
  ;Replace the static mesh shaders
  SAFE_RELEASE_AND_NULLIFY [xsi].pVS
  SAFE_RELEASE_AND_NULLIFY [xsi].pPS
  SAFE_RELEASE_AND_NULLIFY [xsi].pLayout
  mov xbx, pD3D
  OCall xbx::Direct3D11.CreateShaders, offset D3D11S_Shader, D3D11S_SHADER_SIZE, \
                                       offset D3D11S_Layout, lengthof D3D11S_Layout, \
                                       addr [xsi].pVS, addr [xsi].pLayout, addr [xsi].pPS
  .if FAILED(eax)
    ExitMethod
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_CONSTANT_BUFFER, \
                                      D3D11S_MAX_BONES*sizeof(DXMATRIX), \
                                      NULL, D3D11_USAGE_DEFAULT, addr [xsi].pCBBones
  .if FAILED(eax)
    ExitMethod
  .endif
  mov [xsi].pPalette, $MemAlloc(D3D11S_MAX_BONES*sizeof(DXMATRIX), MEM_INIT_ZERO)
  mov [xsi].pBones, $MemAlloc(D3D11S_MAX_BONES*sizeof(D3D11S_BONE), MEM_INIT_ZERO)
  .if [xsi].pPalette == NULL || [xsi].pBones == NULL
    mov eax, E_OUTOFMEMORY
    ExitMethod
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.Load
; Purpose:    Load a text .x file: frames, meshes, bones and animation sets.
; Arguments:  Arg1: -> File name.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method D3D11SkinMesh.Load, uses xbx xdi xsi, pFileName:PSTRING
  local bResult:DWORD, dSize:DWORD, dFrame:DWORD, pNode:PXNODE, pXFile:POINTER, r4Zero:REAL4

  SetObject xsi
  mov bResult, FALSE
  m2m [xsi].pXPath, pFileName, xax
  mov xbx, $New(XFile)
  mov pXFile, xbx
  OCall xbx::XFile.Init, xsi
  OCall xbx::XFile.Load, pFileName
  .if eax == FALSE
    jmp @@Done
  .endif

  ;Frames: frame 0 is the root of the file
  OCall xsi.NewFrame, [xbx].$Obj(XFile).pRoot, -1
  .if eax == -1
    jmp @@Done
  .endif
  OCall xsi.AddFrames, [xbx].$Obj(XFile).pRoot, 0
  .if eax == FALSE
    jmp @@Done
  .endif

  invoke XF_FindChild, [xbx].$Obj(XFile).pRoot, $OfsCStrA("AnimTicksPerSecond"), NULL
  .if xax != NULL
    invoke XF_Int, xax, 0
    .if SDWORD ptr eax > 0
      cvtsi2ss xmm0, eax
      movss [xsi].r4TicksPerSec, xmm0
    .endif
  .endif

  ;Meshes of each frame (now all bone frames are known)
  mov dFrame, 0
  .while TRUE
    mov eax, dFrame
    .break .if eax >= [xsi].dFrameCount
    mov [xsi].dMeshFrame, eax
    mov [xsi].dMeshBone, -1
    imul eax, sizeof D3D11S_FRAME
    add xax, [xsi].pFrames
    mov xax, [xax].D3D11S_FRAME.pXNode
    mov xdi, [xax].XNODE.pChild
    .while xdi != NULL
      mov xax, xdi
      .if [xdi].XNODE.bReference != FALSE
        OCall pXFile::XFile.FindNamed, NULL, [xdi].XNODE.pName
      .endif
      .if xax != NULL
        mov pNode, xax
        invoke XF_IsType, pNode, $OfsCStrA("Mesh")
        .if eax != FALSE
          OCall xsi.AddMesh, pXFile, pNode, NULL
          .if eax == FALSE
            jmp @@Done
          .endif
        .endif
      .endif
      mov xdi, [xdi].XNODE.pNext
    .endw
    inc dFrame
  .endw

  ;Animation sets
  mov xax, [xbx].$Obj(XFile).pRoot
  mov xdi, [xax].XNODE.pChild
  .while xdi != NULL
    .if [xdi].XNODE.bReference == FALSE
      invoke XF_IsType, xdi, $OfsCStrA("AnimationSet")
      .if eax != FALSE
        OCall xsi.AddAnimSet, pXFile, xdi
        .if eax == FALSE
          jmp @@Done
        .endif
      .endif
    .endif
    mov xdi, [xdi].XNODE.pNext
  .endw
  mov bResult, TRUE

@@Done:
  Destroy xbx
  mov [xsi].pXPath, NULL
  mov xdi, [xsi].pFrames
  xor ebx, ebx
  .while ebx < [xsi].dFrameCount
    mov [xdi].D3D11S_FRAME.pXNode, NULL
    add xdi, sizeof D3D11S_FRAME
    inc ebx
  .endw

  .if bResult != FALSE && [xsi].dVertexCount != 0
    mov eax, [xsi].dVertexCount
    imul eax, sizeof D3D11S_VERTEX
    mov dSize, eax
    OCall [xsi].pD3D::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, dSize, [xsi].pVertices, \
                                               D3D11_USAGE_IMMUTABLE, addr [xsi].pVB
    .if FAILED(eax)
      mov bResult, FALSE
    .endif
  .else
    mov bResult, FALSE
  .endif

  .if bResult != FALSE
    ;One track per animation set, the first one plays
    .if [xsi].dSetCount != 0
      mov eax, [xsi].dSetCount
      imul eax, sizeof D3D11S_TRACK
      mov [xsi].pTracks, $MemAlloc(eax, MEM_INIT_ZERO)
      .if xax == NULL
        mov bResult, FALSE
      .else
        mov xdi, xax
        xor ebx, ebx
        .while ebx < [xsi].dSetCount
          m2m [xdi].D3D11S_TRACK.r4Weight, DXM_ONE, eax
          m2m [xdi].D3D11S_TRACK.r4Speed, DXM_ONE, eax
          add xdi, sizeof D3D11S_TRACK
          inc ebx
        .endw
        mov xdi, [xsi].pTracks
        mov [xdi].D3D11S_TRACK.bEnable, TRUE
      .endif
    .endif
    mov eax, [xsi].dFrameCount
    shl eax, 7                                          ;2 * sizeof D3D11S_ACCUM
    mov [xsi].pAccum, $MemAlloc(eax, MEM_INIT_ZERO)
    .if xax == NULL
      mov bResult, FALSE
    .endif
  .endif

  .if bResult != FALSE
    OCall xsi.UpdateMatrices                            ;Bind pose
    OCall xsi.ComputeBounds
    mov DWORD ptr r4Zero, 0
    OCall xsi.Update, r4Zero                            ;First frame of the animation
  .endif

  .if [xsi].pVertices != NULL
    MemFree [xsi].pVertices
    mov [xsi].pVertices, NULL
    mov [xsi].dVertexCap, 0
  .endif
  mov eax, bResult
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.NewFrame
; Purpose:    Append a frame.
; Arguments:  Arg1: -> Frame XNODE (or the root).
;             Arg2: Parent frame index or -1.
; Return:     eax = Frame index or -1 if failed.

Method D3D11SkinMesh.NewFrame, uses xbx xdi xsi, pNode:PXNODE, dParent:DWORD
  SetObject xsi
  mov eax, [xsi].dFrameCount
  .if eax >= [xsi].dFrameCap
    add eax, 32
    mov [xsi].dFrameCap, eax
    imul eax, sizeof D3D11S_FRAME
    .if [xsi].pFrames == NULL
      MemAlloc eax, MEM_INIT_ZERO
    .else
      MemReAlloc [xsi].pFrames, eax, MEM_INIT_ZERO
    .endif
    .if xax == NULL
      mov eax, -1
      ExitMethod
    .endif
    mov [xsi].pFrames, xax
  .endif
  mov ebx, [xsi].dFrameCount
  inc [xsi].dFrameCount
  imul edi, ebx, sizeof D3D11S_FRAME
  add xdi, [xsi].pFrames
  m2m [xdi].D3D11S_FRAME.dParent, dParent, eax
  mov xax, pNode
  mov [xdi].D3D11S_FRAME.pXNode, xax
  .if [xax].XNODE.pName != NULL
    invoke StrNewA, [xax].XNODE.pName
    mov [xdi].D3D11S_FRAME.pName, xax
  .endif
  invoke XF_FindChild, pNode, $OfsCStrA("FrameTransformMatrix"), NULL
  .if xax != NULL
    mov xcx, xax
    invoke XF_Floats, xcx, 0, 16, addr [xdi].D3D11S_FRAME.mBind
  .else
    invoke DXM_MatrixIdentity, addr [xdi].D3D11S_FRAME.mBind
  .endif
  invoke MemClone, addr [xdi].D3D11S_FRAME.mLocal, addr [xdi].D3D11S_FRAME.mBind, sizeof DXMATRIX
  invoke DXM_MatrixDecompose, addr [xdi].D3D11S_FRAME.Bind.vS, addr [xdi].D3D11S_FRAME.Bind.vQ, \
                              addr [xdi].D3D11S_FRAME.Bind.vT, addr [xdi].D3D11S_FRAME.mBind
  mov eax, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.Render
; Purpose:    Draw the mesh in the current pose.
; Arguments:  Arg1: -> World matrix.
;             Arg2: -> View * projection matrix.
; Return:     Nothing.

Method D3D11SkinMesh.Render, uses xbx xdi xsi, pWorld:PDXMATRIX, pViewProj:PDXMATRIX
  local pContext:POINTER, CB:D3D11M_CONSTANTS, dStride:DWORD, dOffset:DWORD, pSRV:POINTER

  SetObject xsi
  .if [xsi].pVB == NULL
    ExitMethod
  .endif
  mov xax, [xsi].pD3D
  m2m pContext, [xax].$Obj(Direct3D11).pContext, xcx

  invoke DXM_MatrixMultiply, addr CB.mWorldViewProj, pWorld, pViewProj
  invoke MemClone, addr CB.mWorld, pWorld, sizeof DXMATRIX
  invoke MemClone, addr CB.vLightDir, addr [xsi].vLightDir, sizeof DXVECTOR4
  invoke MemClone, addr CB.vAmbient, addr [xsi].vAmbient, sizeof DXVECTOR4
  xor eax, eax
  test [xsi].dFlags, D3D11M_LIGHTING
  setnz al
  mov CB.dLighting, eax
  xor eax, eax
  test [xsi].dFlags, D3D11M_MATERIAL
  setnz al
  mov CB.dMaterial, eax

  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCBBones, 0, NULL, \
                                                         [xsi].pPalette, 0, 0
  mov dStride, sizeof D3D11S_VERTEX
  mov dOffset, 0
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pVB, addr dStride, \
                                                          addr dOffset
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 1, 1, addr [xsi].pCBBones
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetSamplers, 0, 1, addr [xsi].pSampler

  mov xdi, [xsi].pSubsets
  xor ebx, ebx
  .while ebx < [xsi].dSubsetCount
    invoke MemClone, addr CB.vDiffuse, addr [xdi].D3D11M_SUBSET.vDiffuse, sizeof DXVECTOR4
    ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, addr CB, 0, 0
    mov xax, [xdi].D3D11M_SUBSET.pSRV
    .if xax == NULL
      mov xax, [xsi].pWhite
    .endif
    mov pSRV, xax
    ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 1, addr pSRV
    ICall pContext::ID3D11DeviceContext.Draw, [xdi].D3D11M_SUBSET.dCount, \
                                              [xdi].D3D11M_SUBSET.dStart
    add xdi, sizeof D3D11M_SUBSET
    inc ebx
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.SetAnimation
; Purpose:    Crossfade from the current animation to another one.
; Arguments:  Arg1: Track (animation set) index.
;             Arg2: Transition time in seconds (0 = switch at once).
; Return:     Nothing.

Method D3D11SkinMesh.SetAnimation, uses xbx xdi xsi, dTrack:DWORD, r4Transition:REAL4
  SetObject xsi
  mov eax, dTrack
  .if eax >= [xsi].dSetCount || eax == [xsi].dCurrent
    ExitMethod
  .endif
  imul ebx, [xsi].dCurrent, sizeof D3D11S_TRACK
  add xbx, [xsi].pTracks                                ;Old track
  imul edi, dTrack, sizeof D3D11S_TRACK
  add xdi, [xsi].pTracks                                ;New track
  m2m [xsi].dCurrent, dTrack, eax

  movss xmm0, r4Transition
  xorps xmm1, xmm1
  comiss xmm0, xmm1
  jbe @@Now
  ;Old track: weight down to 0, then disable
  movsd xmm1, [xsi].r8Time
  movsd [xbx].D3D11S_TRACK.r8RampStart, xmm1
  movss [xbx].D3D11S_TRACK.r4RampLen, xmm0
  m2m [xbx].D3D11S_TRACK.r4RampFrom, [xbx].D3D11S_TRACK.r4Weight, eax
  mov DWORD ptr [xbx].D3D11S_TRACK.r4RampTo, 0
  mov [xbx].D3D11S_TRACK.bDisable, TRUE
  mov [xbx].D3D11S_TRACK.bRamp, TRUE
  ;New track: weight up to 1
  .if [xdi].D3D11S_TRACK.bEnable == FALSE
    mov DWORD ptr [xdi].D3D11S_TRACK.r4Weight, 0
    mov [xdi].D3D11S_TRACK.bEnable, TRUE
  .endif
  movsd [xdi].D3D11S_TRACK.r8RampStart, xmm1
  movss [xdi].D3D11S_TRACK.r4RampLen, xmm0
  m2m [xdi].D3D11S_TRACK.r4RampFrom, [xdi].D3D11S_TRACK.r4Weight, eax
  m2m [xdi].D3D11S_TRACK.r4RampTo, DXM_ONE, eax
  mov [xdi].D3D11S_TRACK.bDisable, FALSE
  mov [xdi].D3D11S_TRACK.bRamp, TRUE
  ExitMethod

@@Now:
  mov [xbx].D3D11S_TRACK.bEnable, FALSE
  mov [xbx].D3D11S_TRACK.bRamp, FALSE
  mov [xdi].D3D11S_TRACK.bEnable, TRUE
  mov [xdi].D3D11S_TRACK.bRamp, FALSE
  m2m [xdi].D3D11S_TRACK.r4Weight, DXM_ONE, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.Update
; Purpose:    Advance the animation, blend the tracks and compute the bone palette.
; Arguments:  Arg1: Elapsed time in seconds.
; Return:     Nothing.

Method D3D11SkinMesh.Update, uses xbx xdi xsi, r4Delta:REAL4
  local Sample:D3D11S_SRT, Pose:D3D11S_SRT, r4Ticks:REAL4, r4Weight:REAL4, r4Factor:REAL4
  local dTrack:DWORD, dPriority:DWORD, dAnim:DWORD, dFrame:DWORD, pSet:POINTER, pAcc:POINTER

  SetObject xsi
  .if [xsi].pAccum == NULL
    ExitMethod
  .endif
  cvtss2sd xmm0, r4Delta
  addsd xmm0, [xsi].r8Time
  movsd [xsi].r8Time, xmm0

  ;Track weights and positions
  mov xbx, [xsi].pTracks
  xor edi, edi
  .while edi < [xsi].dSetCount
    .if [xbx].D3D11S_TRACK.bRamp != FALSE
      movsd xmm0, [xsi].r8Time
      subsd xmm0, [xbx].D3D11S_TRACK.r8RampStart
      cvtsd2ss xmm0, xmm0
      divss xmm0, [xbx].D3D11S_TRACK.r4RampLen
      comiss xmm0, DXM_ONE
      .if !CARRY?
        m2m [xbx].D3D11S_TRACK.r4Weight, [xbx].D3D11S_TRACK.r4RampTo, eax
        mov [xbx].D3D11S_TRACK.bRamp, FALSE
        .if [xbx].D3D11S_TRACK.bDisable != FALSE
          mov [xbx].D3D11S_TRACK.bEnable, FALSE
        .endif
      .else
        xorps xmm1, xmm1
        comiss xmm0, xmm1
        .if !CARRY?
          movss xmm1, [xbx].D3D11S_TRACK.r4RampTo
          subss xmm1, [xbx].D3D11S_TRACK.r4RampFrom
          mulss xmm1, xmm0
          addss xmm1, [xbx].D3D11S_TRACK.r4RampFrom
          movss [xbx].D3D11S_TRACK.r4Weight, xmm1
        .endif
      .endif
    .endif
    .if [xbx].D3D11S_TRACK.bEnable != FALSE
      movss xmm0, r4Delta
      mulss xmm0, [xbx].D3D11S_TRACK.r4Speed
      cvtss2sd xmm0, xmm0
      addsd xmm0, [xbx].D3D11S_TRACK.r8Position
      movsd [xbx].D3D11S_TRACK.r8Position, xmm0
    .endif
    add xbx, sizeof D3D11S_TRACK
    inc edi
  .endw

  ;Sum the poses of the tracks per frame and priority group
  mov eax, [xsi].dFrameCount
  shl eax, 7                                            ;2 * sizeof D3D11S_ACCUM
  invoke MemZero, [xsi].pAccum, eax
  mov dTrack, 0
  .while TRUE
    mov eax, dTrack
    .break .if eax >= [xsi].dSetCount
    imul ebx, eax, sizeof D3D11S_TRACK
    add xbx, [xsi].pTracks
    imul edi, eax, sizeof D3D11S_ANIMSET
    add xdi, [xsi].pSets
    .if [xbx].D3D11S_TRACK.bEnable == FALSE || [xdi].D3D11S_ANIMSET.dAnims == 0
      jmp @@NextTrack
    .endif
    m2m r4Weight, [xbx].D3D11S_TRACK.r4Weight, eax
    m2m dPriority, [xbx].D3D11S_TRACK.dPriority, eax
    and dPriority, 1
    xorps xmm0, xmm0
    comiss xmm0, r4Weight
    jae @@NextTrack                                     ;Weight <= 0

    ;Track position in ticks, wrapped into the period of the set
    movsd xmm0, [xbx].D3D11S_TRACK.r8Position
    cvtss2sd xmm1, [xsi].r4TicksPerSec
    mulsd xmm0, xmm1
    cvtss2sd xmm1, [xdi].D3D11S_ANIMSET.r4Period
    xorpd xmm2, xmm2
    comisd xmm1, xmm2
    jbe @@NoWrap
    movapd xmm2, xmm0
    divsd xmm2, xmm1
    cvttsd2si eax, xmm2
    cvtsi2sd xmm2, eax
    mulsd xmm2, xmm1
    subsd xmm0, xmm2
    xorpd xmm2, xmm2
    comisd xmm0, xmm2
    jae @@NoWrap
    addsd xmm0, xmm1
@@NoWrap:
    cvtsd2ss xmm0, xmm0
    movss r4Ticks, xmm0

    mov pSet, xdi
    mov xbx, [xdi].D3D11S_ANIMSET.pAnims
    mov dAnim, 0
    .while TRUE
      mov xax, pSet
      mov eax, [xax].D3D11S_ANIMSET.dAnims
      .break .if dAnim >= eax
      mov eax, [xbx].D3D11S_ANIM.dFrame
      mov dFrame, eax
      imul eax, sizeof D3D11S_FRAME
      add xax, [xsi].pFrames
      lea xdx, [xax].D3D11S_FRAME.Bind
      invoke MemClone, addr Sample, xdx, sizeof D3D11S_SRT
      invoke D3D11S_SampleKeys, [xbx].D3D11S_ANIM.pScl, [xbx].D3D11S_ANIM.dScl, r4Ticks, \
                                addr Sample.vS, FALSE
      invoke D3D11S_SampleKeys, [xbx].D3D11S_ANIM.pRot, [xbx].D3D11S_ANIM.dRot, r4Ticks, \
                                addr Sample.vQ, TRUE
      invoke D3D11S_SampleKeys, [xbx].D3D11S_ANIM.pPos, [xbx].D3D11S_ANIM.dPos, r4Ticks, \
                                addr Sample.vT, FALSE
      mov eax, dFrame
      shl eax, 1
      add eax, dPriority
      shl eax, 6                                        ;sizeof D3D11S_ACCUM
      add xax, [xsi].pAccum
      mov xdx, xax
      invoke D3D11S_AccumAdd, xdx, addr Sample, r4Weight
      add xbx, sizeof D3D11S_ANIM
      inc dAnim
    .endw
@@NextTrack:
    inc dTrack
  .endw

  ;Local matrices: bind pose, replaced by the low priority mix, then by the high priority mix
  mov xdi, [xsi].pFrames
  mov xbx, [xsi].pAccum
  mov dFrame, 0
  .while TRUE
    mov eax, dFrame
    .break .if eax >= [xsi].dFrameCount
    movss xmm1, [xbx].D3D11S_ACCUM.r4W
    addss xmm1, [xbx + sizeof D3D11S_ACCUM].D3D11S_ACCUM.r4W
    xorps xmm0, xmm0
    comiss xmm1, xmm0
    jbe @@BindPose
    invoke MemClone, addr Pose, addr [xdi].D3D11S_FRAME.Bind, sizeof D3D11S_SRT
    movss xmm0, [xbx].D3D11S_ACCUM.r4W
    xorps xmm1, xmm1
    comiss xmm0, xmm1
    jbe @@NoLow
    minss xmm0, DXM_ONE
    movss r4Factor, xmm0
    invoke D3D11S_AccumResult, addr Sample, xbx
    invoke D3D11S_LerpSRT, addr Pose, addr Pose, addr Sample, r4Factor
@@NoLow:
    lea xax, [xbx + sizeof D3D11S_ACCUM]
    mov pAcc, xax
    movss xmm0, [xax].D3D11S_ACCUM.r4W
    xorps xmm1, xmm1
    comiss xmm0, xmm1
    jbe @@NoHigh
    minss xmm0, DXM_ONE
    movss r4Factor, xmm0
    invoke D3D11S_AccumResult, addr Sample, pAcc
    invoke D3D11S_LerpSRT, addr Pose, addr Pose, addr Sample, r4Factor
@@NoHigh:
    invoke DXM_MatrixSRT, addr [xdi].D3D11S_FRAME.mLocal, addr Pose.vS, addr Pose.vQ, addr Pose.vT
    jmp @@NextFrame
@@BindPose:
    invoke MemClone, addr [xdi].D3D11S_FRAME.mLocal, addr [xdi].D3D11S_FRAME.mBind, sizeof DXMATRIX
@@NextFrame:
    add xdi, sizeof D3D11S_FRAME
    add xbx, 2*sizeof(D3D11S_ACCUM)
    inc dFrame
  .endw

  OCall xsi.UpdateMatrices
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11SkinMesh.UpdateMatrices
; Purpose:    Combine the local frame matrices and compute the bone palette.
; Arguments:  None.
; Return:     Nothing.

Method D3D11SkinMesh.UpdateMatrices, uses xbx xdi xsi
  local pMatrix:POINTER, pOut:POINTER

  SetObject xsi
  mov xdi, [xsi].pFrames
  xor ebx, ebx
  .while ebx < [xsi].dFrameCount
    mov eax, [xdi].D3D11S_FRAME.dParent
    .if eax == -1
      invoke MemClone, addr [xdi].D3D11S_FRAME.mCombined, addr [xdi].D3D11S_FRAME.mLocal, \
                       sizeof DXMATRIX
    .else
      imul eax, sizeof D3D11S_FRAME
      add xax, [xsi].pFrames
      lea xax, [xax].D3D11S_FRAME.mCombined
      mov pMatrix, xax
      invoke DXM_MatrixMultiply, addr [xdi].D3D11S_FRAME.mCombined, \
                                 addr [xdi].D3D11S_FRAME.mLocal, pMatrix
    .endif
    add xdi, sizeof D3D11S_FRAME
    inc ebx
  .endw

  mov xdi, [xsi].pBones
  xor ebx, ebx
  .while ebx < [xsi].dBoneCount
    mov eax, [xdi].D3D11S_BONE.dFrame
    imul eax, sizeof D3D11S_FRAME
    add xax, [xsi].pFrames
    lea xax, [xax].D3D11S_FRAME.mCombined
    mov pMatrix, xax
    mov eax, ebx
    shl eax, 6                                          ;sizeof DXMATRIX
    add xax, [xsi].pPalette
    mov pOut, xax
    invoke DXM_MatrixMultiply, pOut, addr [xdi].D3D11S_BONE.mOffset, pMatrix
    add xdi, sizeof D3D11S_BONE
    inc ebx
  .endw
MethodEnd
