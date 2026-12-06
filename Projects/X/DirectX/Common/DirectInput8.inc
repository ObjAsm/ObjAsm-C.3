; ==================================================================================================
; Title:      DirectInput8.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm DirectInput 8 object of the DirectX demos.
; Notes:      Version C.1.0, December 2026
;               - Successor of the ObjAsm32 DirectInput object. It opens the system keyboard, the
;                 system mouse and all attached game controllers and presents every key, button,
;                 axis direction and hat direction as a "button" with a value from 0.0 to 1.0.
;               - Keys and buttons give 0.0 or 1.0. An axis direction gives the axis value times
;                 its scaling, limited to 0.0 .. 1.0 (mouse: relative counts since the last poll;
;                 joystick: -1000 .. +1000 with a 10% dead zone).
;               - Changes to the original:
;                   - Wide (W) interfaces; key names come from GetKeyNameTextW for all 256 scan
;                     codes (localized), Pause and Num Lock are swapped back to the DIK order.
;                   - The mouse has 4 buttons (DIMOUSESTATE); the original declared 8 and read
;                     past the end of the state buffer.
;                   - The hat buttons are the 4 directions of the first hat (the original read
;                     the angles of 4 hats as values).
;                   - A device whose state cannot be read (window in the background) reports
;                     all buttons released instead of the last state.
;                   - Fixed arrays instead of DataCollections.
;               - Requires DInput8.inc and WIDE_STRING for the dialog of the demo.
; ==================================================================================================


DI_NAME_SIZE      equ   48                              ;Characters, including the zero
DI_STATE_SIZE     equ   256                             ;Largest state: keyboard
DI_MAX_DEVICES    equ   8
DI_MAX_BUTTONS    equ   256 + 14 + (DI_MAX_DEVICES - 2)*(16 + 4 + 32)

DI_BTN_BYTE       equ   0                               ;Key or button (bit 7)
DI_BTN_AXIS       equ   1                               ;SDWORD * r4Scaling, limited to 0..1
DI_BTN_POV        equ   2                               ;Hat, dParam = direction [1/100 degree]

DI_BUTTON struct
  cName         CHRW      DI_NAME_SIZE dup(?)
  dDevice       DWORD     ?                             ;Device index
  dType         DWORD     ?                             ;DI_BTN_xxx
  dOffset       DWORD     ?                             ;Offset in the device state
  r4Scaling     REAL4     ?                             ;DI_BTN_AXIS
  dParam        DWORD     ?                             ;DI_BTN_POV
DI_BUTTON ends
PDI_BUTTON typedef ptr DI_BUTTON

DI_DEVICE struct
  cName         CHRW      DI_NAME_SIZE dup(?)
  pDevice       POINTER   ?                             ;IDirectInputDevice8W
  dStateSize    DWORD     ?
  dFirstButton  DWORD     ?
  dButtons      DWORD     ?
  State         BYTE      DI_STATE_SIZE dup(?)
DI_DEVICE ends
PDI_DEVICE typedef ptr DI_DEVICE


; --------------------------------------------------------------------------------------------------
; Object:     DirectInput8
; Purpose:    Keyboard, mouse and game controller input.

Object DirectInput8,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, HWND, DWORD

  VirtualMethod     AddButton,      POINTER, DWORD, DWORD, REAL4, DWORD
  VirtualMethod     AddDevice,      POINTER, POINTER, DWORD
  VirtualMethod     GetButton,      DWORD
  VirtualMethod     GetButtonValue, DWORD
  VirtualMethod     GetDevice,      DWORD
  VirtualMethod     GetKeyButton,   DWORD
  VirtualMethod     GetState
  VirtualMethod     InitJoystick,   POINTER
  VirtualMethod     InitSysKeyboard
  VirtualMethod     InitSysMouse

  DefineVariable    pDI,            POINTER,    NULL    ;IDirectInput8W
  DefineVariable    hWnd,           HWND,       0
  DefineVariable    dCoopLevel,     DWORD,      0
  DefineVariable    pDevices,       PDI_DEVICE, NULL
  DefineVariable    dDevices,       DWORD,      0
  DefineVariable    pButtons,       PDI_BUTTON, NULL
  DefineVariable    dButtons,       DWORD,      0
  DefineVariable    dSysKeyboard,   DWORD,      -1      ;Device index
  DefineVariable    dSysMouse,      DWORD,      -1
  DefineVariable    dJoysticks,     DWORD,      0
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  DI8_EnumJoysticks
; Purpose:    IDirectInput8.EnumDevices callback: open each game controller.
; Arguments:  Arg1: -> DIDEVICEINSTANCEW.
;             Arg2: -> DirectInput8.
; Return:     eax = DIENUM_CONTINUE.

