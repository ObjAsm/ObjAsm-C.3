; ==================================================================================================
; Title:      WebCamDS_DShow.inc
; Author:     G. Friedrich
; Version:    See WebCamDS.asm
; Purpose:    DirectShow definitions used by this application (from strmif.h, control.h, vmr9.h and
;             uuids.h of the Windows SDK). Methods that are not used are only declared as pointers.
; ==================================================================================================


.const
DefGUID CLSID_SystemDeviceEnum,         <62BE5D10-60EB-11d0-BD3B-00A0C911CE86>
DefGUID CLSID_VideoInputDeviceCategory, <860BB310-5D01-11d0-BD3B-00A0C911CE86>
DefGUID CLSID_AudioInputDeviceCategory, <33D9A762-90C8-11d0-BD43-00A0C911CE86>
DefGUID CLSID_FilterGraph,              <E436EBB3-524F-11CE-9F53-0020AF0BA770>
DefGUID CLSID_CaptureGraphBuilder2,     <BF87B6E1-8C27-11d0-B3F0-00AA003761C5>
DefGUID CLSID_VideoMixingRenderer9,     <51B4ABF3-748F-4E3B-A276-C828330E926A>

DefGUID IID_ICreateDevEnum,             <29840822-5B84-11D0-BD3B-00A0C911CE86>
DefGUID IID_IPropertyBag,               <55272A00-42CB-11CE-8135-00AA004BB851>
DefGUID IID_ISpecifyPropertyPages,      <B196B28B-BAB4-101A-B69C-00AA00341D07>
DefGUID IID_IBaseFilter,                <56A86895-0AD4-11CE-B03A-0020AF0BA770>
DefGUID IID_IMediaFilter,               <56A86899-0AD4-11CE-B03A-0020AF0BA770>
DefGUID IID_IGraphBuilder,              <56A868A9-0AD4-11CE-B03A-0020AF0BA770>
DefGUID IID_IMediaControl,              <56A868B1-0AD4-11CE-B03A-0020AF0BA770>
DefGUID IID_IMediaEventEx,              <56A868C0-0AD4-11CE-B03A-0020AF0BA770>
DefGUID IID_ICaptureGraphBuilder2,      <93E5A4E0-2D50-11d2-ABFA-00A0C9C6E38D>
DefGUID IID_IAMStreamConfig,            <C6E13340-30AC-11d0-A18C-00A0C9118956>
DefGUID IID_IVMRFilterConfig9,          <5A804648-4F66-4867-9C43-4F5C822CF1B8>
DefGUID IID_IVMRWindowlessControl9,     <8F537D09-F85E-4414-B23B-502E54C79927>

DefGUID MEDIATYPE_Video,                <73646976-0000-0010-8000-00AA00389B71>
DefGUID MEDIATYPE_Audio,                <73647561-0000-0010-8000-00AA00389B71>
DefGUID MEDIASUBTYPE_Avi,               <E436EB88-524F-11CE-9F53-0020AF0BA770>
DefGUID FORMAT_VideoInfo,               <05589F80-C356-11CE-BF01-00AA0055595A>
DefGUID PIN_CATEGORY_CAPTURE,           <FB6C4281-0353-11D1-905F-0000C0CC16BA>
DefGUID PIN_CATEGORY_PREVIEW,           <FB6C4282-0353-11D1-905F-0000C0CC16BA>

EC_ERRORABORT                 equ       03h
EC_DEVICE_LOST                equ       1Fh
VFW_E_CANNOT_CONNECT          equ       80040217h
VMR9Mode_Windowless           equ       2
VMR9ARMode_LetterBox          equ       1

AM_MEDIA_TYPE struct
  majortype                   GUID      <>
  subtype                     GUID      <>
  bFixedSizeSamples           DWORD     ?
  bTemporalCompression        DWORD     ?
  lSampleSize                 DWORD     ?
  formattype                  GUID      <>
if TARGET_BITNESS eq 64
                              DWORD     ?
