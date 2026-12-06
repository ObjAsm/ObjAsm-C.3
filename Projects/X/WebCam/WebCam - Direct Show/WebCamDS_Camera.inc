; ==================================================================================================
; Title:      WebCamDS_Camera.inc
; Author:     G. Friedrich
; Version:    See WebCamDS.asm
; Purpose:    Camera object: DirectShow capture graph with preview, picture and video capture.
; ==================================================================================================


MAX_CAMERAS         equ   16
MAX_FORMATS         equ   96
MAX_CAMERA_NAME     equ   128
WM_GRAPHNOTIFY      equ   WM_APP + 1

CAMERA_INFO struct
  pMoniker          POINTER   ?                         ;-> IMoniker
  cName             CHRW      MAX_CAMERA_NAME dup(?)
CAMERA_INFO ends

FORMAT_INFO struct
  dCapsIndex        DWORD     ?                         ;Index used with IAMStreamConfig.GetStreamCaps
  dWidth            DWORD     ?
  dHeight           DWORD     ?
  dFourCC           DWORD     ?                         ;First DWORD of the media subtype
  dInterval         DWORD     ?                         ;Shortest frame interval in units of 100 ns
FORMAT_INFO ends

Object Camera, , Primer
  RedefineMethod    Init,           POINTER, HWND       ;-> Owner object, window that shows the video
  RedefineMethod    Done

  VirtualMethod     Close
  VirtualMethod     GetCurrent                          ;eax = Index of the open camera or -1
  VirtualMethod     HandleEvents
  VirtualMethod     LoadFormats
  VirtualMethod     Open,           DWORD, PSTRINGW     ;Format index or -1, -> AVI file name or NULL
  VirtualMethod     Refresh                             ;Enumerate the cameras
  VirtualMethod     RenderOther
  VirtualMethod     RenderSound
  VirtualMethod     Resize
  VirtualMethod     SavePicture,    PSTRINGW            ;-> BMP file name
  VirtualMethod     Select,         DWORD               ;Camera index
  VirtualMethod     SetFormat
  VirtualMethod     ShowProperties

  DefineVariable    hWnd,           HWND,       0
  DefineVariable    pMoniker,       POINTER,    NULL    ;Selected camera
  DefineVariable    cName,          CHRW,       MAX_CAMERA_NAME dup(0)
  DefineVariable    pGraph,         POINTER,    NULL
  DefineVariable    pBuilder,       POINTER,    NULL
  DefineVariable    pSource,        POINTER,    NULL
  DefineVariable    pConfig,        POINTER,    NULL
  DefineVariable    pRenderer,      POINTER,    NULL
  DefineVariable    pWindowless,    POINTER,    NULL    ;Not NULL if a camera is connected
  DefineVariable    pControl,       POINTER,    NULL
  DefineVariable    pEvent,         POINTER,    NULL
  DefineVariable    pMux,           POINTER,    NULL    ;Not NULL while a video is recorded
  DefineVariable    dWidth,         DWORD,      0       ;Current resolution
  DefineVariable    dHeight,        DWORD,      0
  DefineVariable    dFormat,        DWORD,      -1      ;Current format index, -1 = not in the list
  DefineVariable    dSound,         DWORD,      TRUE    ;Record videos with sound
  DefineVariable    dSoundActive,   DWORD,      FALSE   ;The current video is recorded with sound
  DefineVariable    dCameraCount,   DWORD,      0
  DefineVariable    dFormatCount,   DWORD,      0
  DefineVariable    Cameras,        CAMERA_INFO, MAX_CAMERAS dup({})
  DefineVariable    Formats,        FORMAT_INFO, MAX_FORMATS dup({})
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  FreeMediaType
; Purpose:    Release a media type allocated by DirectShow.
; Arguments:  Arg1: -> AM_MEDIA_TYPE.
; Return:     Nothing.

FreeMediaType proc uses xbx pMediaType:POINTER
  mov xbx, pMediaType
  .if xbx != NULL
    .if [xbx].AM_MEDIA_TYPE.pbFormat != NULL
      invoke CoTaskMemFree, [xbx].AM_MEDIA_TYPE.pbFormat
    .endif
    .if [xbx].AM_MEDIA_TYPE.pUnk != NULL
      ICall [xbx].AM_MEDIA_TYPE.pUnk::IUnknown.Release
    .endif
    invoke CoTaskMemFree, xbx
  .endif
  ret
