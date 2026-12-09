; ==================================================================================================
; Title:      XInputPad.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Purpose:    ObjAsm XInput game controller object (Xbox and compatible pads) of the DirectX demos.
; Notes:      Version C.1.1, December 2026
;               - Rumble: the motor speeds are sent in 1/16 steps, a fade at most 15 times per
;                 second; a stronger request or a stop is sent at once. Every XInputSetState goes
;                 over the radio of a wireless pad, sending it every frame made the pad lag.
;               - Dead zone 15 % (XIP_DEAD_ZONE, can be defined before the include) instead of
;                 the XInput defaults (24 % / 27 %), firmer curve 0.6 m + 0.4 m^3.
;             Version C.1.0, December 2026
;               - First release, taken out of DxSpaceGame.
;               - XInput is loaded at runtime (xinput1_4, xinput1_3 or xinput9_1_0), so a program
;                 starts on any Windows version, with or without a controller. Without XInput the
;                 object works, Read just reports no pad.
;               - Read is called once per frame. It fills the State member (PAD_STATE): sticks
;                 -1 .. +1 with a radial dead zone and a response curve, triggers 0 .. 1,
;                 held buttons and buttons pressed since the last Read.
;               - Init takes the pad slot (0 .. 3) or -1 for the first connected pad. A missing
;                 pad is searched again every 2 seconds, because asking for an empty slot is
;                 slow. An unplugged pad is noticed by the next Read.
;               - Rumble starts both motors; they fade out by themselves (the heavy motor at 3/s,
;                 the light one at 6/s). A stronger request wins over a weaker one that is still
;                 running. The motor speeds are sent only when they change (see C.1.1).
;               - Usage:
;                   mov pPad, $New(XInputPad)
;                   OCall pPad::XInputPad.Init, NULL, -1
;                   ...
;                   OCall pPad::XInputPad.Read, r4FrameTime     ;eax = TRUE if a pad is connected
;                   mov xax, pPad
;                   movss xmm0, [xax].$Obj(XInputPad).State.r4LX
;                   ...
;                   Destroy pPad
; ==================================================================================================


XINPUT_GAMEPAD_DPAD_UP          equ   0001h
XINPUT_GAMEPAD_DPAD_DOWN        equ   0002h
XINPUT_GAMEPAD_DPAD_LEFT        equ   0004h
XINPUT_GAMEPAD_DPAD_RIGHT       equ   0008h
XINPUT_GAMEPAD_START            equ   0010h
XINPUT_GAMEPAD_BACK             equ   0020h
XINPUT_GAMEPAD_LEFT_THUMB       equ   0040h
XINPUT_GAMEPAD_RIGHT_THUMB      equ   0080h
XINPUT_GAMEPAD_LEFT_SHOULDER    equ   0100h
XINPUT_GAMEPAD_RIGHT_SHOULDER   equ   0200h
XINPUT_GAMEPAD_A                equ   1000h
XINPUT_GAMEPAD_B                equ   2000h
XINPUT_GAMEPAD_X                equ   4000h
XINPUT_GAMEPAD_Y                equ   8000h

XINPUT_LEFT_DEADZONE            equ   7849
XINPUT_RIGHT_DEADZONE           equ   8689
XINPUT_TRIGGER_THRESHOLD        equ   30

ifndef XIP_DEAD_ZONE
  XIP_DEAD_ZONE                 equ   4900              ;Both sticks, 15 % of 32767
endif
XIP_RUMBLE_STEPS                equ   16                ;Motor speed steps (also 16.0 below)

XUSER_MAX_COUNT                 equ   4

XINPUT_GAMEPAD struct
  wButtons      WORD    ?
  bLeftTrigger  BYTE    ?
  bRightTrigger BYTE    ?
  sThumbLX      SWORD   ?
  sThumbLY      SWORD   ?
  sThumbRX      SWORD   ?
  sThumbRY      SWORD   ?
XINPUT_GAMEPAD ends

XINPUT_STATE struct
  dwPacketNumber  DWORD           ?
  Gamepad         XINPUT_GAMEPAD  <>
XINPUT_STATE ends

XINPUT_VIBRATION struct
  wLeftMotorSpeed   WORD  ?
  wRightMotorSpeed  WORD  ?
XINPUT_VIBRATION ends