endif
  pUnk                        POINTER   ?
  cbFormat                    DWORD     ?
if TARGET_BITNESS eq 64
                              DWORD     ?
endif
  pbFormat                    POINTER   ?
AM_MEDIA_TYPE ends

VIDEOINFOHEADER struct
  rcSource                    RECT      <>
  rcTarget                    RECT      <>
  dwBitRate                   DWORD     ?
  dwBitErrorRate              DWORD     ?
  AvgTimePerFrame             DWORD     ?, ?            ;64-bit value in units of 100 ns
  bmiHeader                   BITMAPINFOHEADER <>
VIDEOINFOHEADER ends

VIDEO_STREAM_CONFIG_CAPS struct
                              DWORD     26 dup(?)       ;Not used here
  MinFrameInterval            DWORD     ?, ?            ;64-bit value in units of 100 ns
  MaxFrameInterval            DWORD     ?, ?
  MinBitsPerSecond            DWORD     ?
  MaxBitsPerSecond            DWORD     ?
VIDEO_STREAM_CONFIG_CAPS ends

ICreateDevEnumVtbl struct
  ??Interface equ <ICreateDevEnumVtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  STD_METHOD CreateClassEnumerator, :POINTER, :POINTER, :POINTER, :DWORD
  ??Interface equ <>
ICreateDevEnumVtbl ends

IBaseFilterVtbl struct
  ??Interface equ <IBaseFilterVtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  ??Interface equ <>
IBaseFilterVtbl ends

IMediaFilterVtbl struct
  ??Interface equ <IMediaFilterVtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  _GetClassID                  POINTER   ?
  _Stop                        POINTER   ?
  _Pause                       POINTER   ?
  _Run                         POINTER   ?
  _GetState                    POINTER   ?
  STD_METHOD SetSyncSource, :POINTER, :POINTER
  _GetSyncSource               POINTER   ?
  ??Interface equ <>
IMediaFilterVtbl ends

IGraphBuilderVtbl struct
  ??Interface equ <IGraphBuilderVtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  STD_METHOD AddFilter, :POINTER, :POINTER, :POINTER
  STD_METHOD RemoveFilter, :POINTER, :POINTER
  _EnumFilters                 POINTER   ?
  _FindFilterByName            POINTER   ?
  _ConnectDirect               POINTER   ?
  _Reconnect                   POINTER   ?
  _Disconnect                  POINTER   ?
  _SetDefaultSyncSource        POINTER   ?
  _Connect                     POINTER   ?
  _Render                      POINTER   ?
  _RenderFile                  POINTER   ?
  _AddSourceFilter             POINTER   ?
  _SetLogFile                  POINTER   ?
  _Abort                       POINTER   ?
  _ShouldOperationContinue     POINTER   ?
  ??Interface equ <>
IGraphBuilderVtbl ends

ICaptureGraphBuilder2Vtbl struct
  ??Interface equ <ICaptureGraphBuilder2Vtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  STD_METHOD SetFiltergraph, :POINTER, :POINTER
  _GetFiltergraph              POINTER   ?
  STD_METHOD SetOutputFileName, :POINTER, :POINTER, :POINTER, :POINTER, :POINTER
  STD_METHOD FindInterface, :POINTER, :POINTER, :POINTER, :POINTER, :POINTER, :POINTER
  STD_METHOD RenderStream, :POINTER, :POINTER, :POINTER, :POINTER, :POINTER, :POINTER
  _ControlStream               POINTER   ?
  _AllocCapFile                POINTER   ?
  _CopyCaptureFile             POINTER   ?
  _FindPin                     POINTER   ?
  ??Interface equ <>
ICaptureGraphBuilder2Vtbl ends

IAMStreamConfigVtbl struct
  ??Interface equ <IAMStreamConfigVtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  STD_METHOD SetFormat, :POINTER, :POINTER
  STD_METHOD GetFormat, :POINTER, :POINTER
  STD_METHOD GetNumberOfCapabilities, :POINTER, :POINTER, :POINTER
  STD_METHOD GetStreamCaps, :POINTER, :DWORD, :POINTER, :POINTER
  ??Interface equ <>