DI8_EnumJoysticks proc pInstance:POINTER, pSelf:POINTER
  OCall pSelf::DirectInput8.InitJoystick, pInstance
  mov eax, DIENUM_CONTINUE
  ret
DI8_EnumJoysticks endp


; ==================================================================================================
;    DirectInput8 implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.AddButton
; Purpose:    Add a button to the last added device.
; Arguments:  Arg1: -> Name (WIDE) or NULL.
;             Arg2: Type (DI_BTN_xxx).
;             Arg3: Offset of the value in the device state.
;             Arg4: Scaling (DI_BTN_AXIS).
;             Arg5: Parameter (DI_BTN_POV: direction in 1/100 degree).
; Return:     Nothing.

Method DirectInput8.AddButton, uses xbx xsi, pName:POINTER, dType:DWORD, dOffset:DWORD, \
                                            r4Scaling:REAL4, dParam:DWORD
  SetObject xsi
  mov eax, [xsi].dButtons
  .if (eax < DI_MAX_BUTTONS) && ([xsi].dDevices != 0)
    imul ebx, eax, sizeof DI_BUTTON
    add xbx, [xsi].pButtons
    .if pName != NULL
      invoke StrCCopyW, addr [xbx].DI_BUTTON.cName, pName, DI_NAME_SIZE - 1
    .else
      mov [xbx].DI_BUTTON.cName, 0
    .endif
    mov eax, [xsi].dDevices
    dec eax
    mov [xbx].DI_BUTTON.dDevice, eax
    m2m [xbx].DI_BUTTON.dType, dType, eax
    m2m [xbx].DI_BUTTON.dOffset, dOffset, eax
    m2m [xbx].DI_BUTTON.r4Scaling, r4Scaling, eax
    m2m [xbx].DI_BUTTON.dParam, dParam, eax
    inc [xsi].dButtons
    mov eax, [xsi].dDevices
    dec eax
    imul eax, sizeof DI_DEVICE
    add xax, [xsi].pDevices
    inc [xax].DI_DEVICE.dButtons
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.AddDevice
; Purpose:    Add an opened device. Its buttons follow with AddButton.
; Arguments:  Arg1: -> IDirectInputDevice8W (the device takes the reference).
;             Arg2: -> Name (WIDE).
;             Arg3: State size in bytes.
; Return:     xax -> DI_DEVICE or NULL if there is no room left (the device is released).

Method DirectInput8.AddDevice, uses xbx xsi, pDevice:POINTER, pName:POINTER, dStateSize:DWORD
  SetObject xsi
  mov eax, [xsi].dDevices
  .if eax >= DI_MAX_DEVICES
    ICall pDevice::IDirectInputDevice8W.Release
    xor eax, eax
    ExitMethod
  .endif
  imul ebx, eax, sizeof DI_DEVICE
  add xbx, [xsi].pDevices
  invoke StrCCopyW, addr [xbx].DI_DEVICE.cName, pName, DI_NAME_SIZE - 1
  m2m [xbx].DI_DEVICE.pDevice, pDevice, xax
  m2m [xbx].DI_DEVICE.dStateSize, dStateSize, eax
  m2m [xbx].DI_DEVICE.dFirstButton, [xsi].dButtons, eax
  mov [xbx].DI_DEVICE.dButtons, 0
  inc [xsi].dDevices
  mov xax, xbx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.Done
; Purpose:    Release all devices and DirectInput.
; Arguments:  None.
; Return:     Nothing.