FreeMediaType endp

; ==================================================================================================
;    Camera implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     Camera.Init
; Purpose:    Initialize the object.
; Arguments:  Arg1: -> Owner object.
;             Arg2: Window that shows the video.
; Return:     Nothing.

Method Camera.Init, uses xsi, pOwner:POINTER, hWnd:HWND
  SetObject xsi
  ACall xsi.Init, pOwner
  m2m [xsi].hWnd, hWnd, xax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.Done
; Purpose:    Finalize the object.
; Arguments:  None.
; Return:     Nothing.

Method Camera.Done, uses xbx xdi xsi
  SetObject xsi
  OCall xsi.Close
  .if [xsi].pMoniker != NULL
    ICall [xsi].pMoniker::IMoniker.Release
    mov [xsi].pMoniker, NULL
  .endif
  lea xdi, [xsi].Cameras
  mov ebx, [xsi].dCameraCount
  .while ebx != 0
    ICall [xdi].CAMERA_INFO.pMoniker::IMoniker.Release
    add xdi, sizeof(CAMERA_INFO)
    dec ebx
  .endw
  mov [xsi].dCameraCount, 0
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.Refresh
; Purpose:    Enumerate the cameras of the system.
; Arguments:  None.
; Return:     Nothing.

Method Camera.Refresh, uses xbx xdi xsi
  local pDevEnum:POINTER, pEnumMoniker:POINTER, pMoniker:POINTER, pPropertyBag:POINTER, Var:VARIANT

  SetObject xsi
  lea xdi, [xsi].Cameras                                ;Release the previous list
  mov ebx, [xsi].dCameraCount
  .while ebx != 0
    ICall [xdi].CAMERA_INFO.pMoniker::IMoniker.Release
    add xdi, sizeof(CAMERA_INFO)
    dec ebx
  .endw
  mov [xsi].dCameraCount, 0

  invoke CoCreateInstance, offset CLSID_SystemDeviceEnum, NULL, CLSCTX_INPROC_SERVER, \
                           offset IID_ICreateDevEnum, addr pDevEnum
  ExitMethod .if FAILED(eax)
  mov pEnumMoniker, NULL                                ;Remains NULL if there is no camera
  ICall pDevEnum::ICreateDevEnum.CreateClassEnumerator, offset CLSID_VideoInputDeviceCategory, \
                                                        addr pEnumMoniker, 0
  ICall pDevEnum::ICreateDevEnum.Release
  .if pEnumMoniker != NULL
    lea xdi, [xsi].Cameras
    .while [xsi].dCameraCount < MAX_CAMERAS
      ICall pEnumMoniker::IEnumMoniker.Next, 1, addr pMoniker, NULL
      .break .if eax != S_OK
      m2m [xdi].CAMERA_INFO.pMoniker, pMoniker, xax     ;Keep this reference
      invoke lstrcpynW, addr [xdi].CAMERA_INFO.cName, $OfsCStrW("Camera"), MAX_CAMERA_NAME
      ICall pMoniker::IMoniker.BindToStorage, NULL, NULL, offset IID_IPropertyBag, addr pPropertyBag
      .if SUCCEEDED(eax)
        invoke VariantInit, addr Var
        ICall pPropertyBag::IPropertyBag.Read, $OfsCStrW("FriendlyName"), addr Var, NULL
        .if SUCCEEDED(eax)
          lea xbx, Var
          .if WORD ptr [xbx] == VT_BSTR
            invoke lstrcpynW, addr [xdi].CAMERA_INFO.cName, POINTER ptr [xbx + 8], MAX_CAMERA_NAME
          .endif
          invoke VariantClear, addr Var
        .endif
        ICall pPropertyBag::IPropertyBag.Release
      .endif
      add xdi, sizeof(CAMERA_INFO)
      inc [xsi].dCameraCount
    .endw
    ICall pEnumMoniker::IEnumMoniker.Release
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.GetCurrent
; Purpose:    Find the open camera in the camera list.
; Arguments:  None.
; Return:     eax = Camera index or -1 if no camera is open or if it is not in the list.

