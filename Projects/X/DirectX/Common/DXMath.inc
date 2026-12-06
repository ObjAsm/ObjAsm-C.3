; ==================================================================================================
; Title:      DXMath.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    Vector and matrix math for the ObjAsm Direct3D 11 demos (32 and 64 bit).
; Notes:      Version C.1.0, December 2026
;               - Replaces the D3DX9 math functions. The conventions are the D3DX ones: left handed
;                 coordinates, row vectors (v * M) and row major matrices. The shaders are compiled
;                 with D3DCOMPILE_PACK_MATRIX_ROW_MAJOR, so the matrices go to the GPU unchanged.
;               - The output may be the same memory as an input.
;               - Angles are in radians. Sine and cosine use the FPU (fsincos).
;               - Matrices need no alignment (movups).
;               - Also: SSE vector macros (DXM_V3Load, DXM_V3Store, DXM_Dot3, DXM_Splat), a random
;                 generator (DXM_RandFloat, DXM_RandRange, DXM_RandUnit; seed DXM_dRandSeed) and
;                 a few helpers (DXM_Vec3MulAdd, DXM_Vec3Distance, DXM_Vec3SafeNormalize,
;                 DXM_SegmentHitsSphere, DXM_MatrixOrthoNormalize), taken from DxSpaceGame.
; ==================================================================================================


DXVECTOR2 struct
  x       REAL4   ?
  y       REAL4   ?
DXVECTOR2 ends

DXVECTOR3 struct
  x       REAL4   ?
  y       REAL4   ?
  z       REAL4   ?
DXVECTOR3 ends

DXVECTOR4 struct
  x       REAL4   ?
  y       REAL4   ?
  z       REAL4   ?
  w       REAL4   ?
DXVECTOR4 ends

DXQUATERNION typedef DXVECTOR4

DXMATRIX struct                                         ;m<row><column>
  _11     REAL4   ?
  _12     REAL4   ?
  _13     REAL4   ?
  _14     REAL4   ?
  _21     REAL4   ?
  _22     REAL4   ?
  _23     REAL4   ?
  _24     REAL4   ?
  _31     REAL4   ?
  _32     REAL4   ?
  _33     REAL4   ?
  _34     REAL4   ?
  _41     REAL4   ?
  _42     REAL4   ?
  _43     REAL4   ?
  _44     REAL4   ?
DXMATRIX ends
PDXMATRIX typedef ptr DXMATRIX

DXM_PI    equ <3.14159265358979>

;xmm6 and xmm7 are non volatile in 64 bit. These macros save and restore them in a local
;variable "XmmSave[8]:DWORD" of the procedure.
DXM_SaveXmm67 macro
  movups XMMWORD ptr XmmSave[00], xmm6
  movups XMMWORD ptr XmmSave[16], xmm7
endm
DXM_RestoreXmm67 macro
  movups xmm6, XMMWORD ptr XmmSave[00]
  movups xmm7, XMMWORD ptr XmmSave[16]
endm

DXM_Vec3Add             proto :ptr DXVECTOR3, :ptr DXVECTOR3, :ptr DXVECTOR3
DXM_Vec3Subtract        proto :ptr DXVECTOR3, :ptr DXVECTOR3, :ptr DXVECTOR3
DXM_Vec3Scale           proto :ptr DXVECTOR3, :ptr DXVECTOR3, :REAL4
DXM_Vec3Dot             proto :ptr DXVECTOR3, :ptr DXVECTOR3
DXM_Vec3Cross           proto :ptr DXVECTOR3, :ptr DXVECTOR3, :ptr DXVECTOR3
DXM_Vec3Length          proto :ptr DXVECTOR3
DXM_Vec3Normalize       proto :ptr DXVECTOR3, :ptr DXVECTOR3

; --------------------------------------------------------------------------------------------------
;Vector macros. They use only xmm0 to xmm5, which the 64-bit calling convention does not preserve.

;Load the DXVECTOR3 at [Base + Ofs] into Xr as (x, y, z, 0)
DXM_V3Load macro Xr:req, Tmp:req, Base:req, Ofs:=<0>
  movsd Xr, QWORD ptr [Base + Ofs]
  movss Tmp, REAL4 ptr [Base + Ofs + 8]
  movlhps Xr, Tmp
endm

;Store x, y, z of Xr into the DXVECTOR3 at [Base + Ofs]
DXM_V3Store macro Base:req, Ofs:req, Xr:req, Tmp:req
  movsd QWORD ptr [Base + Ofs], Xr
  movhlps Tmp, Xr
  movss REAL4 ptr [Base + Ofs + 8], Tmp
endm

;Xr.x = dot(Xa, Xb) of the x, y, z components. Xr must not be Xb.
DXM_Dot3 macro Xr:req, Xa:req, Xb:req, Tmp:req
  movaps Xr, Xa
  mulps Xr, Xb
  movhlps Tmp, Xr
  addss Tmp, Xr
  shufps Xr, Xr, 55h
  addss Xr, Tmp
endm

DXM_Splat macro Xr:req
  shufps Xr, Xr, 0
endm


.const
align 16
DXM_IDENTITY  REAL4   1.0, 0.0, 0.0, 0.0
              REAL4   0.0, 1.0, 0.0, 0.0
              REAL4   0.0, 0.0, 1.0, 0.0
              REAL4   0.0, 0.0, 0.0, 1.0
DXM_ONE       REAL4   1.0
DXM_HALF      REAL4   0.5
DXM_EPSILON   REAL4   1.0e-12

.data
DXM_dRandSeed DWORD   2A9B4C1Dh                         ;Seed of DXM_RandFloat

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_SinCos
; Purpose:    Compute sine and cosine of an angle.
; Arguments:  Arg1: Angle in radians.
;             Arg2: -> REAL4 sine.
;             Arg3: -> REAL4 cosine.
; Return:     Nothing.

DXM_SinCos proc r4Angle:REAL4, pSin:ptr REAL4, pCos:ptr REAL4
  fld r4Angle
  fsincos                                               ;st0 = cos, st1 = sin
  mov xax, pCos
  fstp REAL4 ptr [xax]
  mov xax, pSin
  fstp REAL4 ptr [xax]
  ret
DXM_SinCos endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixIdentity
; Purpose:    Set a matrix to the identity matrix.
; Arguments:  Arg1: -> Output DXMATRIX.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixIdentity proc pOut:PDXMATRIX
  mov xax, pOut
  movaps xmm0, XMMWORD ptr DXM_IDENTITY
  movaps xmm1, XMMWORD ptr DXM_IDENTITY + 16
  movaps xmm2, XMMWORD ptr DXM_IDENTITY + 32
  movaps xmm3, XMMWORD ptr DXM_IDENTITY + 48
  movups [xax + 00], xmm0
  movups [xax + 16], xmm1
  movups [xax + 32], xmm2
  movups [xax + 48], xmm3
  ret