Method DirectInput8.Done, uses xbx xdi xsi
  SetObject xsi
  .if [xsi].pDevices != NULL
    mov xbx, [xsi].pDevices
    xor edi, edi
    .while edi < [xsi].dDevices
      .if [xbx].DI_DEVICE.pDevice != NULL
        ICall [xbx].DI_DEVICE.pDevice::IDirectInputDevice8W.Unacquire
        SAFE_RELEASE_AND_NULLIFY [xbx].DI_DEVICE.pDevice
      .endif
      add xbx, sizeof DI_DEVICE
      inc edi
    .endw
    MemFree [xsi].pDevices
    mov [xsi].pDevices, NULL
  .endif
  .if [xsi].pButtons != NULL
    MemFree [xsi].pButtons
    mov [xsi].pButtons, NULL
  .endif
  SAFE_RELEASE_AND_NULLIFY [xsi].pDI
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.GetButton
; Purpose:    Return a button.
; Arguments:  Arg1: Button index.
; Return:     xax -> DI_BUTTON or NULL.

Method DirectInput8.GetButton, uses xsi, dIndex:DWORD
  SetObject xsi
  xor eax, eax
  mov ecx, dIndex
  .if ecx < [xsi].dButtons
    imul eax, ecx, sizeof DI_BUTTON
    add xax, [xsi].pButtons
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.GetButtonValue
; Purpose:    Return the value of a button from the last GetState.
; Arguments:  Arg1: Button index.
; Return:     xmm0 = 0.0 .. 1.0 (0.0 for an invalid index).

Method DirectInput8.GetButtonValue, uses xbx xsi, dIndex:DWORD
  SetObject xsi
  xorps xmm0, xmm0
  mov ecx, dIndex
  .if ecx < [xsi].dButtons
    imul eax, ecx, sizeof DI_BUTTON
    add xax, [xsi].pButtons                             ;xax -> DI_BUTTON
    mov ecx, [xax].DI_BUTTON.dDevice
    imul ecx, sizeof DI_DEVICE
    add xcx, [xsi].pDevices
    mov edx, [xax].DI_BUTTON.dOffset
    lea xbx, [xcx].DI_DEVICE.State
    add xbx, xdx                                        ;xbx -> value
    .if [xax].DI_BUTTON.dType == DI_BTN_BYTE
      .if BYTE ptr [xbx] & 80h
        movss xmm0, $CReal4(1.0)
      .endif
    .elseif [xax].DI_BUTTON.dType == DI_BTN_AXIS
      cvtsi2ss xmm0, SDWORD ptr [xbx]
      mulss xmm0, [xax].DI_BUTTON.r4Scaling
      xorps xmm1, xmm1
      maxss xmm0, xmm1
      minss xmm0, $CReal4(1.0)
    .else
      mov edx, [xbx]
      .if dx != DI_POV_CENTERED_MASK
        sub edx, [xax].DI_BUTTON.dParam
        .if SDWORD ptr edx < 0
          add edx, 36000
        .endif
        ;Within 67.5 degrees: a diagonal gives two directions
        .if (edx <= 6750) || (edx >= 36000 - 6750)
          movss xmm0, $CReal4(1.0)
        .endif
      .endif
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.GetDevice
; Purpose:    Return a device.
; Arguments:  Arg1: Device index.
; Return:     xax -> DI_DEVICE or NULL.

Method DirectInput8.GetDevice, uses xsi, dIndex:DWORD
  SetObject xsi
  xor eax, eax
  mov ecx, dIndex
  .if ecx < [xsi].dDevices
    imul eax, ecx, sizeof DI_DEVICE
    add xax, [xsi].pDevices
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.GetKeyButton
; Purpose:    Return the button index of a key of the system keyboard.
; Arguments:  Arg1: DirectInput scan code (DIK_xxx).
; Return:     eax = Button index or -1 if there is no system keyboard.

Method DirectInput8.GetKeyButton, uses xsi, dScanCode:DWORD
  SetObject xsi
  mov eax, -1
  mov ecx, [xsi].dSysKeyboard
  .if ecx < [xsi].dDevices
    imul ecx, sizeof DI_DEVICE
    add xcx, [xsi].pDevices
    mov eax, dScanCode
    and eax, 0FFh
    add eax, [xcx].DI_DEVICE.dFirstButton
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.GetState
; Purpose:    Read the state of all devices.
; Arguments:  None.
; Return:     Nothing.