PAD_STATE struct                                        ;Pad state of the frame
  r4LX          REAL4   ?                               ;Sticks -1 .. +1, up = +1
  r4LY          REAL4   ?
  r4RX          REAL4   ?
  r4RY          REAL4   ?
  r4LT          REAL4   ?                               ;Triggers 0 .. 1
  r4RT          REAL4   ?
  dButtons      DWORD   ?                               ;XINPUT_GAMEPAD_xxx held
  dPressed      DWORD   ?                               ;Pressed since the last Read
PAD_STATE ends

TXInputGetState typedef proto WIN_STD_CALL_CONV :DWORD, :POINTER
PXInputGetState typedef ptr TXInputGetState
TXInputSetState typedef proto WIN_STD_CALL_CONV :DWORD, :POINTER
PXInputSetState typedef ptr TXInputSetState


; --------------------------------------------------------------------------------------------------
; Object:     XInputPad
; Purpose:    Read an XInput game controller and drive its rumble motors.

Object XInputPad,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, DWORD      ;-> Owner, pad slot or -1
  VirtualMethod     Read,           REAL4               ;Time since the last Read [s]
  VirtualMethod     Rumble,         REAL4, REAL4        ;Heavy, light motor 0 .. 1
  VirtualMethod     StopRumble
  StaticMethod      SendRumble,     DWORD, DWORD        ;Private

  DefineVariable    hLib,           HANDLE,     0
  DefineVariable    pGetState,      POINTER,    NULL    ;XInputGetState
  DefineVariable    pSetState,      POINTER,    NULL    ;XInputSetState
  DefineVariable    dSlot,          DWORD,      -1      ;Requested slot or -1 = any
  DefineVariable    dIndex,         DWORD,      -1      ;Connected pad or -1
  DefineVariable    r4Search,       REAL4,      0.0     ;Time to the next search
  DefineVariable    dPrev,          DWORD,      0       ;Buttons of the last Read
  DefineVariable    r4RumbleLow,    REAL4,      0.0     ;Motor speeds 0 .. 1, they fade out
  DefineVariable    r4RumbleHigh,   REAL4,      0.0
  DefineVariable    dRumbleLast,    DWORD,      0       ;Last speeds sent (high << 16 | low)
  DefineVariable    r4RumbleWait,   REAL4,      0.0     ;Time to the next fade update
  DefineVariable    State,          PAD_STATE,  {}      ;Result of the last Read
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  XIP_Stick
; Purpose:    Radial dead zone and response curve of a stick.
; Arguments:  Arg1: -> Raw x, y (2 SWORDs).
;             Arg2: Dead zone.
;             Arg3: -> REAL4 x, y results.
; Return:     Nothing.

XIP_Stick proc pRaw:POINTER, dDead:DWORD, pOut:POINTER
  mov xax, pRaw
  movsx ecx, SWORD ptr [xax]
  cvtsi2ss xmm0, ecx                                    ;x
  movsx ecx, SWORD ptr [xax + 2]
  cvtsi2ss xmm1, ecx                                    ;y
  movss xmm2, xmm0
  mulss xmm2, xmm2
  movss xmm3, xmm1
  mulss xmm3, xmm3
  addss xmm2, xmm3
  sqrtss xmm2, xmm2                                     ;Length
  cvtsi2ss xmm3, dDead
  mov xax, pOut
  comiss xmm2, xmm3
  .if CARRY? || ZERO?
    xor ecx, ecx
    mov [xax], ecx
    mov [xax + 4], ecx
    ret
  .endif
  ;m = (len - dead) / (32767 - dead), clamped; curve m' = 0.6 m + 0.4 m^3
  movss xmm4, xmm2
  subss xmm4, xmm3
  movss xmm5, $CReal4(32767.0)
  subss xmm5, xmm3
  divss xmm4, xmm5
  minss xmm4, $CReal4(1.0)
  movss xmm5, xmm4
  mulss xmm5, xmm4
  mulss xmm5, xmm4
  mulss xmm5, $CReal4(0.4)
  mulss xmm4, $CReal4(0.6)
  addss xmm4, xmm5
  divss xmm4, xmm2                                      ;Scale of the raw vector
  mulss xmm0, xmm4
  mulss xmm1, xmm4
  movss REAL4 ptr [xax], xmm0
  movss REAL4 ptr [xax + 4], xmm1
  ret
XIP_Stick endp

; --------------------------------------------------------------------------------------------------
; Method:     XInputPad.Done
; Purpose:    Stop the motors and unload XInput.
; Arguments:  None.
; Return:     Nothing.