DXM_MatrixIdentity endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixMultiply
; Purpose:    Multiply two matrices: Out = A * B (first transform A, then B).
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2: -> DXMATRIX A.
;             Arg3: -> DXMATRIX B.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixMultiply proc uses xbx pOut:PDXMATRIX, pA:PDXMATRIX, pB:PDXMATRIX
  local Result[16]:REAL4, XmmSave[8]:DWORD

  DXM_SaveXmm67
  mov xcx, pA
  mov xdx, pB
  movups xmm4, [xdx + 00]                               ;Rows of B
  movups xmm5, [xdx + 16]
  movups xmm6, [xdx + 32]
  movups xmm7, [xdx + 48]
  lea xbx, Result
  xor eax, eax
  .while eax < 64
    movss xmm0, REAL4 ptr [xcx + xax + 0]
    shufps xmm0, xmm0, 0
    mulps xmm0, xmm4
    movss xmm1, REAL4 ptr [xcx + xax + 4]
    shufps xmm1, xmm1, 0
    mulps xmm1, xmm5
    addps xmm0, xmm1
    movss xmm1, REAL4 ptr [xcx + xax + 8]
    shufps xmm1, xmm1, 0
    mulps xmm1, xmm6
    addps xmm0, xmm1
    movss xmm1, REAL4 ptr [xcx + xax + 12]
    shufps xmm1, xmm1, 0
    mulps xmm1, xmm7
    addps xmm0, xmm1
    movups [xbx + xax], xmm0
    add eax, 16
  .endw
  mov xax, pOut
  movups xmm0, [xbx + 00]
  movups xmm1, [xbx + 16]
  movups xmm2, [xbx + 32]
  movups xmm3, [xbx + 48]
  movups [xax + 00], xmm0
  movups [xax + 16], xmm1
  movups [xax + 32], xmm2
  movups [xax + 48], xmm3
  DXM_RestoreXmm67
  ret
DXM_MatrixMultiply endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixTranspose
; Purpose:    Transpose a matrix.
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2: -> Input DXMATRIX.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixTranspose proc pOut:PDXMATRIX, pIn:PDXMATRIX
  mov xcx, pIn
  movups xmm0, [xcx + 00]
  movups xmm1, [xcx + 16]
  movups xmm2, [xcx + 32]
  movups xmm3, [xcx + 48]
  movaps xmm4, xmm0
  unpcklps xmm0, xmm1                                   ;11 21 12 22
  unpckhps xmm4, xmm1                                   ;13 23 14 24
  movaps xmm5, xmm2
  unpcklps xmm2, xmm3                                   ;31 41 32 42
  unpckhps xmm5, xmm3                                   ;33 43 34 44
  movaps xmm1, xmm0
  movlhps xmm0, xmm2                                    ;11 21 31 41
  movhlps xmm2, xmm1                                    ;12 22 32 42
  movaps xmm3, xmm4
  movlhps xmm4, xmm5                                    ;13 23 33 43
  movhlps xmm5, xmm3                                    ;14 24 34 44
  mov xax, pOut
  movups [xax + 00], xmm0
  movups [xax + 16], xmm2
  movups [xax + 32], xmm4
  movups [xax + 48], xmm5
  ret
DXM_MatrixTranspose endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixTranslation
; Purpose:    Build a translation matrix.
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2..4: Offsets x, y, z.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixTranslation proc pOut:PDXMATRIX, r4X:REAL4, r4Y:REAL4, r4Z:REAL4
  invoke DXM_MatrixIdentity, pOut
  m2m [xax].DXMATRIX._41, r4X, ecx
  m2m [xax].DXMATRIX._42, r4Y, ecx
  m2m [xax].DXMATRIX._43, r4Z, ecx
  ret
DXM_MatrixTranslation endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixScaling
; Purpose:    Build a scaling matrix.
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2..4: Scale factors x, y, z.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixScaling proc pOut:PDXMATRIX, r4X:REAL4, r4Y:REAL4, r4Z:REAL4
  invoke DXM_MatrixIdentity, pOut
  m2m [xax].DXMATRIX._11, r4X, ecx
  m2m [xax].DXMATRIX._22, r4Y, ecx
  m2m [xax].DXMATRIX._33, r4Z, ecx
  ret
DXM_MatrixScaling endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixRotationX/Y/Z
; Purpose:    Build a rotation matrix around the x, y or z axis.
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2: Angle in radians.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixRotationX proc pOut:PDXMATRIX, r4Angle:REAL4
  local r4Sin:REAL4, r4Cos:REAL4
  invoke DXM_SinCos, r4Angle, addr r4Sin, addr r4Cos
  invoke DXM_MatrixIdentity, pOut
  m2m [xax].DXMATRIX._22, r4Cos, ecx
  m2m [xax].DXMATRIX._23, r4Sin, ecx
  m2m [xax].DXMATRIX._33, r4Cos, ecx
  mov ecx, r4Sin
  xor ecx, 80000000h
  mov [xax].DXMATRIX._32, ecx
  ret
DXM_MatrixRotationX endp

DXM_MatrixRotationY proc pOut:PDXMATRIX, r4Angle:REAL4
  local r4Sin:REAL4, r4Cos:REAL4
  invoke DXM_SinCos, r4Angle, addr r4Sin, addr r4Cos
  invoke DXM_MatrixIdentity, pOut
  m2m [xax].DXMATRIX._11, r4Cos, ecx
  m2m [xax].DXMATRIX._31, r4Sin, ecx
  m2m [xax].DXMATRIX._33, r4Cos, ecx
  mov ecx, r4Sin
  xor ecx, 80000000h
  mov [xax].DXMATRIX._13, ecx
  ret
DXM_MatrixRotationY endp

DXM_MatrixRotationZ proc pOut:PDXMATRIX, r4Angle:REAL4
  local r4Sin:REAL4, r4Cos:REAL4
  invoke DXM_SinCos, r4Angle, addr r4Sin, addr r4Cos
  invoke DXM_MatrixIdentity, pOut
  m2m [xax].DXMATRIX._11, r4Cos, ecx
  m2m [xax].DXMATRIX._12, r4Sin, ecx
  m2m [xax].DXMATRIX._22, r4Cos, ecx
  mov ecx, r4Sin
  xor ecx, 80000000h
  mov [xax].DXMATRIX._21, ecx
  ret