Method DirectInput8.GetState, uses xbx xdi xsi
  SetObject xsi
  mov xbx, [xsi].pDevices
  xor edi, edi
  .while edi < [xsi].dDevices
    ICall [xbx].DI_DEVICE.pDevice::IDirectInputDevice8W.Poll
    ICall [xbx].DI_DEVICE.pDevice::IDirectInputDevice8W.GetDeviceState, \
                                   [xbx].DI_DEVICE.dStateSize, addr [xbx].DI_DEVICE.State
    .if FAILED(eax)
      ;Lost or not acquired yet: acquire and try again
      ICall [xbx].DI_DEVICE.pDevice::IDirectInputDevice8W.Acquire
      .if SUCCEEDED(eax)
        ICall [xbx].DI_DEVICE.pDevice::IDirectInputDevice8W.GetDeviceState, \
                                       [xbx].DI_DEVICE.dStateSize, addr [xbx].DI_DEVICE.State
      .endif
      .if FAILED(eax)
        invoke MemZero, addr [xbx].DI_DEVICE.State, DI_STATE_SIZE
        .if [xbx].DI_DEVICE.dStateSize == sizeof DIJOYSTATE
          mov DWORD ptr [xbx].DI_DEVICE.State[DIJOYSTATE.rgdwPOV], -1   ;Hat centered
        .endif
      .endif
    .endif
    add xbx, sizeof DI_DEVICE
    inc edi
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.Init
; Purpose:    Create DirectInput and open the system keyboard, the system mouse and all game
;             controllers.
; Arguments:  Arg1: -> Owner.
;             Arg2: Window handle.
;             Arg3: Cooperative level (DISCL_xxx).
; Return:     eax = TRUE if DirectInput was created, otherwise FALSE.

Method DirectInput8.Init, uses xsi, pOwner:POINTER, hWnd:HWND, dCoopLevel:DWORD
  SetObject xsi
  ACall xsi.Init, pOwner
  m2m [xsi].hWnd, hWnd, xax
  m2m [xsi].dCoopLevel, dCoopLevel, eax
  mov [xsi].pDevices, $MemAlloc(DI_MAX_DEVICES*sizeof DI_DEVICE, MEM_INIT_ZERO)
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov [xsi].pButtons, $MemAlloc(DI_MAX_BUTTONS*sizeof DI_BUTTON, MEM_INIT_ZERO)
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  invoke DirectInput8Create, hInstance, DIRECTINPUT_VERSION, offset IID_IDirectInput8W, \
                             addr [xsi].pDI, NULL
  .if FAILED(eax)
    mov [xsi].pDI, NULL
    xor eax, eax
    ExitMethod
  .endif
  OCall xsi.InitSysKeyboard
  OCall xsi.InitSysMouse
  ICall [xsi].pDI::IDirectInput8W.EnumDevices, DI8DEVCLASS_GAMECTRL, offset DI8_EnumJoysticks, \
                                               xsi, DIEDFL_ATTACHEDONLY
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.InitJoystick
; Purpose:    Open a game controller: 8 axes (2 directions each), 4 hat directions, 32 buttons.
; Arguments:  Arg1: -> DIDEVICEINSTANCEW.
; Return:     eax = Device index or -1.

DI8_AXIS macro Name:req, Offset:req
  OCall xsi.AddButton, $OfsCStrW(Name, " +"), DI_BTN_AXIS, Offset, $CReal4(+0.001), 0
  OCall xsi.AddButton, $OfsCStrW(Name, " -"), DI_BTN_AXIS, Offset, $CReal4(-0.001), 0
endm

