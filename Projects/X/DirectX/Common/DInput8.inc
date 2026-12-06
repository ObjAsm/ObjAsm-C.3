; ==================================================================================================
; Title:      DInput8.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    DirectInput 8 declarations for the ObjAsm DirectX demos.
; Notes:      Version C.1.0, December 2026
;               - The interfaces were made by Tools\GenIfc.py from the Windows SDK dinput.h
;                 (10.0.26100.0); the rest are the parts of dinput.h the demos need.
;               - Only the wide (W) interfaces are declared.
;               - The data formats c_dfDIKeyboard, c_dfDIMouse and c_dfDIJoystick come from
;                 dinput8.lib, the GUIDs from dxguid.lib. Both libraries ask the linker for
;                 uuid.lib by name, so it is given here by its path.
;               - COM.inc must be included first (&COMPath&COM.inc).
; ==================================================================================================


% includelib &LibPath&Windows\dinput8.lib
% includelib &LibPath&Windows\dxguid.lib
% includelib &LibPath&Windows\Uuid.Lib

DIRECTINPUT_VERSION       equ   0800h

;IDirectInput8.EnumDevices device classes and flags
DI8DEVCLASS_ALL           equ   0
DI8DEVCLASS_DEVICE        equ   1
DI8DEVCLASS_POINTER       equ   2
DI8DEVCLASS_KEYBOARD      equ   3
DI8DEVCLASS_GAMECTRL      equ   4
DIEDFL_ALLDEVICES         equ   00000000h
DIEDFL_ATTACHEDONLY       equ   00000001h
DIENUM_STOP               equ   0
DIENUM_CONTINUE           equ   1

;IDirectInputDevice8.SetCooperativeLevel
DISCL_EXCLUSIVE           equ   00000001h
DISCL_NONEXCLUSIVE        equ   00000002h
DISCL_FOREGROUND          equ   00000004h
DISCL_BACKGROUND          equ   00000008h
DISCL_NOWINKEY            equ   00000010h

;Properties (MAKEDIPROP(n) = (REFGUID)n)
DIPH_DEVICE               equ   0
DIPH_BYOFFSET             equ   1
DIPROP_RANGE              equ   4
DIPROP_DEADZONE           equ   5
DIPROP_SATURATION         equ   6

;Point of view hat: centered when the low word is 0FFFFh
DI_POV_CENTERED_MASK      equ   0FFFFh

DIDEVICEINSTANCEW struct
  dwSize            DWORD     ?
  guidInstance      GUID      <>
  guidProduct       GUID      <>
  dwDevType         DWORD     ?
  tszInstanceName   WORD      MAX_PATH dup(?)
  tszProductName    WORD      MAX_PATH dup(?)
  guidFFDriver      GUID      <>
  wUsagePage        WORD      ?
  wUsage            WORD      ?
DIDEVICEINSTANCEW ends

DIPROPHEADER struct
  dwSize            DWORD     ?
  dwHeaderSize      DWORD     ?
  dwObj             DWORD     ?
  dwHow             DWORD     ?
DIPROPHEADER ends

DIPROPDWORD struct
  diph              DIPROPHEADER  <>
  dwData            DWORD     ?
DIPROPDWORD ends

DIPROPRANGE struct
  diph              DIPROPHEADER  <>
  lMin              SDWORD    ?
  lMax              SDWORD    ?
DIPROPRANGE ends

DIMOUSESTATE struct
  lX                SDWORD    ?
  lY                SDWORD    ?
  lZ                SDWORD    ?
  rgbButtons        BYTE      4 dup(?)
DIMOUSESTATE ends

DIJOYSTATE struct
  lX                SDWORD    ?
  lY                SDWORD    ?
  lZ                SDWORD    ?
  lRx               SDWORD    ?
  lRy               SDWORD    ?
  lRz               SDWORD    ?
  rglSlider         SDWORD    2 dup(?)
  rgdwPOV           DWORD     4 dup(?)
  rgbButtons        BYTE      32 dup(?)
DIJOYSTATE ends

