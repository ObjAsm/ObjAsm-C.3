; ==================================================================================================
; Title:      D3D11Camera.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm camera of the Direct3D 11 demos.
; Notes:      Version C.1.0, December 2026
;               - Successor of D3D_Camera (ObjAsm32, G. Friedrich and Homer). D3D11 has no
;                 transform state, so the camera only computes mView, mProjection and their
;                 product mViewProj. The demo puts them into its constant buffers.
;               - The orientation is kept as three orthonormal axes (vRight, vUp, vLook) instead
;                 of a quaternion. Pitch, Yaw and Roll turn the camera around its own axes.
;               - Camera physics like D3D_Camera: an acceleration accelerates the camera while
;                 the CAM_xxx_ACTING flag is set (the demo sets it for each frame a key is held).
;                 Without it, the camera slows down with a constant deceleration 1 / r4xxxInvFric
;                 until it stops. Velocities and accelerations are given in camera axes:
;                   vLinVel, vLinAcc:   x = right, y = up, z = forward (units / s, units / s^2)
;                   vRotVel, vRotAcc:   x = pitch, y = yaw, z = roll   (rad / s, rad / s^2)
;               - IsSphereVisible tests a bounding sphere against the view frustum.
;               - Requires DXMath.inc.
; ==================================================================================================


CAM_VIEW_CHANGED    equ   BIT00
CAM_LIN_MOVING      equ   BIT02
CAM_ROT_MOVING      equ   BIT03
CAM_LIN_ACTING      equ   BIT04
CAM_ROT_ACTING      equ   BIT05

DXPLANE typedef DXVECTOR4                               ;a*x + b*y + c*z + d = 0

; --------------------------------------------------------------------------------------------------
; Object:     D3D11Camera
; Purpose:    Camera with view and projection matrices, physics and frustum culling.

Object D3D11Camera,, Primer
  VirtualMethod     BuildView
  VirtualMethod     Integrate,        POINTER, POINTER, REAL4, REAL4, DWORD, DWORD
  VirtualMethod     IsSphereVisible,  POINTER
  VirtualMethod     LookAtPoint,      POINTER, POINTER, POINTER
  VirtualMethod     Move,             POINTER
  VirtualMethod     MoveLocal,        POINTER
  VirtualMethod     MoveTo,           POINTER
  VirtualMethod     Pitch,            REAL4
  VirtualMethod     Roll,             REAL4
  VirtualMethod     Rotate,           POINTER, REAL4
  VirtualMethod     SetProjection,    DWORD, DWORD
  VirtualMethod     Update,           REAL4
  VirtualMethod     Yaw,              REAL4

  DefineVariable    mView,            DXMATRIX,   {1.0,0.0,0.0,0.0, 0.0,1.0,0.0,0.0, 0.0,0.0,1.0,0.0, 0.0,0.0,0.0,1.0}
  DefineVariable    mProjection,      DXMATRIX,   {1.0,0.0,0.0,0.0, 0.0,1.0,0.0,0.0, 0.0,0.0,1.0,0.0, 0.0,0.0,0.0,1.0}
  DefineVariable    mViewProj,        DXMATRIX,   {1.0,0.0,0.0,0.0, 0.0,1.0,0.0,0.0, 0.0,0.0,1.0,0.0, 0.0,0.0,0.0,1.0}

  DefineVariable    vPosition,        DXVECTOR3,  {0.0, 0.0, 0.0}   ;Eye position
  DefineVariable    vRight,           DXVECTOR3,  {1.0, 0.0, 0.0}   ;Camera axes in world space
  DefineVariable    vUp,              DXVECTOR3,  {0.0, 1.0, 0.0}
  DefineVariable    vLook,            DXVECTOR3,  {0.0, 0.0, 1.0}

  DefineVariable    vLinVel,          DXVECTOR3,  {0.0, 0.0, 0.0}
  DefineVariable    vLinAcc,          DXVECTOR3,  {0.0, 0.0, 0.0}
  DefineVariable    r4LinInvFric,     REAL4,      0.2               ;Small => stops faster
  DefineVariable    vRotVel,          DXVECTOR3,  {0.0, 0.0, 0.0}
  DefineVariable    vRotAcc,          DXVECTOR3,  {0.0, 0.0, 0.0}
  DefineVariable    r4RotInvFric,     REAL4,      0.5

  DefineVariable    r4FOV,            REAL4,      1.570796326       ;Vertical field of view (Pi/2)
  DefineVariable    r4ZNear,          REAL4,      0.1               ;Front clipping plane
  DefineVariable    r4ZFar,           REAL4,      100.0             ;Back clipping plane
  DefineVariable    dWidth,           DWORD,      0
  DefineVariable    dHeight,          DWORD,      0
  DefineVariable    dFlags,           DWORD,      CAM_VIEW_CHANGED

  ;Frustum planes, normals point inwards: left, right, bottom, top, near, far
  DefineVariable    Planes,           DXPLANE,    6 dup({})