Method XInputPad.Done, uses xsi
  SetObject xsi
  .if [xsi].hLib != 0
    .if [xsi].dRumbleLast != 0
      OCall xsi.SendRumble, 0, 0
    .endif
    invoke FreeLibrary, [xsi].hLib
    mov [xsi].hLib, 0
    mov [xsi].pGetState, NULL
    mov [xsi].pSetState, NULL
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XInputPad.Init
; Purpose:    Load XInput.
; Arguments:  Arg1: -> Owner.
;             Arg2: Pad slot 0 .. 3, or -1 for the first connected pad.
; Return:     eax = TRUE if XInput is available.

Method XInputPad.Init, uses xsi, pOwner:POINTER, dSlot:DWORD
  SetObject xsi
  ACall xsi.Init, pOwner
  m2m [xsi].dSlot, dSlot, eax
  invoke LoadLibrary, $OfsCStr("xinput1_4.dll")
  .if xax == NULL
    invoke LoadLibrary, $OfsCStr("xinput1_3.dll")
    .if xax == NULL
      invoke LoadLibrary, $OfsCStr("xinput9_1_0.dll")
    .endif
  .endif
  mov [xsi].hLib, xax
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  invoke GetProcAddress, [xsi].hLib, $OfsCStrA("XInputGetState")
  mov [xsi].pGetState, xax
  invoke GetProcAddress, [xsi].hLib, $OfsCStrA("XInputSetState")
  mov [xsi].pSetState, xax
  xor eax, eax
  .if [xsi].pGetState != NULL
    inc eax
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XInputPad.Read
; Purpose:    Read the pad into State and update the rumble. Call it once per frame.
; Arguments:  Arg1: Time since the last Read [s].
; Return:     eax = TRUE if a pad is connected.

Method XInputPad.Read, uses xbx xsi, r4Dt:REAL4
  local XState:XINPUT_STATE, bSend:DWORD

  SetObject xsi
  invoke MemZero, addr [xsi].State, sizeof PAD_STATE
  .if [xsi].pGetState == NULL
    xor eax, eax
    ExitMethod
  .endif
  ;Find a pad
  .if [xsi].dIndex == -1
    movss xmm0, [xsi].r4Search
    subss xmm0, r4Dt
    movss [xsi].r4Search, xmm0
    xorps xmm1, xmm1
    comiss xmm0, xmm1
    .if !CARRY?
      xor eax, eax
      ExitMethod
    .endif
    m2m [xsi].r4Search, $CReal4(2.0), eax
    xor ebx, ebx
    .while ebx < XUSER_MAX_COUNT
      .if [xsi].dSlot == -1 || ebx == [xsi].dSlot
        invoke PXInputGetState ptr [xsi].pGetState, ebx, addr XState
        .if eax == ERROR_SUCCESS
          mov [xsi].dIndex, ebx
          movzx eax, XState.Gamepad.wButtons
          mov [xsi].dPrev, eax                          ;No presses from the past
          mov [xsi].dRumbleLast, 0
          .break
        .endif
      .endif
      inc ebx
    .endw
    .if [xsi].dIndex == -1
      xor eax, eax
      ExitMethod
    .endif
  .endif
  invoke PXInputGetState ptr [xsi].pGetState, [xsi].dIndex, addr XState
  .if eax != ERROR_SUCCESS
    mov [xsi].dIndex, -1                                ;Unplugged
    mov [xsi].dPrev, 0
    xor eax, eax
    ExitMethod
  .endif

  invoke XIP_Stick, addr XState.Gamepad.sThumbLX, XIP_DEAD_ZONE, addr [xsi].State.r4LX
  invoke XIP_Stick, addr XState.Gamepad.sThumbRX, XIP_DEAD_ZONE, addr [xsi].State.r4RX
  ;Triggers above the threshold, 0 .. 1
  XIP_TRIGGER macro Field, Var
    movzx eax, XState.Gamepad.Field
    sub eax, XINPUT_TRIGGER_THRESHOLD
    .if SDWORD ptr eax < 0
      xor eax, eax
    .endif
    cvtsi2ss xmm0, eax
    mulss xmm0, $CReal4(0.00444444)                     ;1 / (255 - 30)
    movss [xsi].State.Var, xmm0
  endm
  XIP_TRIGGER bLeftTrigger, r4LT
  XIP_TRIGGER bRightTrigger, r4RT
  movzx eax, XState.Gamepad.wButtons
  mov [xsi].State.dButtons, eax
  mov ecx, [xsi].dPrev
  not ecx
  and ecx, eax
  mov [xsi].State.dPressed, ecx
  mov [xsi].dPrev, eax

  ;Rumble: fades out; sent in steps, a fade at most 15 times per second, a rise or a stop at once
  movss xmm2, r4Dt
  mulss xmm2, $CReal4(3.0)
  xorps xmm3, xmm3
  movss xmm0, [xsi].r4RumbleLow
  subss xmm0, xmm2
  maxss xmm0, xmm3
  movss [xsi].r4RumbleLow, xmm0
  movss xmm1, [xsi].r4RumbleHigh
  mulss xmm2, $CReal4(2.0)                              ;The light motor stops sooner
  subss xmm1, xmm2
  maxss xmm1, xmm3
  movss [xsi].r4RumbleHigh, xmm1
  minss xmm0, $CReal4(1.0)
  minss xmm1, $CReal4(1.0)
  mulss xmm0, $CReal4(16.0)
  mulss xmm1, $CReal4(16.0)
  cvtss2si eax, xmm0                                    ;Rounded step 0 .. XIP_RUMBLE_STEPS
  cvtss2si ebx, xmm1
  imul eax, 65535 / XIP_RUMBLE_STEPS
  imul ebx, 65535 / XIP_RUMBLE_STEPS
  movss xmm0, [xsi].r4RumbleWait
  subss xmm0, r4Dt
  movss [xsi].r4RumbleWait, xmm0
  mov ecx, ebx
  shl ecx, 16
  mov cx, ax
  .if ecx != [xsi].dRumbleLast
    mov bSend, TRUE
    .if ecx != 0                                        ;A stop is sent at once
      movzx edx, WORD ptr [xsi].dRumbleLast
      movzx ecx, WORD ptr [xsi].dRumbleLast[2]
      .if eax <= edx && ebx <= ecx                      ;No motor is getting stronger
        xorps xmm1, xmm1
        comiss xmm0, xmm1
        .if !CARRY? && !ZERO?
          mov bSend, FALSE                              ;Fade: wait for the next period
        .endif
      .endif
    .endif
    .if bSend != FALSE
      OCall xsi.SendRumble, eax, ebx
    .endif
  .endif
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XInputPad.Rumble
; Purpose:    Shake the pad; a stronger request wins over a weaker one that is still running.
;             The motors fade out by themselves with every Read.
; Arguments:  Arg1: Low frequency motor 0 .. 1 (heavy). Values above 1 make it last longer.
;             Arg2: High frequency motor 0 .. 1 (light).
; Return:     Nothing.