DXM_MatrixRotationZ endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixRotationAxis
; Purpose:    Build a rotation matrix around an arbitrary axis.
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2: -> DXVECTOR3 axis (need not be normalized).
;             Arg3: Angle in radians.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixRotationAxis proc pOut:PDXMATRIX, pAxis:ptr DXVECTOR3, r4Angle:REAL4
  local r4Sin:REAL4, r4Cos:REAL4, Axis:DXVECTOR3, XmmSave[8]:DWORD

  DXM_SaveXmm67
  invoke DXM_Vec3Normalize, addr Axis, pAxis
  invoke DXM_SinCos, r4Angle, addr r4Sin, addr r4Cos
  mov xax, pOut
  ;t = 1 - cos
  movss xmm7, DXM_ONE
  subss xmm7, r4Cos
  movss xmm0, Axis.x
  movss xmm1, Axis.y
  movss xmm2, Axis.z
  ;_11 = t*x*x + c
  movss xmm3, xmm0
  mulss xmm3, xmm0
  mulss xmm3, xmm7
  addss xmm3, r4Cos
  movss [xax].DXMATRIX._11, xmm3
  ;_22 = t*y*y + c
  movss xmm3, xmm1
  mulss xmm3, xmm1
  mulss xmm3, xmm7
  addss xmm3, r4Cos
  movss [xax].DXMATRIX._22, xmm3
  ;_33 = t*z*z + c
  movss xmm3, xmm2
  mulss xmm3, xmm2
  mulss xmm3, xmm7
  addss xmm3, r4Cos
  movss [xax].DXMATRIX._33, xmm3
  ;xy*t +- z*s
  movss xmm3, xmm0
  mulss xmm3, xmm1
  mulss xmm3, xmm7
  movss xmm4, xmm2
  mulss xmm4, r4Sin
  movss xmm5, xmm3
  addss xmm5, xmm4
  movss [xax].DXMATRIX._12, xmm5
  subss xmm3, xmm4
  movss [xax].DXMATRIX._21, xmm3
  ;xz*t -+ y*s
  movss xmm3, xmm0
  mulss xmm3, xmm2
  mulss xmm3, xmm7
  movss xmm4, xmm1
  mulss xmm4, r4Sin
  movss xmm5, xmm3
  subss xmm5, xmm4
  movss [xax].DXMATRIX._13, xmm5
  addss xmm3, xmm4
  movss [xax].DXMATRIX._31, xmm3
  ;yz*t +- x*s
  movss xmm3, xmm1
  mulss xmm3, xmm2
  mulss xmm3, xmm7
  movss xmm4, xmm0
  mulss xmm4, r4Sin
  movss xmm5, xmm3
  addss xmm5, xmm4
  movss [xax].DXMATRIX._23, xmm5
  subss xmm3, xmm4
  movss [xax].DXMATRIX._32, xmm3
  xor ecx, ecx
  mov [xax].DXMATRIX._14, ecx
  mov [xax].DXMATRIX._24, ecx
  mov [xax].DXMATRIX._34, ecx
  mov [xax].DXMATRIX._41, ecx
  mov [xax].DXMATRIX._42, ecx
  mov [xax].DXMATRIX._43, ecx
  m2m [xax].DXMATRIX._44, DXM_ONE, ecx
  DXM_RestoreXmm67
  ret
DXM_MatrixRotationAxis endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixRotationYawPitchRoll
; Purpose:    Build a rotation matrix: first roll (z), then pitch (x), then yaw (y).
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2: Yaw around the y axis.
;             Arg3: Pitch around the x axis.
;             Arg4: Roll around the z axis.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixRotationYawPitchRoll proc pOut:PDXMATRIX, r4Yaw:REAL4, r4Pitch:REAL4, r4Roll:REAL4
  local M1:DXMATRIX, M2:DXMATRIX

  invoke DXM_MatrixRotationZ, addr M1, r4Roll
  invoke DXM_MatrixRotationX, addr M2, r4Pitch
  invoke DXM_MatrixMultiply, addr M1, addr M1, addr M2
  invoke DXM_MatrixRotationY, addr M2, r4Yaw
  invoke DXM_MatrixMultiply, pOut, addr M1, addr M2
  ret
DXM_MatrixRotationYawPitchRoll endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixPerspectiveFovLH
; Purpose:    Build a left handed perspective projection matrix.
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2: Vertical field of view in radians.
;             Arg3: Aspect ratio (width / height).
;             Arg4: Near plane distance.
;             Arg5: Far plane distance.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixPerspectiveFovLH proc pOut:PDXMATRIX, r4FovY:REAL4, r4Aspect:REAL4, r4Near:REAL4, \
                                r4Far:REAL4
  local r4YScale:REAL4

  fld r4FovY
  fmul $CReal4(0.5)
  fptan                                                 ;st0 = 1.0, st1 = tan
  fdivr                                                 ;cot = 1 / tan
  fstp r4YScale
  mov xax, pOut
  xorps xmm0, xmm0
  movups [xax + 00], xmm0
  movups [xax + 16], xmm0
  movups [xax + 32], xmm0
  movups [xax + 48], xmm0
  movss xmm0, r4YScale
  movss [xax].DXMATRIX._22, xmm0
  divss xmm0, r4Aspect
  movss [xax].DXMATRIX._11, xmm0
  movss xmm0, r4Far
  movss xmm1, xmm0
  subss xmm1, r4Near                                    ;zf - zn
  divss xmm0, xmm1                                      ;zf / (zf - zn)
  movss [xax].DXMATRIX._33, xmm0
  mulss xmm0, r4Near
  xorps xmm1, xmm1
  subss xmm1, xmm0                                      ;-zn * zf / (zf - zn)
  movss [xax].DXMATRIX._43, xmm1
  m2m [xax].DXMATRIX._34, DXM_ONE, ecx
  ret
DXM_MatrixPerspectiveFovLH endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixOrthoOffCenterLH
; Purpose:    Build a left handed orthographic projection matrix.
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2..5: Left, right, bottom and top of the view volume.
;             Arg6, 7: Near and far plane distances.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixOrthoOffCenterLH proc pOut:PDXMATRIX, r4Left:REAL4, r4Right:REAL4, r4Bottom:REAL4, \
                                r4Top:REAL4, r4Near:REAL4, r4Far:REAL4
  invoke DXM_MatrixIdentity, pOut
  ;_11 = 2 / (r - l), _41 = (l + r) / (l - r)
  movss xmm0, r4Right
  subss xmm0, r4Left
  movss xmm1, $CReal4(2.0)
  divss xmm1, xmm0
  movss [xax].DXMATRIX._11, xmm1
  movss xmm0, r4Left
  movss xmm1, xmm0
  addss xmm0, r4Right
  subss xmm1, r4Right
  divss xmm0, xmm1
  movss [xax].DXMATRIX._41, xmm0
  ;_22 = 2 / (t - b), _42 = (t + b) / (b - t)
  movss xmm0, r4Top
  subss xmm0, r4Bottom
  movss xmm1, $CReal4(2.0)
  divss xmm1, xmm0
  movss [xax].DXMATRIX._22, xmm1
  movss xmm0, r4Top
  addss xmm0, r4Bottom
  movss xmm1, r4Bottom
  subss xmm1, r4Top
  divss xmm0, xmm1
  movss [xax].DXMATRIX._42, xmm0
  ;_33 = 1 / (zf - zn), _43 = zn / (zn - zf)
  movss xmm0, r4Far
  subss xmm0, r4Near
  movss xmm1, DXM_ONE
  divss xmm1, xmm0
  movss [xax].DXMATRIX._33, xmm1
  movss xmm0, r4Near
  movss xmm1, xmm0
  subss xmm1, r4Far
  divss xmm0, xmm1
  movss [xax].DXMATRIX._43, xmm0
  ret