ObjectEnd


.code
; ==================================================================================================
;    D3D11Camera implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.BuildView
; Purpose:    Build mView and mViewProj from the position and the axes and update the frustum.
; Arguments:  None.
; Return:     Nothing.

;Plane from two columns of mViewProj: Plane = Col1 + Sign * Col2 (Col2 = 0: Plane = Col1)
CAM_PLANE macro Index:req, Col1:req, Op, Col2
  for Row, <1, 2, 3, 4>
    fld [xsi].mViewProj._&Row&&Col1&
    ifnb <Col2>
      Op [xsi].mViewProj._&Row&&Col2&
    endif
    fstp REAL4 ptr [xsi].Planes[Index*sizeof DXPLANE + (Row - 1)*sizeof REAL4]
  endm
  ;Normalize with the length of the normal
  invoke DXM_Vec3Length, addr [xsi].Planes[Index*sizeof DXPLANE]
  movss r4Len, xmm0
  fld1
  fdiv r4Len
  for Row, <0, 1, 2, 3>
    fld REAL4 ptr [xsi].Planes[Index*sizeof DXPLANE + Row*sizeof REAL4]
    fmul st(0), st(1)
    fstp REAL4 ptr [xsi].Planes[Index*sizeof DXPLANE + Row*sizeof REAL4]
  endm
  fstp st(0)
endm

Method D3D11Camera.BuildView, uses xsi
  local r4Len:REAL4

  SetObject xsi
  m2m [xsi].mView._11, [xsi].vRight.x, eax
  m2m [xsi].mView._21, [xsi].vRight.y, eax
  m2m [xsi].mView._31, [xsi].vRight.z, eax
  m2m [xsi].mView._12, [xsi].vUp.x, eax
  m2m [xsi].mView._22, [xsi].vUp.y, eax
  m2m [xsi].mView._32, [xsi].vUp.z, eax
  m2m [xsi].mView._13, [xsi].vLook.x, eax
  m2m [xsi].mView._23, [xsi].vLook.y, eax
  m2m [xsi].mView._33, [xsi].vLook.z, eax
  xor eax, eax
  mov [xsi].mView._14, eax
  mov [xsi].mView._24, eax
  mov [xsi].mView._34, eax
  m2m [xsi].mView._44, DXM_ONE, eax
  ;Translation: -Position projected on the axes
  invoke DXM_Vec3Dot, addr [xsi].vPosition, addr [xsi].vRight
  xorps xmm1, xmm1
  subss xmm1, xmm0
  movss [xsi].mView._41, xmm1
  invoke DXM_Vec3Dot, addr [xsi].vPosition, addr [xsi].vUp
  xorps xmm1, xmm1
  subss xmm1, xmm0
  movss [xsi].mView._42, xmm1
  invoke DXM_Vec3Dot, addr [xsi].vPosition, addr [xsi].vLook
  xorps xmm1, xmm1
  subss xmm1, xmm0
  movss [xsi].mView._43, xmm1

  invoke DXM_MatrixMultiply, addr [xsi].mViewProj, addr [xsi].mView, addr [xsi].mProjection
  CAM_PLANE 0, 4, fadd, 1                               ;Left
  CAM_PLANE 1, 4, fsub, 1                               ;Right
  CAM_PLANE 2, 4, fadd, 2                               ;Bottom
  CAM_PLANE 3, 4, fsub, 2                               ;Top
  CAM_PLANE 4, 3                                        ;Near (D3D: 0 <= z)
  CAM_PLANE 5, 4, fsub, 3                               ;Far
  and [xsi].dFlags, not CAM_VIEW_CHANGED
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.Integrate
; Purpose:    Update a velocity: accelerate while acting, otherwise slow down until it stops.
; Arguments:  Arg1: -> Velocity DXVECTOR3.
;             Arg2: -> Acceleration DXVECTOR3.
;             Arg3: Elapsed time in seconds.
;             Arg4: Inverse friction (1 / deceleration).
;             Arg5: CAM_xxx_ACTING flag.
;             Arg6: CAM_xxx_MOVING flag.
; Return:     eax = TRUE if the velocity is not zero.