Method XInputPad.Rumble,, r4Low:REAL4, r4High:REAL4
  SetObject xcx
  movss xmm0, r4Low
  maxss xmm0, [xcx].r4RumbleLow
  movss [xcx].r4RumbleLow, xmm0
  movss xmm0, r4High
  maxss xmm0, [xcx].r4RumbleHigh
  movss [xcx].r4RumbleHigh, xmm0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XInputPad.SendRumble
; Purpose:    Send motor speeds to the connected pad (private).
; Arguments:  Arg1: Low frequency motor speed 0 .. 65535.
;             Arg2: High frequency motor speed 0 .. 65535.
; Return:     Nothing.

Method XInputPad.SendRumble, uses xsi, dLow:DWORD, dHigh:DWORD
  local Vib:XINPUT_VIBRATION

  SetObject xsi
  mov eax, dLow
  mov ecx, dHigh
  mov Vib.wLeftMotorSpeed, ax
  mov Vib.wRightMotorSpeed, cx
  shl ecx, 16
  mov cx, ax
  mov [xsi].dRumbleLast, ecx
  m2m [xsi].r4RumbleWait, $CReal4(0.0667), eax         ;Fades: at most 15 updates/s
  .if [xsi].dIndex != -1 && [xsi].pSetState != NULL
    invoke PXInputSetState ptr [xsi].pSetState, [xsi].dIndex, addr Vib
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XInputPad.StopRumble
; Purpose:    Stop the motors at once (pause, focus lost).
; Arguments:  None.
; Return:     Nothing.

Method XInputPad.StopRumble, uses xsi
  SetObject xsi
  xor eax, eax
  mov [xsi].r4RumbleLow, eax
  mov [xsi].r4RumbleHigh, eax
  .if [xsi].dRumbleLast != 0
    OCall xsi.SendRumble, 0, 0
  .endif
MethodEnd