Method Camera.GetCurrent, uses xbx xdi xsi
  SetObject xsi
  .if [xsi].pWindowless != NULL && [xsi].pMoniker != NULL
    lea xdi, [xsi].Cameras
    xor ebx, ebx
    .while ebx < [xsi].dCameraCount
      ICall [xsi].pMoniker::IMoniker.IsEqual, [xdi].CAMERA_INFO.pMoniker
      .if eax == S_OK
        mov eax, ebx
        ExitMethod
      .endif
      add xdi, sizeof(CAMERA_INFO)
      inc ebx
    .endw
  .endif
  mov eax, -1
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.Select
; Purpose:    Connect a camera of the list using its default format.
; Arguments:  Arg1: Camera index.
; Return:     eax = HRESULT.

Method Camera.Select, uses xdi xsi, dIndex:DWORD
  SetObject xsi
  mov eax, dIndex
  .if eax >= [xsi].dCameraCount
    mov eax, E_INVALIDARG
    ExitMethod
  .endif
  OCall xsi.Close
  mov eax, dIndex
  imul eax, eax, sizeof(CAMERA_INFO)
  lea xdi, [xsi].Cameras
  add xdi, xax
  ICall [xdi].CAMERA_INFO.pMoniker::IMoniker.AddRef
  .if [xsi].pMoniker != NULL
    ICall [xsi].pMoniker::IMoniker.Release
  .endif
  m2m [xsi].pMoniker, [xdi].CAMERA_INFO.pMoniker, xax
  invoke lstrcpynW, addr [xsi].cName, addr [xdi].CAMERA_INFO.cName, MAX_CAMERA_NAME
  OCall xsi.Open, -1, NULL
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.Open
; Purpose:    Build and start the filter graph for the selected camera.
; Arguments:  Arg1: Format index or -1 to use the default format of the camera.
;             Arg2: -> AVI file name to record a video or NULL for the preview only.
; Return:     eax = HRESULT. On failure, the camera is closed.