Method D3D11Camera.Integrate, uses xbx xsi, pVel:POINTER, pAcc:POINTER, r4Dt:REAL4, \
                                            r4InvFric:REAL4, dActing:DWORD, dMoving:DWORD
  local vDelta:DXVECTOR3, r4Speed:REAL4

  SetObject xsi
  mov ebx, dActing
  .if [xsi].dFlags & ebx
    not ebx
    and [xsi].dFlags, ebx                               ;Must be set again for the next frame
    mov eax, dMoving
    or [xsi].dFlags, eax
    invoke DXM_Vec3Scale, addr vDelta, pAcc, r4Dt
    invoke DXM_Vec3Add, pVel, pVel, addr vDelta
    mov eax, TRUE
  .else
    mov ebx, dMoving
    .if [xsi].dFlags & ebx
      invoke DXM_Vec3Length, pVel
      movss r4Speed, xmm0
      movss xmm1, r4Dt
      divss xmm1, r4InvFric                             ;Speed loss in this frame
      comiss xmm0, xmm1
      .if CARRY? || ZERO?                               ;Speed <= loss => stop
        mov xax, pVel
        xor ecx, ecx
        mov [xax].DXVECTOR3.x, ecx
        mov [xax].DXVECTOR3.y, ecx
        mov [xax].DXVECTOR3.z, ecx
        not ebx
        and [xsi].dFlags, ebx
        xor eax, eax
      .else
        subss xmm0, xmm1
        divss xmm0, r4Speed                             ;(Speed - loss) / Speed
        movss r4Speed, xmm0
        invoke DXM_Vec3Scale, pVel, pVel, r4Speed
        mov eax, TRUE
      .endif
    .else
      xor eax, eax
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.IsSphereVisible
; Purpose:    Check if a sphere intersects the view frustum.
; Arguments:  Arg1: -> DXVECTOR4 sphere (x, y, z, radius) in world space.
; Return:     eax = TRUE if visible, otherwise FALSE.

Method D3D11Camera.IsSphereVisible, uses xsi, pSphere:POINTER
  SetObject xsi
  mov xdx, pSphere
  movss xmm2, [xdx].DXVECTOR4.w
  xorps xmm3, xmm3
  subss xmm3, xmm2                                      ;-radius
  lea xcx, [xsi].Planes
  mov eax, 6
  .repeat
    movss xmm0, [xcx].DXPLANE.x
    mulss xmm0, [xdx].DXVECTOR4.x
    movss xmm1, [xcx].DXPLANE.y
    mulss xmm1, [xdx].DXVECTOR4.y
    addss xmm0, xmm1
    movss xmm1, [xcx].DXPLANE.z
    mulss xmm1, [xdx].DXVECTOR4.z
    addss xmm0, xmm1
    addss xmm0, [xcx].DXPLANE.w                         ;Signed distance to the plane
    comiss xmm0, xmm3
    .if CARRY?                                          ;Completely behind the plane
      xor eax, eax
      ExitMethod
    .endif
    add xcx, sizeof DXPLANE
    dec eax
  .until ZERO?
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.LookAtPoint
; Purpose:    Place the camera at a position looking at a point.
; Arguments:  Arg1: -> Eye position.
;             Arg2: -> Point to look at.
;             Arg3: -> Up direction.
; Return:     Nothing.

