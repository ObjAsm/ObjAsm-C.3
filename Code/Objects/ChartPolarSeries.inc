; ==================================================================================================
; Title:      ChartPolarSeries.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm support of ChartPolarSeries objects.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
; ==================================================================================================



; ==================================================================================================
;    ChartPolarSeries implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     ChartPolarSeries.Draw
; Purpose:    Draw the series representation and create the InfoAreas.
; Arguments:  Arg1: hDC.
; Return:     Nothing.
; Note:       - Consecutive points on the same pixel are drawn once.
;             - The decimation of ChartXYSeries works on pixel columns and is not used here.

Method ChartPolarSeries.Draw, uses xbx xdi xsi, hDC:HDC
  local hRgn:HRGN, hPrevRgn:HRGN, dHadClipRgn:DWORD, hPrvPen:HPEN, hPrvBrush:HBRUSH
  local dPoints:DWORD, dEnd:DWORD, dIndex:DWORD, dSmooth:DWORD, dLineColor:DWORD, dArgb:DWORD
  local pGraphics:POINTER, pGpPen:POINTER, fPenWidth:REAL4, pFirst:POINTER, dChunk:DWORD
  local PntF:CHT_POINTF, PntI:POINT, PntLast:POINT, sdRight:SDWORD, sdBottom:SDWORD, dBytes:DWORD

  SetObject xsi
  ExitMethod .if [xsi].dDataCount == 0
  mov xcx, [xsi].pOwner
  mov xdi, [xcx].$Obj(Collection).pOwner                ;xdi -> ChartPolarWnd
  assume xdi:$ObjPtr(ChartPolarWnd)

  mov eax, [xsi].dDataFrom
  add eax, [xsi].dDataCount
  mov dEnd, eax

  ;Clip drawing to the plot circle
  mov hPrevRgn, $invoke(CreateRectRgn, 0, 0, 0, 0)      ;GetClipRgn needs an existing region
  mov dHadClipRgn, $32($invoke(GetClipRgn, hDC, hPrevRgn))
  mov eax, [xdi].PlotRect.right
  mov ecx, [xdi].PlotRect.bottom
  add eax, 2                                            ;Cover the pixels of the border ring
  add ecx, 2
  mov sdRight, eax
  mov sdBottom, ecx
  mov hRgn, $invoke(CreateEllipticRgn, [xdi].PlotRect.left, [xdi].PlotRect.top, sdRight, sdBottom)
  invoke SelectClipRgn, hDC, hRgn

  .ifBitSet [xsi].dFlags, CHT_SERIES_SHOW_DEPICTION
    ;One additional point may be needed to close the line
    mov eax, [xsi].dDataCount
    inc eax
    shl eax, $Log2(sizeof(POINT))                       ;POINT and CHT_POINTF have the same size
    mov dBytes, eax
    OCall xsi.DecGrow, addr [xsi].pDecBuffer, addr [xsi].dDecCapacity, dBytes
    .if xax != NULL
      mov dSmooth, FALSE
      .ifBitSet [xdi].dFlags, CHT_WND_ANTIALIAS
        .if ([xdi].dGdipStarted != FALSE) && ([xsi].dDataCount <= CHT_AA_MAX_POINTS) && \
            ([xsi].Setup.dLineStyle != PS_NULL)
          mov dSmooth, TRUE
        .endif
      .endif

      ;Build the polyline
      m2z dPoints
      mov PntLast.x, 80000000h
      mov PntLast.y, 80000000h
      m2m dIndex, [xsi].dDataFrom, eax
      mov eax, dIndex
      .while eax < dEnd
        OCall xsi.ItemAt, 0, dIndex
        fld CHT_FLOAT ptr [xax + sizeof(CHT_FLOAT)]
        fld CHT_FLOAT ptr [xax]
        invoke ChtPolarMap, xdi, addr PntF
        fld PntF.x
        fistp PntI.x
        fld PntF.y
        fistp PntI.y
        mov eax, PntI.x
        mov ecx, PntI.y
        .if (eax != PntLast.x) || (ecx != PntLast.y)
          mov PntLast.x, eax
          mov PntLast.y, ecx
          .if dSmooth != FALSE
            mov eax, DWORD ptr PntF.x
            mov ecx, DWORD ptr PntF.y
          .endif
          mov edx, dPoints
          mov xbx, [xsi].pDecBuffer
          lea xbx, [xbx + xdx*sizeof(POINT)]
          mov DWORD ptr [xbx], eax
          mov DWORD ptr [xbx + sizeof(DWORD)], ecx
          inc dPoints
        .endif
        inc dIndex
        mov eax, dIndex
      .endw
      .ifBitSet [xsi].dFlags, CHT_SERIES_CLOSED
        .if dPoints > 2
          mov xbx, [xsi].pDecBuffer
          mov edx, dPoints
          mov eax, DWORD ptr [xbx]
          mov ecx, DWORD ptr [xbx + sizeof(DWORD)]
          lea xbx, [xbx + xdx*sizeof(POINT)]
          mov DWORD ptr [xbx], eax
          mov DWORD ptr [xbx + sizeof(DWORD)], ecx
          inc dPoints
        .endif
      .endif

      mov eax, $RGB(000,000,000)
      .ifBitSet [xdi].dFlags, CHT_WND_COLOR
        mov eax, [xsi].Setup.LineColor
      .endif
      mov dLineColor, eax

      .if dPoints > 1
        .if dSmooth != FALSE
          invoke GdipCreateFromHDC, hDC, addr pGraphics
          .if eax == CHT_GDIP_OK
            invoke GdipSetSmoothingMode, pGraphics, CHT_GDIP_SMOOTHING_AA8X8
            .if eax != CHT_GDIP_OK
              invoke GdipSetSmoothingMode, pGraphics, CHT_GDIP_SMOOTHING_AA
            .endif
            invoke GdipSetClipHrgn, pGraphics, hRgn, CHT_GDIP_COMBINE_REPLACE
            .if [xsi].Setup.dLineWidth <= 1
              fld cChtAaThinWidth                       ;Same width as ChartXYSeries
            .else
              fild [xsi].Setup.dLineWidth
            .endif
            fstp fPenWidth
            mov eax, dLineColor
            bswap eax
            shr eax, 8
            or eax, 0FF000000h
            mov dArgb, eax
            invoke GdipCreatePen1, dArgb, fPenWidth, CHT_GDIP_UNIT_PIXEL, addr pGpPen
            .if eax == CHT_GDIP_OK
              mov eax, [xsi].Setup.dLineStyle
              .if (eax != PS_SOLID) && (eax <= PS_DASHDOTDOT)
                invoke GdipSetPenDashStyle, pGpPen, eax
              .else
                invoke GdipSetPenStartCap, pGpPen, CHT_GDIP_LINECAP_ROUND
                invoke GdipSetPenEndCap, pGpPen, CHT_GDIP_LINECAP_ROUND
              .endif
              invoke GdipSetPenLineJoin, pGpPen, CHT_GDIP_LINEJOIN_ROUND

              ;Chunks share their end points. GDI+ gets slow on long polylines.
              m2m pFirst, [xsi].pDecBuffer, xax
              .while dPoints > 1
                mov eax, dPoints
                .if eax > CHT_AA_CHUNK
                  mov eax, CHT_AA_CHUNK
                .endif
                mov dChunk, eax
                invoke GdipDrawLines, pGraphics, pGpPen, pFirst, dChunk
                mov eax, dChunk
                dec eax
                sub dPoints, eax
                shl eax, $Log2(sizeof(CHT_POINTF))
                add pFirst, xax
              .endw
              invoke GdipDeletePen, pGpPen
            .endif
            invoke GdipDeleteGraphics, pGraphics
          .endif
        .else
          invoke CreatePen, [xsi].Setup.dLineStyle, [xsi].Setup.dLineWidth, dLineColor
          mov hPrvPen, $invoke(SelectObject, hDC, xax)
          invoke Polyline, hDC, [xsi].pDecBuffer, dPoints
          invoke DeleteObject, $invoke(SelectObject, hDC, hPrvPen)
        .endif
      .endif
    .endif
  .endif

  ;Draw the markers of all points inside of the radius range
  .ifBitSet [xsi].dFlags, CHT_SERIES_SHOW_MARKER
    mov eax, $RGB(000,000,000)
    .ifBitSet [xdi].dFlags, CHT_WND_COLOR
      mov eax, [xsi].Setup.MarkerBorderColor
    .endif
    invoke CreatePen, PS_SOLID, [xsi].Setup.dMarkerBorderWidth, eax
    mov hPrvPen, $invoke(SelectObject, hDC, xax)
    mov eax, $RGB(255,255,255)
    .ifBitSet [xdi].dFlags, CHT_WND_COLOR
      mov eax, [xsi].Setup.MarkerFillColor
    .endif
    invoke CreateSolidBrush, eax
    mov hPrvBrush, $invoke(SelectObject, hDC, xax)

    mov PntLast.x, 80000000h
    mov PntLast.y, 80000000h
    m2m dIndex, [xsi].dDataFrom, eax
    mov eax, dIndex
    .while eax < dEnd
      OCall xsi.ItemAt, 0, dIndex
      fld [xdi].ScaleY1.fScaleMax
      fld [xdi].ScaleY1.fScaleMin
      fld CHT_FLOAT ptr [xax + sizeof(CHT_FLOAT)]       ;Value | Min | Max
      xor ebx, ebx
      fcomi st(0), st(1)
      .if !CARRY?                                       ;Value >= Min
        fcomi st(0), st(2)
        .if CARRY? || ZERO?                             ;Value <= Max
          inc ebx
        .endif
      .endif
      fstp st(2)
      fUnload                                           ;Value
      fld CHT_FLOAT ptr [xax]                           ;Angle | Value
      invoke ChtPolarMap, xdi, addr PntF
      fld PntF.x
      fistp PntI.x
      fld PntF.y
      fistp PntI.y
      mov eax, PntI.x
      mov ecx, PntI.y
      .if (ebx != 0) && ((eax != PntLast.x) || (ecx != PntLast.y))
        mov PntLast.x, eax
        mov PntLast.y, ecx
        OCall xsi.DrawMarkerAt, hDC, PntI.x, PntI.y

        ;Create an ChartInfoArea for each visible marker
        MemAlloc sizeof(ChartInfoArea)
        .if xax != NULL
          mov xbx, xax
          mov edx, [xsi].Setup.dMarkerSize
          mov ecx, PntI.x
          shr edx, 1
          sub ecx, edx
          mov [xbx].ChartInfoArea.Rect.left, ecx
          add ecx, [xsi].Setup.dMarkerSize
          mov [xbx].ChartInfoArea.Rect.right, ecx
          mov ecx, PntI.y
          sub ecx, edx
          mov [xbx].ChartInfoArea.Rect.top, ecx
          add ecx, [xsi].Setup.dMarkerSize
          mov [xbx].ChartInfoArea.Rect.bottom, ecx
          m2m [xbx].ChartInfoArea.dDataIndex, dIndex, ecx
          mov [xbx].ChartInfoArea.pSeries, xsi
          OCall [xdi].InfoAreas::DataCollection.Insert, xbx
        .endif
      .endif
      inc dIndex
      mov eax, dIndex
    .endw
    invoke DeleteObject, $invoke(SelectObject, hDC, hPrvPen)
    invoke DeleteObject, $invoke(SelectObject, hDC, hPrvBrush)
  .endif

  .if dHadClipRgn == 1
    invoke SelectClipRgn, hDC, hPrevRgn
  .else
    invoke SelectClipRgn, hDC, NULL
  .endif
  invoke DeleteObject, hPrevRgn
  invoke DeleteObject, hRgn
  assume xdi:NOTHING
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartPolarSeries.GetToolTipText
; Purpose:    Return a string with information about a data point.
; Arguments:  Arg1: -> Destination buffer. Max 1024 chars.
;             Arg2: Data index into ChartPolarSeries.
; Return:     Nothing.