Method Camera.Open, uses xbx xdi xsi, dNewFormat:DWORD, pFileName:PSTRINGW
  local pVmrConfig:POINTER, pMediaFilter:POINTER, dResult:DWORD

  SetObject xsi
  OCall xsi.Close
  .if [xsi].pMoniker == NULL
    mov eax, E_POINTER
    ExitMethod
  .endif

  .repeat
    ; Filter graph and capture graph builder
    invoke CoCreateInstance, offset CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER, \
                             offset IID_IGraphBuilder, addr [xsi].pGraph
    .break .if FAILED(eax)
    invoke CoCreateInstance, offset CLSID_CaptureGraphBuilder2, NULL, CLSCTX_INPROC_SERVER, \
                             offset IID_ICaptureGraphBuilder2, addr [xsi].pBuilder
    .break .if FAILED(eax)
    ICall [xsi].pBuilder::ICaptureGraphBuilder2.SetFiltergraph, [xsi].pGraph
    .break .if FAILED(eax)

    ; Camera
    ICall [xsi].pMoniker::IMoniker.BindToObject, NULL, NULL, offset IID_IBaseFilter, addr [xsi].pSource
    .break .if FAILED(eax)
    ICall [xsi].pGraph::IGraphBuilder.AddFilter, [xsi].pSource, $OfsCStrW("Camera")
    .break .if FAILED(eax)
    ICall [xsi].pBuilder::ICaptureGraphBuilder2.FindInterface, offset PIN_CATEGORY_CAPTURE, \
          offset MEDIATYPE_Video, [xsi].pSource, offset IID_IAMStreamConfig, addr [xsi].pConfig
    .break .if FAILED(eax)
    OCall xsi.LoadFormats
    m2m [xsi].dFormat, dNewFormat, eax
    OCall xsi.SetFormat
    .break .if FAILED(eax)

    ; Renderer in windowless mode: it draws directly in our window
    invoke CoCreateInstance, offset CLSID_VideoMixingRenderer9, NULL, CLSCTX_INPROC_SERVER, \
                             offset IID_IBaseFilter, addr [xsi].pRenderer
    .break .if FAILED(eax)
    ICall [xsi].pGraph::IGraphBuilder.AddFilter, [xsi].pRenderer, $OfsCStrW("Renderer")
    .break .if FAILED(eax)
    ICall [xsi].pRenderer::IUnknown.QueryInterface, offset IID_IVMRFilterConfig9, addr pVmrConfig
    .break .if FAILED(eax)
    ICall pVmrConfig::IVMRFilterConfig9.SetRenderingMode, VMR9Mode_Windowless
    mov ebx, eax
    ICall pVmrConfig::IVMRFilterConfig9.Release
    mov eax, ebx
    .break .if FAILED(eax)
    ICall [xsi].pRenderer::IUnknown.QueryInterface, offset IID_IVMRWindowlessControl9, \
                                                    addr [xsi].pWindowless
    .break .if FAILED(eax)
    ICall [xsi].pWindowless::IVMRWindowlessControl9.SetVideoClippingWindow, [xsi].hWnd
    .break .if FAILED(eax)
    ICall [xsi].pWindowless::IVMRWindowlessControl9.SetAspectRatioMode, VMR9ARMode_LetterBox

    ; Connect the filters
    .if pFileName != NULL
      ICall [xsi].pBuilder::ICaptureGraphBuilder2.SetOutputFileName, offset MEDIASUBTYPE_Avi, \
                                                  pFileName, addr [xsi].pMux, NULL
      .break .if FAILED(eax)
      ICall [xsi].pBuilder::ICaptureGraphBuilder2.RenderStream, offset PIN_CATEGORY_CAPTURE, \
                            offset MEDIATYPE_Video, [xsi].pSource, NULL, [xsi].pMux
      .break .if FAILED(eax)
      .if [xsi].dSound != FALSE
        OCall xsi.RenderSound                           ;Without microphone, the video has no sound
      .endif
      ICall [xsi].pBuilder::ICaptureGraphBuilder2.RenderStream, offset PIN_CATEGORY_PREVIEW, \
                            offset MEDIATYPE_Video, [xsi].pSource, NULL, [xsi].pRenderer
      .break .if FAILED(eax)
    .else
      ICall [xsi].pBuilder::ICaptureGraphBuilder2.RenderStream, offset PIN_CATEGORY_CAPTURE, \
                            offset MEDIATYPE_Video, [xsi].pSource, NULL, [xsi].pRenderer
      .if FAILED(eax) && dNewFormat == -1
        OCall xsi.RenderOther                           ;e.g. NV12, not supported by the renderer
      .endif
      .break .if FAILED(eax)
      ;Show each frame when it arrives, without waiting for its presentation time
      ICall [xsi].pGraph::IGraphBuilder.QueryInterface, offset IID_IMediaFilter, addr pMediaFilter
      .if SUCCEEDED(eax)
        ICall pMediaFilter::IMediaFilter.SetSyncSource, NULL
        ICall pMediaFilter::IMediaFilter.Release
      .endif
    .endif

    ; Start
    ICall [xsi].pGraph::IGraphBuilder.QueryInterface, offset IID_IMediaEventEx, addr [xsi].pEvent
    .break .if FAILED(eax)
    ICall [xsi].pEvent::IMediaEventEx.SetNotifyWindow, [xsi].hWnd, WM_GRAPHNOTIFY, NULL
    ICall [xsi].pGraph::IGraphBuilder.QueryInterface, offset IID_IMediaControl, addr [xsi].pControl
    .break .if FAILED(eax)
    OCall xsi.Resize
    ICall [xsi].pControl::IMediaControl.Run             ;S_FALSE = the graph is still starting
  .until TRUE

  mov dResult, eax
  .if FAILED(eax)
    OCall xsi.Close
  .endif
  mov eax, dResult
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.Close
; Purpose:    Stop the filter graph and release it. A running video capture is completed.
; Arguments:  None.
; Return:     Nothing.

Method Camera.Close, uses xbx xsi
  SetObject xsi
  .if [xsi].pEvent != NULL
    ICall [xsi].pEvent::IMediaEventEx.SetNotifyWindow, NULL, 0, NULL
  .endif
  .if [xsi].pControl != NULL
    ICall [xsi].pControl::IMediaControl.Stop
  .endif
  for Ifc, <pEvent, pControl, pWindowless, pRenderer, pMux, pConfig, pSource, pBuilder, pGraph>
    .if [xsi].Ifc != NULL
      mov xbx, [xsi].Ifc
      mov [xsi].Ifc, NULL
      ICall xbx::IUnknown.Release
    .endif
  endm
  mov [xsi].dSoundActive, FALSE
  mov [xsi].dFormatCount, 0
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.LoadFormats
; Purpose:    Load the list of video formats offered by the camera, sorted by size.
; Arguments:  None.
; Return:     Nothing.
; Note:       If a format is offered with several frame rates, only the fastest one is used.