Method D3D11Camera.LookAtPoint, uses xsi, pEye:POINTER, pAt:POINTER, pUp:POINTER
  SetObject xsi
  invoke MemClone, addr [xsi].vPosition, pEye, sizeof DXVECTOR3
  invoke DXM_Vec3Subtract, addr [xsi].vLook, pAt, pEye
  invoke DXM_Vec3Normalize, addr [xsi].vLook, addr [xsi].vLook
  invoke DXM_Vec3Cross, addr [xsi].vRight, pUp, addr [xsi].vLook
  invoke DXM_Vec3Normalize, addr [xsi].vRight, addr [xsi].vRight
  invoke DXM_Vec3Cross, addr [xsi].vUp, addr [xsi].vLook, addr [xsi].vRight
  or [xsi].dFlags, CAM_VIEW_CHANGED
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.Move
; Purpose:    Move the camera in world coordinates.
; Arguments:  Arg1: -> DXVECTOR3 displacement.
; Return:     Nothing.

Method D3D11Camera.Move, uses xsi, pDelta:POINTER
  SetObject xsi
  invoke DXM_Vec3Add, addr [xsi].vPosition, addr [xsi].vPosition, pDelta
  or [xsi].dFlags, CAM_VIEW_CHANGED
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.MoveLocal
; Purpose:    Move the camera along its own axes.
; Arguments:  Arg1: -> DXVECTOR3 displacement (right, up, forward).
; Return:     Nothing.

Method D3D11Camera.MoveLocal, uses xbx xsi, pDelta:POINTER
  local vAxis:DXVECTOR3

  SetObject xsi
  mov xbx, pDelta
  invoke DXM_Vec3Scale, addr vAxis, addr [xsi].vRight, [xbx].DXVECTOR3.x
  invoke DXM_Vec3Add, addr [xsi].vPosition, addr [xsi].vPosition, addr vAxis
  invoke DXM_Vec3Scale, addr vAxis, addr [xsi].vUp, [xbx].DXVECTOR3.y
  invoke DXM_Vec3Add, addr [xsi].vPosition, addr [xsi].vPosition, addr vAxis
  invoke DXM_Vec3Scale, addr vAxis, addr [xsi].vLook, [xbx].DXVECTOR3.z
  invoke DXM_Vec3Add, addr [xsi].vPosition, addr [xsi].vPosition, addr vAxis
  or [xsi].dFlags, CAM_VIEW_CHANGED
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.MoveTo
; Purpose:    Place the camera at a position.
; Arguments:  Arg1: -> DXVECTOR3 position.
; Return:     Nothing.

Method D3D11Camera.MoveTo, uses xsi, pPos:POINTER
  SetObject xsi
  invoke MemClone, addr [xsi].vPosition, pPos, sizeof DXVECTOR3
  or [xsi].dFlags, CAM_VIEW_CHANGED
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.Pitch
; Purpose:    Turn the camera around its right axis (nose up / down).
; Arguments:  Arg1: Angle in radians.
; Return:     Nothing.

Method D3D11Camera.Pitch, uses xsi, r4Angle:REAL4
  local vAxis:DXVECTOR3

  SetObject xsi
  invoke MemClone, addr vAxis, addr [xsi].vRight, sizeof DXVECTOR3
  OCall xsi.Rotate, addr vAxis, r4Angle
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.Roll
; Purpose:    Turn the camera around its look axis.
; Arguments:  Arg1: Angle in radians.
; Return:     Nothing.

Method D3D11Camera.Roll, uses xsi, r4Angle:REAL4
  local vAxis:DXVECTOR3

  SetObject xsi
  invoke MemClone, addr vAxis, addr [xsi].vLook, sizeof DXVECTOR3
  OCall xsi.Rotate, addr vAxis, r4Angle
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.Rotate
; Purpose:    Turn the camera around an axis through its position.
; Arguments:  Arg1: -> DXVECTOR3 axis in world space.
;             Arg2: Angle in radians (clockwise looking along the axis).
; Return:     Nothing.