DXM_MatrixOrthoOffCenterLH endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixLookAtLH
; Purpose:    Build a left handed view matrix.
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2: -> DXVECTOR3 eye position.
;             Arg3: -> DXVECTOR3 point looked at.
;             Arg4: -> DXVECTOR3 up direction.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixLookAtLH proc uses xbx pOut:PDXMATRIX, pEye:ptr DXVECTOR3, pAt:ptr DXVECTOR3, \
                        pUp:ptr DXVECTOR3
  local XAxis:DXVECTOR3, YAxis:DXVECTOR3, ZAxis:DXVECTOR3

  invoke DXM_Vec3Subtract, addr ZAxis, pAt, pEye
  invoke DXM_Vec3Normalize, addr ZAxis, addr ZAxis
  invoke DXM_Vec3Cross, addr XAxis, pUp, addr ZAxis
  invoke DXM_Vec3Normalize, addr XAxis, addr XAxis
  invoke DXM_Vec3Cross, addr YAxis, addr ZAxis, addr XAxis
  mov xbx, pOut
  m2m [xbx].DXMATRIX._11, XAxis.x, eax
  m2m [xbx].DXMATRIX._21, XAxis.y, eax
  m2m [xbx].DXMATRIX._31, XAxis.z, eax
  m2m [xbx].DXMATRIX._12, YAxis.x, eax
  m2m [xbx].DXMATRIX._22, YAxis.y, eax
  m2m [xbx].DXMATRIX._32, YAxis.z, eax
  m2m [xbx].DXMATRIX._13, ZAxis.x, eax
  m2m [xbx].DXMATRIX._23, ZAxis.y, eax
  m2m [xbx].DXMATRIX._33, ZAxis.z, eax
  xor eax, eax
  mov [xbx].DXMATRIX._14, eax
  mov [xbx].DXMATRIX._24, eax
  mov [xbx].DXMATRIX._34, eax
  m2m [xbx].DXMATRIX._44, DXM_ONE, eax
  invoke DXM_Vec3Dot, addr XAxis, pEye
  xorps xmm1, xmm1
  subss xmm1, xmm0
  movss [xbx].DXMATRIX._41, xmm1
  invoke DXM_Vec3Dot, addr YAxis, pEye
  xorps xmm1, xmm1
  subss xmm1, xmm0
  movss [xbx].DXMATRIX._42, xmm1
  invoke DXM_Vec3Dot, addr ZAxis, pEye
  xorps xmm1, xmm1
  subss xmm1, xmm0
  movss [xbx].DXMATRIX._43, xmm1
  mov xax, xbx
  ret
DXM_MatrixLookAtLH endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixInverse
; Purpose:    Invert a matrix (Gauss-Jordan elimination with partial pivoting).
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2: -> Input DXMATRIX.
; Return:     xax -> Output DXMATRIX or NULL if the matrix is singular (output unchanged).

DXM_MatrixInverse proc uses xbx xdi xsi pOut:PDXMATRIX, pIn:PDXMATRIX
  local A[16]:REAL4, B[16]:REAL4, dCol:DWORD, dPivot:DWORD, XmmSave[8]:DWORD

  DXM_SaveXmm67
  ;A = copy of the input, B = identity
  mov xsi, pIn
  movups xmm0, [xsi + 00]
  movups xmm1, [xsi + 16]
  movups xmm2, [xsi + 32]
  movups xmm3, [xsi + 48]
  movups XMMWORD ptr A[00], xmm0
  movups XMMWORD ptr A[16], xmm1
  movups XMMWORD ptr A[32], xmm2
  movups XMMWORD ptr A[48], xmm3
  invoke DXM_MatrixIdentity, addr B
  lea xsi, A
  lea xdi, B

  mov dCol, 0
  .while dCol < 4
    ;Find the row with the largest absolute value in the column (rows dCol..3)
    mov ebx, dCol
    mov dPivot, ebx
    mov eax, ebx
    shl eax, 4                                          ;Row offset
    mov ecx, dCol
    lea xax, [xax + 4*xcx]
    movss xmm6, REAL4 ptr [xsi + xax]
    andps xmm6, XMMWORD ptr DXM_ABS_MASK
    inc ebx
    .while ebx < 4
      mov eax, ebx
      shl eax, 4
      lea xax, [xax + 4*xcx]
      movss xmm0, REAL4 ptr [xsi + xax]
      andps xmm0, XMMWORD ptr DXM_ABS_MASK
      comiss xmm0, xmm6
      .if !CARRY? && !ZERO?
        movss xmm6, xmm0
        mov dPivot, ebx
      .endif
      inc ebx
    .endw
    comiss xmm6, DXM_EPSILON
    .if CARRY?
      DXM_RestoreXmm67
      xor eax, eax                                      ;Singular
      ret
    .endif
    ;Swap the pivot row with row dCol in A and B
    mov eax, dPivot
    .if eax != dCol
      shl eax, 4
      mov ecx, dCol
      shl ecx, 4
      movups xmm0, [xsi + xax]
      movups xmm1, [xsi + xcx]
      movups [xsi + xax], xmm1
      movups [xsi + xcx], xmm0
      movups xmm0, [xdi + xax]
      movups xmm1, [xdi + xcx]
      movups [xdi + xax], xmm1
      movups [xdi + xcx], xmm0
    .endif
    ;Scale row dCol so that the pivot becomes 1
    mov ecx, dCol
    mov eax, ecx
    shl eax, 4
    lea xdx, [xax + 4*xcx]
    movss xmm0, DXM_ONE
    divss xmm0, REAL4 ptr [xsi + xdx]
    shufps xmm0, xmm0, 0
    movups xmm1, [xsi + xax]
    mulps xmm1, xmm0
    movups [xsi + xax], xmm1
    movups xmm2, [xdi + xax]
    mulps xmm2, xmm0
    movups [xdi + xax], xmm2                            ;xmm1, xmm2 = pivot rows
    ;Eliminate the column in all other rows
    xor ebx, ebx
    .while ebx < 4
      .if ebx != dCol
        mov edx, ebx
        shl edx, 4
        mov ecx, dCol
        lea xcx, [xdx + 4*xcx]
        movss xmm0, REAL4 ptr [xsi + xcx]
        shufps xmm0, xmm0, 0
        movaps xmm3, xmm1
        mulps xmm3, xmm0
        movups xmm4, [xsi + xdx]
        subps xmm4, xmm3
        movups [xsi + xdx], xmm4
        movaps xmm3, xmm2
        mulps xmm3, xmm0
        movups xmm4, [xdi + xdx]
        subps xmm4, xmm3
        movups [xdi + xdx], xmm4
      .endif
      inc ebx
    .endw
    inc dCol
  .endw
  mov xax, pOut
  movups xmm0, XMMWORD ptr B[00]
  movups xmm1, XMMWORD ptr B[16]
  movups xmm2, XMMWORD ptr B[32]
  movups xmm3, XMMWORD ptr B[48]
  movups [xax + 00], xmm0
  movups [xax + 16], xmm1
  movups [xax + 32], xmm2
  movups [xax + 48], xmm3
  DXM_RestoreXmm67
  ret
DXM_MatrixInverse endp

.const
align 16
DXM_ABS_MASK  DWORD   7FFFFFFFh, 7FFFFFFFh, 7FFFFFFFh, 7FFFFFFFh
.code

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3Subtract / DXM_Vec3Add
; Purpose:    Out = A - B / Out = A + B.
; Arguments:  Arg1: -> Output DXVECTOR3.
;             Arg2: -> DXVECTOR3 A.
;             Arg3: -> DXVECTOR3 B.
; Return:     xax -> Output DXVECTOR3.

DXM_Vec3Subtract proc pOut:ptr DXVECTOR3, pA:ptr DXVECTOR3, pB:ptr DXVECTOR3
  mov xcx, pA
  mov xdx, pB
  mov xax, pOut
  movss xmm0, [xcx].DXVECTOR3.x
  subss xmm0, [xdx].DXVECTOR3.x
  movss xmm1, [xcx].DXVECTOR3.y
  subss xmm1, [xdx].DXVECTOR3.y
  movss xmm2, [xcx].DXVECTOR3.z
  subss xmm2, [xdx].DXVECTOR3.z
  movss [xax].DXVECTOR3.x, xmm0
  movss [xax].DXVECTOR3.y, xmm1
  movss [xax].DXVECTOR3.z, xmm2
  ret
DXM_Vec3Subtract endp