Method Camera.LoadFormats, uses xbx xdi xsi
  local dCount:DWORD, dSize:DWORD, dIndex:DWORD, pMediaType:POINTER, Caps:VIDEO_STREAM_CONFIG_CAPS
  local NewFormat:FORMAT_INFO, dFound:DWORD

  SetObject xsi
  mov [xsi].dFormatCount, 0
  ICall [xsi].pConfig::IAMStreamConfig.GetNumberOfCapabilities, addr dCount, addr dSize
  ExitMethod .if FAILED(eax)
  .if dSize != sizeof(VIDEO_STREAM_CONFIG_CAPS)
    ExitMethod
  .endif

  mov dIndex, 0
  .while TRUE
    mov eax, dIndex
    .break .if eax >= dCount
    mov pMediaType, NULL
    ICall [xsi].pConfig::IAMStreamConfig.GetStreamCaps, dIndex, addr pMediaType, addr Caps
    .if eax == S_OK
      mov xbx, pMediaType
      invoke IsGUIDEqual, addr [xbx].AM_MEDIA_TYPE.formattype, offset FORMAT_VideoInfo
      .if eax != FALSE && [xbx].AM_MEDIA_TYPE.cbFormat >= sizeof(VIDEOINFOHEADER)
        m2m NewFormat.dCapsIndex, dIndex, eax
        mov eax, DWORD ptr [xbx].AM_MEDIA_TYPE.subtype
        mov NewFormat.dFourCC, eax
        mov xcx, [xbx].AM_MEDIA_TYPE.pbFormat
        mov eax, [xcx].VIDEOINFOHEADER.bmiHeader.biWidth
        mov NewFormat.dWidth, eax
        mov eax, [xcx].VIDEOINFOHEADER.bmiHeader.biHeight
        .if SDWORD ptr eax < 0                          ;Top-down picture
          neg eax
        .endif
        mov NewFormat.dHeight, eax
        mov eax, Caps.MinFrameInterval
        .if eax < 83333                                 ;Missing or unreal (more than 120 fps)
          mov eax, [xcx].VIDEOINFOHEADER.AvgTimePerFrame
        .endif
        mov NewFormat.dInterval, eax

        ;Search the same format, or the position where the new format must be inserted
        mov dFound, FALSE
        lea xdi, [xsi].Formats
        xor ebx, ebx
        .while ebx < [xsi].dFormatCount
          mov eax, [xdi].FORMAT_INFO.dWidth
          mov ecx, NewFormat.dWidth
          .if eax == ecx
            mov eax, [xdi].FORMAT_INFO.dHeight
            mov ecx, NewFormat.dHeight
            .if eax == ecx
              mov eax, [xdi].FORMAT_INFO.dFourCC
              mov ecx, NewFormat.dFourCC
              .if eax == ecx
                mov dFound, TRUE
              .endif
            .endif
          .endif
          .break .if eax <= ecx
          add xdi, sizeof(FORMAT_INFO)
          inc ebx
        .endw

        .if dFound != FALSE
          mov eax, NewFormat.dInterval
          .if eax < [xdi].FORMAT_INFO.dInterval
            mov [xdi].FORMAT_INFO.dInterval, eax
            mov eax, NewFormat.dCapsIndex
            mov [xdi].FORMAT_INFO.dCapsIndex, eax
          .endif
        .elseif [xsi].dFormatCount < MAX_FORMATS
          mov eax, [xsi].dFormatCount                   ;Make room moving the following formats
          sub eax, ebx
          imul ebx, eax, sizeof(FORMAT_INFO)
          .if ebx != 0
            invoke MemShift, addr [xdi + sizeof(FORMAT_INFO)], xdi, ebx
          .endif
          invoke MemClone, xdi, addr NewFormat, sizeof(FORMAT_INFO)
          inc [xsi].dFormatCount
        .endif
      .endif
      invoke FreeMediaType, pMediaType
    .endif
    inc dIndex
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.SetFormat
; Purpose:    Apply the format dFormat and update dWidth, dHeight and dFormat with the result.
; Arguments:  None.
; Return:     eax = HRESULT.