Method ChartPolarSeries.GetToolTipText, uses xbx xdi xsi, pBuffer:PSTRING, dDataIndex:DWORD
  local cAngle[20]:CHR, cRadius[20]:CHR

  SetObject xsi
  OCall xsi.ItemAt, 0, dDataIndex
  fld CHT_FLOAT ptr [xax]
  fld CHT_FLOAT ptr [xax + sizeof(CHT_FLOAT)]
  invoke St0ToStr, addr cRadius, 0, 7, f_NOR or f_TRIM
  fUnload
  invoke St0ToStr, addr cAngle, 0, 7, f_NOR or f_TRIM
  fUnload

  mov xcx, [xsi].pOwner
  mov xdx, [xcx].$Obj(Collection).pOwner
  mov xbx, [xdx].$Obj(ChartPolarWnd).ScaleX.pUnit
  mov xdi, [xdx].$Obj(ChartPolarWnd).ScaleY1.pUnit
  invoke wsprintf, pBuffer, $OfsCStr("Series Name: %s", CRLF, "Description: %s", CRLF, \
                                     "  Angle = %s %s", CRLF, "  Radius = %s %s"), \
                   [xsi].pName, [xsi].pDescription, addr cAngle, xbx, addr cRadius, xdi
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartPolarSeries.Init
; Purpose:    Initialize the ChartPolarSeries object.
; Arguments:  Arg1: -> Owner object = ChartPolarWnd.Data
;             Arg2: Capacity in data points.
; Return:     Nothing.