DXM_Vec3Add proc pOut:ptr DXVECTOR3, pA:ptr DXVECTOR3, pB:ptr DXVECTOR3
  mov xcx, pA
  mov xdx, pB
  mov xax, pOut
  movss xmm0, [xcx].DXVECTOR3.x
  addss xmm0, [xdx].DXVECTOR3.x
  movss xmm1, [xcx].DXVECTOR3.y
  addss xmm1, [xdx].DXVECTOR3.y
  movss xmm2, [xcx].DXVECTOR3.z
  addss xmm2, [xdx].DXVECTOR3.z
  movss [xax].DXVECTOR3.x, xmm0
  movss [xax].DXVECTOR3.y, xmm1
  movss [xax].DXVECTOR3.z, xmm2
  ret
DXM_Vec3Add endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3Scale
; Purpose:    Out = V * s.
; Arguments:  Arg1: -> Output DXVECTOR3.
;             Arg2: -> DXVECTOR3.
;             Arg3: Scale factor.
; Return:     xax -> Output DXVECTOR3.

DXM_Vec3Scale proc pOut:ptr DXVECTOR3, pV:ptr DXVECTOR3, r4Scale:REAL4
  mov xcx, pV
  mov xax, pOut
  movss xmm3, r4Scale
  movss xmm0, [xcx].DXVECTOR3.x
  mulss xmm0, xmm3
  movss xmm1, [xcx].DXVECTOR3.y
  mulss xmm1, xmm3
  movss xmm2, [xcx].DXVECTOR3.z
  mulss xmm2, xmm3
  movss [xax].DXVECTOR3.x, xmm0
  movss [xax].DXVECTOR3.y, xmm1
  movss [xax].DXVECTOR3.z, xmm2
  ret
DXM_Vec3Scale endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3Dot
; Purpose:    Dot product of two vectors.
; Arguments:  Arg1: -> DXVECTOR3 A.
;             Arg2: -> DXVECTOR3 B.
; Return:     xmm0 = A . B (also in eax as REAL4 bits).

DXM_Vec3Dot proc pA:ptr DXVECTOR3, pB:ptr DXVECTOR3
  mov xcx, pA
  mov xdx, pB
  movss xmm0, [xcx].DXVECTOR3.x
  mulss xmm0, [xdx].DXVECTOR3.x
  movss xmm1, [xcx].DXVECTOR3.y
  mulss xmm1, [xdx].DXVECTOR3.y
  addss xmm0, xmm1
  movss xmm1, [xcx].DXVECTOR3.z
  mulss xmm1, [xdx].DXVECTOR3.z
  addss xmm0, xmm1
  movd eax, xmm0
  ret
DXM_Vec3Dot endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3Cross
; Purpose:    Cross product Out = A x B.
; Arguments:  Arg1: -> Output DXVECTOR3.
;             Arg2: -> DXVECTOR3 A.
;             Arg3: -> DXVECTOR3 B.
; Return:     xax -> Output DXVECTOR3.

DXM_Vec3Cross proc pOut:ptr DXVECTOR3, pA:ptr DXVECTOR3, pB:ptr DXVECTOR3
  mov xcx, pA
  mov xdx, pB
  mov xax, pOut
  ;x = Ay*Bz - Az*By
  movss xmm0, [xcx].DXVECTOR3.y
  mulss xmm0, [xdx].DXVECTOR3.z
  movss xmm3, [xcx].DXVECTOR3.z
  mulss xmm3, [xdx].DXVECTOR3.y
  subss xmm0, xmm3
  ;y = Az*Bx - Ax*Bz
  movss xmm1, [xcx].DXVECTOR3.z
  mulss xmm1, [xdx].DXVECTOR3.x
  movss xmm3, [xcx].DXVECTOR3.x
  mulss xmm3, [xdx].DXVECTOR3.z
  subss xmm1, xmm3
  ;z = Ax*By - Ay*Bx
  movss xmm2, [xcx].DXVECTOR3.x
  mulss xmm2, [xdx].DXVECTOR3.y
  movss xmm3, [xcx].DXVECTOR3.y
  mulss xmm3, [xdx].DXVECTOR3.x
  subss xmm2, xmm3
  movss [xax].DXVECTOR3.x, xmm0
  movss [xax].DXVECTOR3.y, xmm1
  movss [xax].DXVECTOR3.z, xmm2
  ret
DXM_Vec3Cross endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3Length
; Purpose:    Length of a vector.
; Arguments:  Arg1: -> DXVECTOR3.
; Return:     xmm0 = Length (also in eax as REAL4 bits).

DXM_Vec3Length proc pV:ptr DXVECTOR3
  invoke DXM_Vec3Dot, pV, pV
  sqrtss xmm0, xmm0
  movd eax, xmm0
  ret
DXM_Vec3Length endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3Normalize
; Purpose:    Normalize a vector. A zero vector stays zero.
; Arguments:  Arg1: -> Output DXVECTOR3.
;             Arg2: -> Input DXVECTOR3.
; Return:     xax -> Output DXVECTOR3.

DXM_Vec3Normalize proc pOut:ptr DXVECTOR3, pV:ptr DXVECTOR3
  invoke DXM_Vec3Dot, pV, pV
  mov xcx, pV
  mov xax, pOut
  comiss xmm0, DXM_EPSILON
  .if CARRY?
    xor edx, edx
    mov [xax].DXVECTOR3.x, edx
    mov [xax].DXVECTOR3.y, edx
    mov [xax].DXVECTOR3.z, edx
  .else
    sqrtss xmm0, xmm0
    movss xmm3, DXM_ONE
    divss xmm3, xmm0
    movss xmm0, [xcx].DXVECTOR3.x
    mulss xmm0, xmm3
    movss xmm1, [xcx].DXVECTOR3.y
    mulss xmm1, xmm3
    movss xmm2, [xcx].DXVECTOR3.z
    mulss xmm2, xmm3
    movss [xax].DXVECTOR3.x, xmm0
    movss [xax].DXVECTOR3.y, xmm1
    movss [xax].DXVECTOR3.z, xmm2
  .endif
  ret
DXM_Vec3Normalize endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3TransformCoord / DXM_Vec3TransformNormal
; Purpose:    Transform a point (w = 1, result divided by w) or a direction (w = 0) by a matrix.
; Arguments:  Arg1: -> Output DXVECTOR3.
;             Arg2: -> Input DXVECTOR3.
;             Arg3: -> DXMATRIX.
; Return:     xax -> Output DXVECTOR3.

DXM_Vec3TransformCoord proc pOut:ptr DXVECTOR3, pV:ptr DXVECTOR3, pM:PDXMATRIX
  mov xcx, pV
  mov xdx, pM
  movss xmm0, [xcx].DXVECTOR3.x
  shufps xmm0, xmm0, 0
  movups xmm4, [xdx + 00]
  mulps xmm0, xmm4
  movss xmm1, [xcx].DXVECTOR3.y
  shufps xmm1, xmm1, 0
  movups xmm4, [xdx + 16]
  mulps xmm1, xmm4
  addps xmm0, xmm1
  movss xmm1, [xcx].DXVECTOR3.z
  shufps xmm1, xmm1, 0
  movups xmm4, [xdx + 32]
  mulps xmm1, xmm4
  addps xmm0, xmm1
  movups xmm4, [xdx + 48]
  addps xmm0, xmm4                                      ;x y z w
  movaps xmm1, xmm0
  shufps xmm1, xmm1, 0FFh                               ;w w w w
  divps xmm0, xmm1
  mov xax, pOut
  movss [xax].DXVECTOR3.x, xmm0
  shufps xmm0, xmm0, 039h
  movss [xax].DXVECTOR3.y, xmm0
  shufps xmm0, xmm0, 039h
  movss [xax].DXVECTOR3.z, xmm0
  ret