Method Camera.SetFormat, uses xbx xdi xsi
  local pMediaType:POINTER, pPreview:POINTER, Caps:VIDEO_STREAM_CONFIG_CAPS, dResult:DWORD

  SetObject xsi
  mov eax, [xsi].dFormat
  .if eax < [xsi].dFormatCount
    imul eax, eax, sizeof(FORMAT_INFO)
    lea xdi, [xsi].Formats
    add xdi, xax
    ICall [xsi].pConfig::IAMStreamConfig.GetStreamCaps, [xdi].FORMAT_INFO.dCapsIndex, \
                                                        addr pMediaType, addr Caps
    .if eax != S_OK
      mov eax, E_FAIL
      ExitMethod
    .endif
    mov xbx, pMediaType
    mov xcx, [xbx].AM_MEDIA_TYPE.pbFormat
    mov eax, [xdi].FORMAT_INFO.dInterval
    mov DWORD ptr [xcx].VIDEOINFOHEADER.AvgTimePerFrame, eax
    mov DWORD ptr [xcx].VIDEOINFOHEADER.AvgTimePerFrame[4], 0
    ICall [xsi].pConfig::IAMStreamConfig.SetFormat, pMediaType
    mov dResult, eax
    .if SUCCEEDED(eax)
      ;Some cameras have a separate preview pin
      ICall [xsi].pBuilder::ICaptureGraphBuilder2.FindInterface, offset PIN_CATEGORY_PREVIEW, \
            offset MEDIATYPE_Video, [xsi].pSource, offset IID_IAMStreamConfig, addr pPreview
      .if SUCCEEDED(eax)
        ICall pPreview::IAMStreamConfig.SetFormat, pMediaType
        ICall pPreview::IAMStreamConfig.Release
      .endif
    .endif
    invoke FreeMediaType, pMediaType
    mov eax, dResult
    ExitMethod .if FAILED(eax)
  .endif

  ; Read the format that is used now
  mov [xsi].dFormat, -1
  ICall [xsi].pConfig::IAMStreamConfig.GetFormat, addr pMediaType
  ExitMethod .if FAILED(eax)
  mov xbx, pMediaType
  invoke IsGUIDEqual, addr [xbx].AM_MEDIA_TYPE.formattype, offset FORMAT_VideoInfo
  .if eax != FALSE
    mov xcx, [xbx].AM_MEDIA_TYPE.pbFormat
    mov eax, [xcx].VIDEOINFOHEADER.bmiHeader.biWidth
    mov [xsi].dWidth, eax
    mov eax, [xcx].VIDEOINFOHEADER.bmiHeader.biHeight
    .if SDWORD ptr eax < 0
      neg eax
    .endif
    mov [xsi].dHeight, eax
    mov edx, DWORD ptr [xbx].AM_MEDIA_TYPE.subtype
    lea xdi, [xsi].Formats
    xor ecx, ecx
    .while ecx < [xsi].dFormatCount
      mov eax, [xsi].dWidth
      .if eax == [xdi].FORMAT_INFO.dWidth && edx == [xdi].FORMAT_INFO.dFourCC
        mov eax, [xsi].dHeight
        .if eax == [xdi].FORMAT_INFO.dHeight
          mov [xsi].dFormat, ecx
          .break
        .endif
      .endif
      add xdi, sizeof(FORMAT_INFO)
      inc ecx
    .endw
  .endif
  invoke FreeMediaType, pMediaType
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.RenderOther
; Purpose:    Connect the preview with another format of the same size, if the default format of the
;             camera can not be displayed.
; Arguments:  None.
; Return:     eax = HRESULT.