Method DirectInput8.InitJoystick, uses xbx xdi xsi, pInstance:POINTER
  local pDevice:POINTER, Range:DIPROPRANGE, Prop:DIPROPDWORD, cName[DI_NAME_SIZE]:CHRW
  local dNumber:DWORD, dOffset:DWORD

  SetObject xsi
  mov xbx, pInstance
  ICall [xsi].pDI::IDirectInput8W.CreateDevice, addr [xbx].DIDEVICEINSTANCEW.guidInstance, \
                                                addr pDevice, NULL
  .if FAILED(eax)
    mov eax, -1
    ExitMethod
  .endif
  ICall pDevice::IDirectInputDevice8W.SetDataFormat, offset c_dfDIJoystick
  ICall pDevice::IDirectInputDevice8W.SetCooperativeLevel, [xsi].hWnd, [xsi].dCoopLevel

  mov Range.diph.dwSize, sizeof DIPROPRANGE
  mov Range.diph.dwHeaderSize, sizeof DIPROPHEADER
  mov Range.diph.dwObj, 0
  mov Range.diph.dwHow, DIPH_DEVICE
  mov Range.lMin, -1000
  mov Range.lMax, +1000
  ICall pDevice::IDirectInputDevice8W.SetProperty, DIPROP_RANGE, addr Range.diph
  mov Prop.diph.dwSize, sizeof DIPROPDWORD
  mov Prop.diph.dwHeaderSize, sizeof DIPROPHEADER
  mov Prop.diph.dwObj, 0
  mov Prop.diph.dwHow, DIPH_DEVICE
  mov Prop.dwData, 1000                                 ;10% dead zone
  ICall pDevice::IDirectInputDevice8W.SetProperty, DIPROP_DEADZONE, addr Prop.diph
  mov Prop.dwData, 9000                                 ;Full value at 90%
  ICall pDevice::IDirectInputDevice8W.SetProperty, DIPROP_SATURATION, addr Prop.diph
  ICall pDevice::IDirectInputDevice8W.Acquire

  OCall xsi.AddDevice, pDevice, addr [xbx].DIDEVICEINSTANCEW.tszInstanceName, sizeof DIJOYSTATE
  .if xax == NULL
    mov eax, -1
    ExitMethod
  .endif
  mov edi, [xsi].dDevices
  dec edi
  DI8_AXIS "X axis", DIJOYSTATE.lX
  DI8_AXIS "Y axis", DIJOYSTATE.lY
  DI8_AXIS "Z axis", DIJOYSTATE.lZ
  DI8_AXIS "X rotation", DIJOYSTATE.lRx
  DI8_AXIS "Y rotation", DIJOYSTATE.lRy
  DI8_AXIS "Z rotation", DIJOYSTATE.lRz
  DI8_AXIS "Slider 1", DIJOYSTATE.rglSlider
  DI8_AXIS "Slider 2", DIJOYSTATE.rglSlider + 4
  OCall xsi.AddButton, $OfsCStrW("Hat up"),    DI_BTN_POV, DIJOYSTATE.rgdwPOV, $CReal4(0.0), 0
  OCall xsi.AddButton, $OfsCStrW("Hat right"), DI_BTN_POV, DIJOYSTATE.rgdwPOV, $CReal4(0.0), 9000
  OCall xsi.AddButton, $OfsCStrW("Hat down"),  DI_BTN_POV, DIJOYSTATE.rgdwPOV, $CReal4(0.0), 18000
  OCall xsi.AddButton, $OfsCStrW("Hat left"),  DI_BTN_POV, DIJOYSTATE.rgdwPOV, $CReal4(0.0), 27000
  xor ebx, ebx
  .while ebx < 32
    lea eax, [ebx + 1]
    mov dNumber, eax
    invoke wsprintfW, addr cName, $OfsCStrW("Button %u"), dNumber
    lea eax, [ebx + DIJOYSTATE.rgbButtons]
    mov dOffset, eax
    OCall xsi.AddButton, addr cName, DI_BTN_BYTE, dOffset, $CReal4(1.0), 0
    inc ebx
  .endw
  ;Hat centered until the first GetState
  mov eax, edi
  imul eax, sizeof DI_DEVICE
  add xax, [xsi].pDevices
  mov DWORD ptr [xax].DI_DEVICE.State[DIJOYSTATE.rgdwPOV], -1
  inc [xsi].dJoysticks
  mov eax, edi
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.InitSysKeyboard
; Purpose:    Open the system keyboard: 256 buttons, one per DirectInput scan code (DIK_xxx).
; Arguments:  None.
; Return:     eax = Device index or -1.