;Scan codes (DIK_xxx) used by the demos
DIK_ESCAPE                equ   01h
DIK_UP                    equ   0C8h
DIK_DOWN                  equ   0D0h
DIK_LEFT                  equ   0CBh
DIK_RIGHT                 equ   0CDh
DIK_NUMPAD2               equ   50h
DIK_NUMPAD4               equ   4Bh
DIK_NUMPAD6               equ   4Dh
DIK_NUMPAD8               equ   48h

externdef c_dfDIKeyboard:BYTE                           ;DIDATAFORMAT
externdef c_dfDIMouse:BYTE
externdef c_dfDIJoystick:BYTE
externdef GUID_SysKeyboard:GUID
externdef GUID_SysMouse:GUID
externdef IID_IDirectInput8W:GUID

DirectInput8Create proto WIN_STD_CALL_CONV :POINTER, :DWORD, :POINTER, :POINTER, :POINTER


COM_INTERFACE_BEG IDirectInputDevice8W,, <54D41081-DC15-4833-A41B-748F73A38179>
  COM_MTD_STD QueryInterface,           POINTER, POINTER
  COM_MTD_STD AddRef
  COM_MTD_STD Release
  COM_MTD_STD GetCapabilities,          POINTER
  COM_MTD_STD EnumObjects,              POINTER, POINTER, DWORD
  COM_MTD_STD GetProperty,              POINTER, POINTER
  COM_MTD_STD SetProperty,              POINTER, POINTER
  COM_MTD_STD Acquire
  COM_MTD_STD Unacquire
  COM_MTD_STD GetDeviceState,           DWORD, POINTER
  COM_MTD_STD GetDeviceData,            DWORD, POINTER, POINTER, DWORD
  COM_MTD_STD SetDataFormat,            POINTER
  COM_MTD_STD SetEventNotification,     POINTER
  COM_MTD_STD SetCooperativeLevel,      POINTER, DWORD
  COM_MTD_STD GetObjectInfo,            POINTER, DWORD, DWORD
  COM_MTD_STD GetDeviceInfo,            POINTER
  COM_MTD_STD RunControlPanel,          POINTER, DWORD
  COM_MTD_STD Initialize,               POINTER, DWORD, POINTER
  COM_MTD_STD CreateEffect,             POINTER, POINTER, POINTER, POINTER
  COM_MTD_STD EnumEffects,              POINTER, POINTER, DWORD
  COM_MTD_STD GetEffectInfo,            POINTER, POINTER
  COM_MTD_STD GetForceFeedbackState,    POINTER
  COM_MTD_STD SendForceFeedbackCommand, DWORD
  COM_MTD_STD EnumCreatedEffectObjects, POINTER, POINTER, DWORD
  COM_MTD_STD Escape,                   POINTER
  COM_MTD_STD Poll
  COM_MTD_STD SendDeviceData,           DWORD, POINTER, POINTER, DWORD
  COM_MTD_STD EnumEffectsInFile,        POINTER, POINTER, POINTER, DWORD
  COM_MTD_STD WriteEffectToFile,        POINTER, DWORD, POINTER, DWORD
  COM_MTD_STD BuildActionMap,           POINTER, POINTER, DWORD
  COM_MTD_STD SetActionMap,             POINTER, POINTER, DWORD
  COM_MTD_STD GetImageInfo,             POINTER
COM_INTERFACE_END

COM_INTERFACE_BEG IDirectInput8W,, <BF798031-483A-4DA2-AA99-5D64ED369700>
  COM_MTD_STD QueryInterface,         POINTER, POINTER
  COM_MTD_STD AddRef
  COM_MTD_STD Release
  COM_MTD_STD CreateDevice,           POINTER, POINTER, POINTER
  COM_MTD_STD EnumDevices,            DWORD, POINTER, POINTER, DWORD
  COM_MTD_STD GetDeviceStatus,        POINTER
  COM_MTD_STD RunControlPanel,        POINTER, DWORD
  COM_MTD_STD Initialize,             POINTER, DWORD
  COM_MTD_STD FindDevice,             POINTER, POINTER, POINTER
  COM_MTD_STD EnumDevicesBySemantics, POINTER, POINTER, POINTER, POINTER, DWORD
  COM_MTD_STD ConfigureDevices,       POINTER, POINTER, DWORD, POINTER
COM_INTERFACE_END