Method Camera.RenderOther, uses xbx xdi xsi
  local dDefWidth:DWORD, dDefHeight:DWORD, dResult:DWORD

  SetObject xsi
  m2m dDefWidth, [xsi].dWidth, eax
  m2m dDefHeight, [xsi].dHeight, eax
  mov dResult, VFW_E_CANNOT_CONNECT
  lea xdi, [xsi].Formats
  xor ebx, ebx
  .while ebx < [xsi].dFormatCount
    mov eax, [xdi].FORMAT_INFO.dWidth
    mov ecx, [xdi].FORMAT_INFO.dHeight
    .if eax == dDefWidth && ecx == dDefHeight
      mov [xsi].dFormat, ebx
      OCall xsi.SetFormat
      .if SUCCEEDED(eax)
        ICall [xsi].pBuilder::ICaptureGraphBuilder2.RenderStream, offset PIN_CATEGORY_CAPTURE,                               offset MEDIATYPE_Video, [xsi].pSource, NULL, [xsi].pRenderer
      .endif
      mov dResult, eax
      .break .if SUCCEEDED(eax)
    .endif
    add xdi, sizeof(FORMAT_INFO)
    inc ebx
  .endw
  mov eax, dResult
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.RenderSound
; Purpose:    Connect the first microphone of the system with the AVI file.
; Arguments:  None.
; Return:     Nothing. dSoundActive is TRUE on success.

Method Camera.RenderSound, uses xsi
  local pDevEnum:POINTER, pEnumMoniker:POINTER, pMoniker:POINTER, pMicrophone:POINTER

  SetObject xsi
  invoke CoCreateInstance, offset CLSID_SystemDeviceEnum, NULL, CLSCTX_INPROC_SERVER, \
                           offset IID_ICreateDevEnum, addr pDevEnum
  ExitMethod .if FAILED(eax)
  mov pEnumMoniker, NULL
  ICall pDevEnum::ICreateDevEnum.CreateClassEnumerator, offset CLSID_AudioInputDeviceCategory, \
                                                        addr pEnumMoniker, 0
  ICall pDevEnum::ICreateDevEnum.Release
  .if pEnumMoniker != NULL
    ICall pEnumMoniker::IEnumMoniker.Next, 1, addr pMoniker, NULL
    .if eax == S_OK
      ICall pMoniker::IMoniker.BindToObject, NULL, NULL, offset IID_IBaseFilter, addr pMicrophone
      .if SUCCEEDED(eax)
        ICall [xsi].pGraph::IGraphBuilder.AddFilter, pMicrophone, $OfsCStrW("Microphone")
        .if SUCCEEDED(eax)
          ICall [xsi].pBuilder::ICaptureGraphBuilder2.RenderStream, offset PIN_CATEGORY_CAPTURE, \
                                offset MEDIATYPE_Audio, pMicrophone, NULL, [xsi].pMux
          .if SUCCEEDED(eax)
            mov [xsi].dSoundActive, TRUE
          .else
            ICall [xsi].pGraph::IGraphBuilder.RemoveFilter, pMicrophone
          .endif
        .endif
        ICall pMicrophone::IUnknown.Release
      .endif
      ICall pMoniker::IMoniker.Release
    .endif
    ICall pEnumMoniker::IEnumMoniker.Release
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.Resize
; Purpose:    Adapt the video to the client area of the window.
; Arguments:  None.
; Return:     Nothing.

Method Camera.Resize, uses xsi
  local Rct:RECT

  SetObject xsi
  .if [xsi].pWindowless != NULL
    invoke GetClientRect, [xsi].hWnd, addr Rct
    ICall [xsi].pWindowless::IVMRWindowlessControl9.SetVideoPosition, NULL, addr Rct
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.HandleEvents
; Purpose:    Process the events of the filter graph.
; Arguments:  None.
; Return:     eax = HRESULT. A failure means that the camera can not be used any longer.

Method Camera.HandleEvents, uses xsi
  local dCode:DWORD, xParam1:XWORD, xParam2:XWORD, dResult:DWORD

  SetObject xsi
  mov dResult, S_OK
  .while [xsi].pEvent != NULL
    ICall [xsi].pEvent::IMediaEventEx.GetEvent, addr dCode, addr xParam1, addr xParam2, 0
    .break .if FAILED(eax)                              ;No more events
    .if dCode == EC_ERRORABORT
      mov eax, DWORD ptr xParam1
      mov dResult, eax
    .elseif dCode == EC_DEVICE_LOST && DWORD ptr xParam2 == 0
      mov dResult, 8007048Fh                            ;HRESULT of ERROR_DEVICE_NOT_CONNECTED
    .endif
    ICall [xsi].pEvent::IMediaEventEx.FreeEventParams, dCode, xParam1, xParam2
  .endw
  mov eax, dResult
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.SavePicture
; Purpose:    Save the current video frame in a BMP file.
; Arguments:  Arg1: -> File name.
; Return:     eax = HRESULT.