IAMStreamConfigVtbl ends

IMediaControlVtbl struct
  ??Interface equ <IMediaControlVtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  _GetTypeInfoCount            POINTER   ?
  _GetTypeInfo                 POINTER   ?
  _GetIDsOfNames               POINTER   ?
  _Invoke                      POINTER   ?
  STD_METHOD Run, :POINTER
  STD_METHOD Pause, :POINTER
  STD_METHOD Stop, :POINTER
  STD_METHOD GetState, :POINTER, :DWORD, :POINTER
  _RenderFile                  POINTER   ?
  _AddSourceFilter             POINTER   ?
  _get_FilterCollection        POINTER   ?
  _get_RegFilterCollection     POINTER   ?
  _StopWhenReady               POINTER   ?
  ??Interface equ <>
IMediaControlVtbl ends

IMediaEventExVtbl struct
  ??Interface equ <IMediaEventExVtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  _GetTypeInfoCount            POINTER   ?
  _GetTypeInfo                 POINTER   ?
  _GetIDsOfNames               POINTER   ?
  _Invoke                      POINTER   ?
  _GetEventHandle              POINTER   ?
  STD_METHOD GetEvent, :POINTER, :POINTER, :POINTER, :POINTER, :DWORD
  _WaitForCompletion           POINTER   ?
  _CancelDefaultHandling       POINTER   ?
  _RestoreDefaultHandling      POINTER   ?
  STD_METHOD FreeEventParams, :POINTER, :DWORD, :POINTER, :POINTER
  STD_METHOD SetNotifyWindow, :POINTER, :POINTER, :DWORD, :POINTER
  _SetNotifyFlags              POINTER   ?
  _GetNotifyFlags              POINTER   ?
  ??Interface equ <>
IMediaEventExVtbl ends

IVMRFilterConfig9Vtbl struct
  ??Interface equ <IVMRFilterConfig9Vtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  _SetImageCompositor          POINTER   ?
  _SetNumberOfStreams          POINTER   ?
  _GetNumberOfStreams          POINTER   ?
  _SetRenderingPrefs           POINTER   ?
  _GetRenderingPrefs           POINTER   ?
  STD_METHOD SetRenderingMode, :POINTER, :DWORD
  _GetRenderingMode            POINTER   ?
  ??Interface equ <>
IVMRFilterConfig9Vtbl ends

IVMRWindowlessControl9Vtbl struct
  ??Interface equ <IVMRWindowlessControl9Vtbl>
  STD_METHOD QueryInterface, :POINTER, :POINTER, :POINTER
  STD_METHOD AddRef, :POINTER
  STD_METHOD Release, :POINTER
  STD_METHOD GetNativeVideoSize, :POINTER, :POINTER, :POINTER, :POINTER, :POINTER
  _GetMinIdealVideoSize        POINTER   ?
  _GetMaxIdealVideoSize        POINTER   ?
  STD_METHOD SetVideoPosition, :POINTER, :POINTER, :POINTER
  _GetVideoPosition            POINTER   ?
  _GetAspectRatioMode          POINTER   ?
  STD_METHOD SetAspectRatioMode, :POINTER, :DWORD
  STD_METHOD SetVideoClippingWindow, :POINTER, :HWND
  STD_METHOD RepaintVideo, :POINTER, :HWND, :HDC
  STD_METHOD DisplayModeChanged, :POINTER
  STD_METHOD GetCurrentImage, :POINTER, :POINTER
  _SetBorderColor              POINTER   ?
  _GetBorderColor              POINTER   ?
  ??Interface equ <>
IVMRWindowlessControl9Vtbl ends

AMGetErrorTextW proto WIN_STD_CALL_CONV :DWORD, :POINTER, :DWORD