DXM_Vec3TransformCoord endp

DXM_Vec3TransformNormal proc pOut:ptr DXVECTOR3, pV:ptr DXVECTOR3, pM:PDXMATRIX
  mov xcx, pV
  mov xdx, pM
  movss xmm0, [xcx].DXVECTOR3.x
  shufps xmm0, xmm0, 0
  movups xmm4, [xdx + 00]
  mulps xmm0, xmm4
  movss xmm1, [xcx].DXVECTOR3.y
  shufps xmm1, xmm1, 0
  movups xmm4, [xdx + 16]
  mulps xmm1, xmm4
  addps xmm0, xmm1
  movss xmm1, [xcx].DXVECTOR3.z
  shufps xmm1, xmm1, 0
  movups xmm4, [xdx + 32]
  mulps xmm1, xmm4
  addps xmm0, xmm1
  mov xax, pOut
  movss [xax].DXVECTOR3.x, xmm0
  shufps xmm0, xmm0, 039h
  movss [xax].DXVECTOR3.y, xmm0
  shufps xmm0, xmm0, 039h
  movss [xax].DXVECTOR3.z, xmm0
  ret
DXM_Vec3TransformNormal endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_QuaternionNormalize
; Purpose:    Normalize a quaternion. A zero quaternion becomes the identity (0, 0, 0, 1).
; Arguments:  Arg1: -> Output DXQUATERNION.
;             Arg2: -> Input DXQUATERNION.
; Return:     xax -> Output DXQUATERNION.

DXM_QuaternionNormalize proc pOut:ptr DXQUATERNION, pQ:ptr DXQUATERNION
  mov xcx, pQ
  mov xax, pOut
  movups xmm0, [xcx]
  movaps xmm1, xmm0
  mulps xmm1, xmm1
  movaps xmm2, xmm1
  shufps xmm2, xmm2, 04Eh                               ;z w x y
  addps xmm1, xmm2
  movaps xmm2, xmm1
  shufps xmm2, xmm2, 0B1h                               ;y x w z
  addps xmm1, xmm2                                      ;Sum of squares in all lanes
  comiss xmm1, DXM_EPSILON
  .if CARRY?
    xor ecx, ecx
    mov [xax].DXVECTOR4.x, ecx
    mov [xax].DXVECTOR4.y, ecx
    mov [xax].DXVECTOR4.z, ecx
    m2m [xax].DXVECTOR4.w, DXM_ONE, ecx
  .else
    sqrtps xmm1, xmm1
    divps xmm0, xmm1
    movups [xax], xmm0
  .endif
  ret
DXM_QuaternionNormalize endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_QuaternionRotationMatrix
; Purpose:    Quaternion of the rotation part of a matrix (the 3x3 part must be orthonormal).
;             The inverse of the D3DX matrix of a quaternion (D3DXMatrixRotationQuaternion).
; Arguments:  Arg1: -> Output DXQUATERNION.
;             Arg2: -> DXMATRIX.
; Return:     xax -> Output DXQUATERNION.

DXM_QuaternionRotationMatrix proc pOut:ptr DXQUATERNION, pM:PDXMATRIX
  mov xdx, pM
  mov xax, pOut
  movss xmm0, [xdx].DXMATRIX._11
  movss xmm1, [xdx].DXMATRIX._22
  movss xmm2, [xdx].DXMATRIX._33
  movss xmm3, xmm0
  addss xmm3, xmm1
  addss xmm3, xmm2                                      ;Trace
  xorps xmm4, xmm4
  comiss xmm3, xmm4
  jbe @@NoTrace
  addss xmm3, DXM_ONE
  sqrtss xmm3, xmm3                                     ;2w
  movss xmm4, DXM_HALF
  mulss xmm4, xmm3
  movss [xax].DXVECTOR4.w, xmm4
  movss xmm4, DXM_HALF
  divss xmm4, xmm3                                      ;1 / 4w
  movss xmm0, [xdx].DXMATRIX._23
  subss xmm0, [xdx].DXMATRIX._32
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.x, xmm0
  movss xmm0, [xdx].DXMATRIX._31
  subss xmm0, [xdx].DXMATRIX._13
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.y, xmm0
  movss xmm0, [xdx].DXMATRIX._12
  subss xmm0, [xdx].DXMATRIX._21
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.z, xmm0
  ret

@@NoTrace:
  comiss xmm0, xmm1
  jb @@NoX
  comiss xmm0, xmm2
  jb @@IsZ
  ;_11 is the largest diagonal element
  movss xmm3, DXM_ONE
  addss xmm3, xmm0
  subss xmm3, xmm1
  subss xmm3, xmm2
  sqrtss xmm3, xmm3                                     ;2x
  movss xmm4, DXM_HALF
  mulss xmm4, xmm3
  movss [xax].DXVECTOR4.x, xmm4
  movss xmm4, DXM_HALF
  divss xmm4, xmm3                                      ;1 / 4x
  movss xmm0, [xdx].DXMATRIX._12
  addss xmm0, [xdx].DXMATRIX._21
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.y, xmm0
  movss xmm0, [xdx].DXMATRIX._13
  addss xmm0, [xdx].DXMATRIX._31
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.z, xmm0
  movss xmm0, [xdx].DXMATRIX._23
  subss xmm0, [xdx].DXMATRIX._32
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.w, xmm0
  ret

@@NoX:
  comiss xmm1, xmm2
  jb @@IsZ
  ;_22 is the largest diagonal element
  movss xmm3, DXM_ONE
  addss xmm3, xmm1
  subss xmm3, xmm0
  subss xmm3, xmm2
  sqrtss xmm3, xmm3                                     ;2y
  movss xmm4, DXM_HALF
  mulss xmm4, xmm3
  movss [xax].DXVECTOR4.y, xmm4
  movss xmm4, DXM_HALF
  divss xmm4, xmm3                                      ;1 / 4y
  movss xmm0, [xdx].DXMATRIX._12
  addss xmm0, [xdx].DXMATRIX._21
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.x, xmm0
  movss xmm0, [xdx].DXMATRIX._23
  addss xmm0, [xdx].DXMATRIX._32
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.z, xmm0
  movss xmm0, [xdx].DXMATRIX._31
  subss xmm0, [xdx].DXMATRIX._13
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.w, xmm0
  ret

@@IsZ:
  ;_33 is the largest diagonal element
  movss xmm3, DXM_ONE
  addss xmm3, xmm2
  subss xmm3, xmm0
  subss xmm3, xmm1
  sqrtss xmm3, xmm3                                     ;2z
  movss xmm4, DXM_HALF
  mulss xmm4, xmm3
  movss [xax].DXVECTOR4.z, xmm4
  movss xmm4, DXM_HALF
  divss xmm4, xmm3                                      ;1 / 4z
  movss xmm0, [xdx].DXMATRIX._13
  addss xmm0, [xdx].DXMATRIX._31
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.x, xmm0
  movss xmm0, [xdx].DXMATRIX._23
  addss xmm0, [xdx].DXMATRIX._32
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.y, xmm0
  movss xmm0, [xdx].DXMATRIX._12
  subss xmm0, [xdx].DXMATRIX._21
  mulss xmm0, xmm4
  movss [xax].DXVECTOR4.w, xmm0
  ret