Method Camera.SavePicture, uses xbx xdi xsi, pFileName:PSTRINGW
  local pImage:POINTER, hFile:HANDLE, dWritten:DWORD, dResult:DWORD, dSize:DWORD, bHeader[16]:BYTE

  SetObject xsi
  .if [xsi].pWindowless == NULL
    mov eax, E_POINTER
    ExitMethod
  .endif
  mov pImage, NULL
  ICall [xsi].pWindowless::IVMRWindowlessControl9.GetCurrentImage, addr pImage
  ExitMethod .if FAILED(eax)

  mov xbx, pImage                                       ;xbx -> BITMAPINFOHEADER
  mov edi, [xbx].BITMAPINFOHEADER.biClrUsed             ;edi = size of the header and the colors
  shl edi, 2
  add edi, [xbx].BITMAPINFOHEADER.biSize
  movzx eax, [xbx].BITMAPINFOHEADER.biBitCount
  imul eax, [xbx].BITMAPINFOHEADER.biWidth
  add eax, 31
  shr eax, 5
  shl eax, 2                                            ;Bytes per line
  mov ecx, [xbx].BITMAPINFOHEADER.biHeight
  .if SDWORD ptr ecx < 0
    neg ecx
  .endif
  imul eax, ecx
  add eax, edi
  mov dSize, eax                                        ;Size of the packed DIB

  ; BITMAPFILEHEADER (14 bytes)
  lea xcx, bHeader
  mov BYTE ptr [xcx], "B"
  mov BYTE ptr [xcx + 1], "M"
  add eax, 14
  mov DWORD ptr [xcx + 2], eax
  mov DWORD ptr [xcx + 6], 0
  add edi, 14
  mov DWORD ptr [xcx + 10], edi

  mov dResult, S_OK
  invoke CreateFileW, pFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0
  .if xax != INVALID_HANDLE_VALUE
    mov hFile, xax
    invoke WriteFile, hFile, addr bHeader, 14, addr dWritten, NULL
    .if eax != FALSE
      invoke WriteFile, hFile, pImage, dSize, addr dWritten, NULL
    .endif
    .if eax == FALSE
      invoke GetLastError
      and eax, 0FFFFh
      or eax, 80070000h                                 ;HRESULT_FROM_WIN32
      mov dResult, eax
    .endif
    invoke CloseHandle, hFile
  .else
    invoke GetLastError
    and eax, 0FFFFh
    or eax, 80070000h                                   ;HRESULT_FROM_WIN32
    mov dResult, eax
  .endif
  invoke CoTaskMemFree, pImage
  mov eax, dResult
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Camera.ShowProperties
; Purpose:    Show the property pages of the camera (brightness, focus, exposure, ...).
; Arguments:  None.
; Return:     Nothing.

Method Camera.ShowProperties, uses xsi
  local pPages:POINTER, Pages:CAUUID, pFilter:POINTER

  SetObject xsi
  ExitMethod .if [xsi].pSource == NULL
  ICall [xsi].pSource::IUnknown.QueryInterface, offset IID_ISpecifyPropertyPages, addr pPages
  .if SUCCEEDED(eax)
    ICall pPages::ISpecifyPropertyPages.GetPages, addr Pages
    .if SUCCEEDED(eax)
      ;Own reference: the camera may be lost while the dialog is open
      m2m pFilter, [xsi].pSource, xax
      ICall pFilter::IUnknown.AddRef
      invoke OleCreatePropertyFrame, [xsi].hWnd, 0, 0, addr [xsi].cName, 1, addr pFilter, \
                                     Pages.cElems, Pages.pElems, 0, 0, NULL
      ICall pFilter::IUnknown.Release
      invoke CoTaskMemFree, Pages.pElems
    .endif
    ICall pPages::ISpecifyPropertyPages.Release
  .endif
MethodEnd