Method ChartPolarSeries.Init, uses xsi, pOwner:POINTER, dCapacity:DWORD
  SetObject xsi
  ACall xsi.Init, pOwner, dCapacity
  BitClr [xsi].dFlags, CHT_SERIES_USE_Y2                ;There is only one radius scale
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartPolarSeries.Load
; Purpose:    Load buffer data from a stream object.
; Arguments:  Arg1: -> Stream object.
;             Arg2: -> Deserialization info.
; Return:     Nothing.

Method ChartPolarSeries.Load, uses xsi, pStream:$ObjPtr(Stream), pDeserInfo:PDESER_INFO
  SetObject xsi
  ACall xsi.Load, pStream
  mov [xsi].dDataFrom, $32($OCall(pStream::Stream.BinRead32))
  mov [xsi].dDataCount, $32($OCall(pStream::Stream.BinRead32))
  mov [xsi].dFlags, $32($OCall(pStream::Stream.BinRead32))
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     ChartPolarSeries.Store
; Purpose:    Store buffer data to a stream object.
; Arguments:  Arg1: -> Stream object.
; Return:     Nothing.
; Note:       ChartSeries does not store the data range and the flags.

Method ChartPolarSeries.Store, uses xsi, pStream:$ObjPtr(Stream)
  SetObject xsi
  ACall xsi.Store, pStream
  OCall pStream::Stream.BinWrite32, [xsi].dDataFrom
  OCall pStream::Stream.BinWrite32, [xsi].dDataCount
  OCall pStream::Stream.BinWrite32, [xsi].dFlags
MethodEnd