DXM_QuaternionRotationMatrix endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixSRT
; Purpose:    Build scaling * rotation * translation (D3DXMatrixTransformation without centers).
; Arguments:  Arg1: -> Output DXMATRIX.
;             Arg2: -> Scaling DXVECTOR3.
;             Arg3: -> Rotation DXQUATERNION (normalized).
;             Arg4: -> Translation DXVECTOR3.
; Return:     xax -> Output DXMATRIX.

DXM_MatrixSRT proc pOut:PDXMATRIX, pS:ptr DXVECTOR3, pQ:ptr DXQUATERNION, pT:ptr DXVECTOR3
  local r4XX:REAL4, r4YY:REAL4, r4ZZ:REAL4, r4XY:REAL4, r4XZ:REAL4, r4YZ:REAL4
  local r4WX:REAL4, r4WY:REAL4, r4WZ:REAL4

  mov xcx, pQ
  movss xmm0, [xcx].DXVECTOR4.x
  addss xmm0, xmm0                                      ;2x
  movss xmm1, [xcx].DXVECTOR4.y
  addss xmm1, xmm1                                      ;2y
  movss xmm2, [xcx].DXVECTOR4.z
  addss xmm2, xmm2                                      ;2z
  movss xmm3, [xcx].DXVECTOR4.x
  movss xmm4, xmm3
  mulss xmm4, xmm0
  movss r4XX, xmm4
  movss xmm4, xmm3
  mulss xmm4, xmm1
  movss r4XY, xmm4
  mulss xmm3, xmm2
  movss r4XZ, xmm3
  movss xmm3, [xcx].DXVECTOR4.y
  movss xmm4, xmm3
  mulss xmm4, xmm1
  movss r4YY, xmm4
  mulss xmm3, xmm2
  movss r4YZ, xmm3
  movss xmm3, [xcx].DXVECTOR4.z
  mulss xmm3, xmm2
  movss r4ZZ, xmm3
  movss xmm3, [xcx].DXVECTOR4.w
  movss xmm4, xmm3
  mulss xmm4, xmm0
  movss r4WX, xmm4
  movss xmm4, xmm3
  mulss xmm4, xmm1
  movss r4WY, xmm4
  mulss xmm3, xmm2
  movss r4WZ, xmm3

  mov xax, pOut
  mov xdx, pS
  movss xmm5, DXM_ONE
  xor ecx, ecx
  ;Row 1
  movss xmm0, xmm5
  subss xmm0, r4YY
  subss xmm0, r4ZZ
  mulss xmm0, [xdx].DXVECTOR3.x
  movss [xax].DXMATRIX._11, xmm0
  movss xmm0, r4XY
  addss xmm0, r4WZ
  mulss xmm0, [xdx].DXVECTOR3.x
  movss [xax].DXMATRIX._12, xmm0
  movss xmm0, r4XZ
  subss xmm0, r4WY
  mulss xmm0, [xdx].DXVECTOR3.x
  movss [xax].DXMATRIX._13, xmm0
  mov [xax].DXMATRIX._14, ecx
  ;Row 2
  movss xmm0, r4XY
  subss xmm0, r4WZ
  mulss xmm0, [xdx].DXVECTOR3.y
  movss [xax].DXMATRIX._21, xmm0
  movss xmm0, xmm5
  subss xmm0, r4XX
  subss xmm0, r4ZZ
  mulss xmm0, [xdx].DXVECTOR3.y
  movss [xax].DXMATRIX._22, xmm0
  movss xmm0, r4YZ
  addss xmm0, r4WX
  mulss xmm0, [xdx].DXVECTOR3.y
  movss [xax].DXMATRIX._23, xmm0
  mov [xax].DXMATRIX._24, ecx
  ;Row 3
  movss xmm0, r4XZ
  addss xmm0, r4WY
  mulss xmm0, [xdx].DXVECTOR3.z
  movss [xax].DXMATRIX._31, xmm0
  movss xmm0, r4YZ
  subss xmm0, r4WX
  mulss xmm0, [xdx].DXVECTOR3.z
  movss [xax].DXMATRIX._32, xmm0
  movss xmm0, xmm5
  subss xmm0, r4XX
  subss xmm0, r4YY
  mulss xmm0, [xdx].DXVECTOR3.z
  movss [xax].DXMATRIX._33, xmm0
  mov [xax].DXMATRIX._34, ecx
  ;Row 4
  mov xdx, pT
  m2m [xax].DXMATRIX._41, [xdx].DXVECTOR3.x, ecx
  m2m [xax].DXMATRIX._42, [xdx].DXVECTOR3.y, ecx
  m2m [xax].DXMATRIX._43, [xdx].DXVECTOR3.z, ecx
  movss [xax].DXMATRIX._44, xmm5
  ret
DXM_MatrixSRT endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixDecompose
; Purpose:    Split a scaling * rotation * translation matrix into its parts (D3DXMatrixDecompose).
;             A mirroring matrix gets a negative x scaling.
; Arguments:  Arg1: -> Output scaling DXVECTOR3.
;             Arg2: -> Output rotation DXQUATERNION.
;             Arg3: -> Output translation DXVECTOR3.
;             Arg4: -> DXMATRIX.
; Return:     Nothing.

DXM_MatrixDecompose proc uses xbx xdi pS:ptr DXVECTOR3, pQ:ptr DXQUATERNION, pT:ptr DXVECTOR3, \
                         pM:PDXMATRIX
  local mR:DXMATRIX, vCross:DXVECTOR3

  mov xbx, pM
  mov xdi, pT
  m2m [xdi].DXVECTOR3.x, [xbx].DXMATRIX._41, eax
  m2m [xdi].DXVECTOR3.y, [xbx].DXMATRIX._42, eax
  m2m [xdi].DXVECTOR3.z, [xbx].DXMATRIX._43, eax

  invoke MemClone, addr mR, xbx, sizeof DXMATRIX
  mov xdi, pS
  invoke DXM_Vec3Length, addr mR._11
  movss [xdi].DXVECTOR3.x, xmm0
  invoke DXM_Vec3Normalize, addr mR._11, addr mR._11
  invoke DXM_Vec3Length, addr mR._21
  movss [xdi].DXVECTOR3.y, xmm0
  invoke DXM_Vec3Normalize, addr mR._21, addr mR._21
  invoke DXM_Vec3Length, addr mR._31
  movss [xdi].DXVECTOR3.z, xmm0
  invoke DXM_Vec3Normalize, addr mR._31, addr mR._31

  ;Mirroring: negative determinant
  invoke DXM_Vec3Cross, addr vCross, addr mR._21, addr mR._31
  invoke DXM_Vec3Dot, addr vCross, addr mR._11
  xorps xmm1, xmm1
  comiss xmm0, xmm1
  .if CARRY?
    mov eax, 80000000h
    xor DWORD ptr [xdi].DXVECTOR3.x, eax
    xor DWORD ptr mR._11, eax
    xor DWORD ptr mR._12, eax
    xor DWORD ptr mR._13, eax
  .endif
  invoke DXM_QuaternionRotationMatrix, pQ, addr mR
  ret
DXM_MatrixDecompose endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_RandFloat
; Purpose:    Linear congruential random number generator.
; Arguments:  None.
; Return:     xmm0 = Random number in [0, 1).