Method DirectInput8.InitSysKeyboard, uses xbx xsi
  local pDevice:POINTER, cName[DI_NAME_SIZE]:CHRW, dKeyParam:DWORD

  SetObject xsi
  ICall [xsi].pDI::IDirectInput8W.CreateDevice, offset GUID_SysKeyboard, addr pDevice, NULL
  .if FAILED(eax)
    mov eax, -1
    ExitMethod
  .endif
  ICall pDevice::IDirectInputDevice8W.SetDataFormat, offset c_dfDIKeyboard
  ICall pDevice::IDirectInputDevice8W.SetCooperativeLevel, [xsi].hWnd, [xsi].dCoopLevel
  ICall pDevice::IDirectInputDevice8W.Acquire
  OCall xsi.AddDevice, pDevice, $OfsCStrW("System keyboard"), 256
  .if xax == NULL
    mov eax, -1
    ExitMethod
  .endif
  mov eax, [xsi].dDevices
  dec eax
  mov [xsi].dSysKeyboard, eax

  xor ebx, ebx
  .while ebx < 256
    ;DIK code = scan code, bit 7 = E0 prefix (extended key)
    mov eax, ebx
    and eax, 7Fh
    shl eax, 16
    .if ebx & 80h
      or eax, 1000000h
    .endif
    .if ebx == 45h                                      ;DIK_NUMLOCK
      or eax, 1000000h
    .elseif ebx == 0C5h                                 ;DIK_PAUSE
      and eax, not 1000000h
    .endif
    mov dKeyParam, eax
    invoke GetKeyNameTextW, dKeyParam, addr cName, DI_NAME_SIZE
    .if ebx == 0
      mov cName, 0
    .endif
    OCall xsi.AddButton, addr cName, DI_BTN_BYTE, ebx, $CReal4(1.0), 0
    inc ebx
  .endw
  mov eax, [xsi].dSysKeyboard
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     DirectInput8.InitSysMouse
; Purpose:    Open the system mouse: 3 axes (2 directions each) and 4 buttons.
; Arguments:  None.
; Return:     eax = Device index or -1.

Method DirectInput8.InitSysMouse, uses xsi
  local pDevice:POINTER

  SetObject xsi
  ICall [xsi].pDI::IDirectInput8W.CreateDevice, offset GUID_SysMouse, addr pDevice, NULL
  .if FAILED(eax)
    mov eax, -1
    ExitMethod
  .endif
  ICall pDevice::IDirectInputDevice8W.SetDataFormat, offset c_dfDIMouse
  ICall pDevice::IDirectInputDevice8W.SetCooperativeLevel, [xsi].hWnd, [xsi].dCoopLevel
  ICall pDevice::IDirectInputDevice8W.Acquire
  OCall xsi.AddDevice, pDevice, $OfsCStrW("System mouse"), sizeof DIMOUSESTATE
  .if xax == NULL
    mov eax, -1
    ExitMethod
  .endif
  mov eax, [xsi].dDevices
  dec eax
  mov [xsi].dSysMouse, eax

  ;Relative counts since the last poll
  OCall xsi.AddButton, $OfsCStrW("X axis +"), DI_BTN_AXIS, DIMOUSESTATE.lX, $CReal4(+0.4), 0
  OCall xsi.AddButton, $OfsCStrW("X axis -"), DI_BTN_AXIS, DIMOUSESTATE.lX, $CReal4(-0.4), 0
  OCall xsi.AddButton, $OfsCStrW("Y axis +"), DI_BTN_AXIS, DIMOUSESTATE.lY, $CReal4(+0.4), 0
  OCall xsi.AddButton, $OfsCStrW("Y axis -"), DI_BTN_AXIS, DIMOUSESTATE.lY, $CReal4(-0.4), 0
  OCall xsi.AddButton, $OfsCStrW("Wheel +"), DI_BTN_AXIS, DIMOUSESTATE.lZ, $CReal4(+0.0083333), 0
  OCall xsi.AddButton, $OfsCStrW("Wheel -"), DI_BTN_AXIS, DIMOUSESTATE.lZ, $CReal4(-0.0083333), 0
  OCall xsi.AddButton, $OfsCStrW("Button 1"), DI_BTN_BYTE, DIMOUSESTATE.rgbButtons, $CReal4(1.0), 0
  OCall xsi.AddButton, $OfsCStrW("Button 2"), DI_BTN_BYTE, DIMOUSESTATE.rgbButtons + 1, \
                       $CReal4(1.0), 0
  OCall xsi.AddButton, $OfsCStrW("Button 3"), DI_BTN_BYTE, DIMOUSESTATE.rgbButtons + 2, \
                       $CReal4(1.0), 0
  OCall xsi.AddButton, $OfsCStrW("Button 4"), DI_BTN_BYTE, DIMOUSESTATE.rgbButtons + 3, \
                       $CReal4(1.0), 0
  mov eax, [xsi].dSysMouse
MethodEnd