Method D3D11Camera.Rotate, uses xsi, pAxis:POINTER, r4Angle:REAL4
  local mRot:DXMATRIX

  SetObject xsi
  invoke DXM_MatrixRotationAxis, addr mRot, pAxis, r4Angle
  invoke DXM_Vec3TransformNormal, addr [xsi].vUp, addr [xsi].vUp, addr mRot
  invoke DXM_Vec3TransformNormal, addr [xsi].vLook, addr [xsi].vLook, addr mRot
  ;Keep the axes orthonormal
  invoke DXM_Vec3Normalize, addr [xsi].vLook, addr [xsi].vLook
  invoke DXM_Vec3Cross, addr [xsi].vRight, addr [xsi].vUp, addr [xsi].vLook
  invoke DXM_Vec3Normalize, addr [xsi].vRight, addr [xsi].vRight
  invoke DXM_Vec3Cross, addr [xsi].vUp, addr [xsi].vLook, addr [xsi].vRight
  or [xsi].dFlags, CAM_VIEW_CHANGED
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.SetProjection
; Purpose:    Build the perspective projection for a back buffer size.
; Arguments:  Arg1: Width in pixels.
;             Arg2: Height in pixels.
; Return:     Nothing.

Method D3D11Camera.SetProjection, uses xsi, dWidth:DWORD, dHeight:DWORD
  local r4Aspect:REAL4

  SetObject xsi
  m2m [xsi].dWidth, dWidth, eax
  m2m [xsi].dHeight, dHeight, eax
  fild dWidth
  fidiv dHeight
  fstp r4Aspect
  invoke DXM_MatrixPerspectiveFovLH, addr [xsi].mProjection, [xsi].r4FOV, r4Aspect, \
                                     [xsi].r4ZNear, [xsi].r4ZFar
  or [xsi].dFlags, CAM_VIEW_CHANGED
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.Update
; Purpose:    Apply the camera physics and rebuild the matrices if something changed.
; Arguments:  Arg1: Elapsed time in seconds.
; Return:     Nothing.

Method D3D11Camera.Update, uses xsi, r4Dt:REAL4
  local vDelta:DXVECTOR3

  SetObject xsi
  OCall xsi.Integrate, addr [xsi].vLinVel, addr [xsi].vLinAcc, r4Dt, [xsi].r4LinInvFric, \
                       CAM_LIN_ACTING, CAM_LIN_MOVING
  .if eax != FALSE
    invoke DXM_Vec3Scale, addr vDelta, addr [xsi].vLinVel, r4Dt
    OCall xsi.MoveLocal, addr vDelta
  .endif
  OCall xsi.Integrate, addr [xsi].vRotVel, addr [xsi].vRotAcc, r4Dt, [xsi].r4RotInvFric, \
                       CAM_ROT_ACTING, CAM_ROT_MOVING
  .if eax != FALSE
    invoke DXM_Vec3Scale, addr vDelta, addr [xsi].vRotVel, r4Dt
    .if vDelta.x != 0
      OCall xsi.Pitch, vDelta.x
    .endif
    .if vDelta.y != 0
      OCall xsi.Yaw, vDelta.y
    .endif
    .if vDelta.z != 0
      OCall xsi.Roll, vDelta.z
    .endif
  .endif
  .if [xsi].dFlags & CAM_VIEW_CHANGED
    OCall xsi.BuildView
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Camera.Yaw
; Purpose:    Turn the camera around its up axis (nose left / right).
; Arguments:  Arg1: Angle in radians.
; Return:     Nothing.

Method D3D11Camera.Yaw, uses xsi, r4Angle:REAL4
  local vAxis:DXVECTOR3

  SetObject xsi
  invoke MemClone, addr vAxis, addr [xsi].vUp, sizeof DXVECTOR3
  OCall xsi.Rotate, addr vAxis, r4Angle
MethodEnd