DXM_RandFloat proc
  imul eax, DXM_dRandSeed, 1664525
  add eax, 1013904223
  mov DXM_dRandSeed, eax
  shr eax, 9                                            ;23 bit mantissa
  or eax, 3F800000h                                     ;[1, 2)
  movd xmm0, eax
  subss xmm0, $CReal4(1.0)
  ret
DXM_RandFloat endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_RandRange
; Purpose:    Random number in a range.
; Arguments:  Arg1: Lower bound.
;             Arg2: Upper bound.
; Return:     xmm0 = Random number in [Lower, Upper).

DXM_RandRange proc r4Lo:REAL4, r4Hi:REAL4
  invoke DXM_RandFloat
  movss xmm1, r4Hi
  subss xmm1, r4Lo
  mulss xmm0, xmm1
  addss xmm0, r4Lo
  ret
DXM_RandRange endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_RandUnit
; Purpose:    Random direction (uniform on the unit sphere).
; Arguments:  Arg1: -> DXVECTOR3 result.
; Return:     Nothing.

DXM_RandUnit proc uses xbx pOut:POINTER
  local v:DXVECTOR3

  .repeat
    invoke DXM_RandRange, $CReal4(-1.0), $CReal4(1.0)
    movss v.x, xmm0
    invoke DXM_RandRange, $CReal4(-1.0), $CReal4(1.0)
    movss v.y, xmm0
    invoke DXM_RandRange, $CReal4(-1.0), $CReal4(1.0)
    movss v.z, xmm0
    lea xax, v
    DXM_V3Load xmm0, xmm5, xax
    DXM_Dot3 xmm1, xmm0, xmm0, xmm5
    comiss xmm1, $CReal4(1.0)
    .continue .if !CARRY?                               ;Outside the sphere
    comiss xmm1, $CReal4(0.01)
  .until !CARRY?                                        ;Not too close to the center
  sqrtss xmm1, xmm1
  movss xmm2, $CReal4(1.0)
  divss xmm2, xmm1
  DXM_Splat xmm2
  mulps xmm0, xmm2
  mov xax, pOut
  DXM_V3Store xax, 0, xmm0, xmm5
  ret
DXM_RandUnit endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3MulAdd
; Purpose:    Out = A + B * s.
; Arguments:  Arg1: -> DXVECTOR3 result (may be A or B).
;             Arg2: -> DXVECTOR3 A.
;             Arg3: -> DXVECTOR3 B.
;             Arg4: s.
; Return:     Nothing.

DXM_Vec3MulAdd proc pOut:POINTER, pA:POINTER, pB:POINTER, r4S:REAL4
  mov xax, pA
  DXM_V3Load xmm0, xmm5, xax
  mov xax, pB
  DXM_V3Load xmm1, xmm5, xax
  movss xmm2, r4S
  DXM_Splat xmm2
  mulps xmm1, xmm2
  addps xmm0, xmm1
  mov xax, pOut
  DXM_V3Store xax, 0, xmm0, xmm5
  ret
DXM_Vec3MulAdd endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3Distance
; Purpose:    Distance between two points.
; Arguments:  Arg1: -> DXVECTOR3 A.
;             Arg2: -> DXVECTOR3 B.
; Return:     xmm0 = Distance.

DXM_Vec3Distance proc pA:ptr DXVECTOR3, pB:ptr DXVECTOR3
  mov xax, pA
  DXM_V3Load xmm0, xmm5, xax
  mov xax, pB
  DXM_V3Load xmm1, xmm5, xax
  subps xmm0, xmm1
  DXM_Dot3 xmm1, xmm0, xmm0, xmm5
  sqrtss xmm0, xmm1
  ret
DXM_Vec3Distance endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_Vec3SafeNormalize
; Purpose:    Normalize a vector; a vector of almost zero length becomes the fallback vector.
; Arguments:  Arg1: -> DXVECTOR3 result (may be the input).
;             Arg2: -> DXVECTOR3 input.
;             Arg3: -> DXVECTOR3 fallback.
; Return:     xmm0 = Length of the input.

DXM_Vec3SafeNormalize proc pOut:POINTER, pIn:POINTER, pFallback:POINTER
  mov xax, pIn
  DXM_V3Load xmm0, xmm5, xax
  DXM_Dot3 xmm1, xmm0, xmm0, xmm5
  sqrtss xmm1, xmm1
  comiss xmm1, $CReal4(1.0e-6)
  .if CARRY?
    mov xax, pFallback
    DXM_V3Load xmm0, xmm5, xax
  .else
    movss xmm2, $CReal4(1.0)
    divss xmm2, xmm1
    DXM_Splat xmm2
    mulps xmm0, xmm2
  .endif
  mov xax, pOut
  DXM_V3Store xax, 0, xmm0, xmm5
  movss xmm0, xmm1
  ret
DXM_Vec3SafeNormalize endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_SegmentHitsSphere
; Purpose:    Test if the segment P0 - P1 comes closer to the center C than R.
; Arguments:  Arg1: -> DXVECTOR3 P0.
;             Arg2: -> DXVECTOR3 P1.
;             Arg3: -> DXVECTOR3 C.
;             Arg4: Radius R.
; Return:     eax = TRUE if it hits.

DXM_SegmentHitsSphere proc pP0:POINTER, pP1:POINTER, pC:POINTER, r4R:REAL4
  mov xax, pP0
  DXM_V3Load xmm0, xmm5, xax
  mov xax, pP1
  DXM_V3Load xmm1, xmm5, xax
  subps xmm1, xmm0                                      ;d = P1 - P0
  mov xax, pC
  DXM_V3Load xmm2, xmm5, xax
  subps xmm2, xmm0                                      ;m = C - P0
  DXM_Dot3 xmm3, xmm2, xmm1, xmm5                           ;m.d
  DXM_Dot3 xmm4, xmm1, xmm1, xmm5                           ;d.d
  xorps xmm0, xmm0                                      ;t = 0
  comiss xmm4, $CReal4(1.0e-8)
  .if !CARRY?
    divss xmm3, xmm4
    maxss xmm3, xmm0
    minss xmm3, $CReal4(1.0)
    movss xmm0, xmm3
  .endif
  DXM_Splat xmm0
  mulps xmm1, xmm0
  subps xmm2, xmm1                                      ;C - closest point
  DXM_Dot3 xmm3, xmm2, xmm2, xmm5
  movss xmm4, r4R
  mulss xmm4, xmm4
  xor eax, eax
  comiss xmm3, xmm4
  .if CARRY?
    mov eax, TRUE
  .endif
  ret
DXM_SegmentHitsSphere endp

; --------------------------------------------------------------------------------------------------
; Procedure:  DXM_MatrixOrthoNormalize
; Purpose:    Make the rotation rows of a matrix orthonormal again (row 2, forward, is kept).
; Arguments:  Arg1: -> DXMATRIX.
; Return:     Nothing.

DXM_MatrixOrthoNormalize proc uses xbx pMatrix:PDXMATRIX
  mov xbx, pMatrix
  invoke DXM_Vec3Normalize, addr [xbx + 32], addr [xbx + 32]
  invoke DXM_Vec3Cross, xbx, addr [xbx + 16], addr [xbx + 32]   ;Right = Up x Forward
  invoke DXM_Vec3Normalize, xbx, xbx
  invoke DXM_Vec3Cross, addr [xbx + 16], addr [xbx + 32], xbx   ;Up = Forward x Right
  ret
DXM_MatrixOrthoNormalize endp
