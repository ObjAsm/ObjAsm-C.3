; ==================================================================================================
; Title:      ADE_EditorDisplay.inc
; Author:     G. Friedrich
; Version:    See ADE.asm
; Purpose:    ObjAsm Assembler Development Environment.
; ==================================================================================================


; ==================================================================================================
; EditorDisplay implementation
; ==================================================================================================

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  UpdateScrollBar
; Purpose:    Set the range, page and position of a scrollbar control, only if they have changed.
; Arguments:  Arg1: Scrollbar control HWND.
;             Arg2: Max. value (min. is always 0).
;             Arg3: Page size.
;             Arg4: Position.
;             Arg5: TRUE to enable, FALSE to disable the control.
; Return:     Nothing.

UpdateScrollBar proc hScrollBar:HWND, dMax:DWORD, dPage:DWORD, dPos:DWORD, dEnable:DWORD
  local CurInfo:SCROLLINFO, NewInfo:SCROLLINFO

  .if hScrollBar != 0
    mov CurInfo.cbSize, sizeof SCROLLINFO
    mov CurInfo.fMask, SIF_ALL
    invoke GetScrollInfo, hScrollBar, SB_CTL, addr CurInfo
    mov eax, dMax
    mov ecx, dPage
    mov edx, dPos
    .if CurInfo.nMin != 0 || eax != CurInfo.nMax || ecx != CurInfo.nPage || edx != CurInfo.nPos
      mov NewInfo.cbSize, sizeof SCROLLINFO
      mov NewInfo.fMask, SIF_ALL
      mov NewInfo.nMin, 0
      mov NewInfo.nMax, eax
      mov NewInfo.nPage, ecx
      mov NewInfo.nPos, edx
      invoke SetScrollInfo, hScrollBar, SB_CTL, addr NewInfo, TRUE
    .endif
    invoke IsWindowEnabled, hScrollBar
    .if eax != FALSE
      mov eax, TRUE
    .endif
    .if eax != dEnable
      invoke EnableWindow, hScrollBar, dEnable
    .endif
  .endif
  ret
UpdateScrollBar endp

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.DrawStatusPanel
; Purpose:    Draw the status panel.
; Arguments:  None.
; Return:     Nothing.

EDD_IND_SIZE        equ   11                            ;Change state circle [px]

Method EditorDisplay.DrawStatusPanel, uses xbx xdi xsi
  local DrawRect:RECT, hPrevFont:HFONT, dShow:DWORD, dFill:DWORD, dRing:DWORD
  local sdIndX:SDWORD, sdIndY:SDWORD

  SetObject xsi
  mov xbx, [xsi].pOwner                                 ;xbx -> Editor
  mov xdi, [xsi].pResources

  mov DrawRect.left, 0
  mov eax, [xsi].StatusPanelRect.right
  sub eax, [xsi].StatusPanelRect.left
  mov DrawRect.right, eax
  mov DrawRect.top, 0
  mov ecx, [xsi].StatusPanelRect.bottom
  sub ecx, [xsi].StatusPanelRect.top
  mov DrawRect.bottom, ecx

  invoke FillRect, [xsi].hPanelDC, addr DrawRect, [xdi].$Obj(EditorResources).StatusPanelText.Background.hBrush
  ;Change state: ChangeColors of the template (not saved / saved), ring in the dim color of the
  ;  Solution Manager. The circle is centered where the former 16x11 indicator was.
  mov dShow, FALSE
  .ifBitSet [xbx].$Obj(Editor).dFlags, EDF_DIRTY
    .if [xdi].$Obj(EditorResources).hBrushChangeDirty != 0
      m2m dFill, [xdi].$Obj(EditorResources).dClrChangeDirty, eax
      mov dShow, TRUE
    .endif
  .else
    .if [xdi].$Obj(EditorResources).hBrushChangeSaved != 0
      m2m dFill, [xdi].$Obj(EditorResources).dClrChangeSaved, eax
      mov dShow, TRUE
    .endif
  .endif
  .if dShow != FALSE
    lea xax, $ObjTmpl(Application).SlnMgr
    invoke SlnGetDimColor, xax
    mov dRing, eax
    mov eax, [xsi].PosIndDirty.x
    add eax, (16 - EDD_IND_SIZE)/2
    mov sdIndX, eax
    m2m sdIndY, [xsi].PosIndDirty.y, eax
    invoke DrawRingDot, [xsi].hPanelDC, sdIndX, sdIndY, EDD_IND_SIZE, dFill, dRing
  .endif

  invoke SetTextColor, [xsi].hPanelDC, [xdi].$Obj(EditorResources).StatusPanelText.ForeColor
  mov hPrevFont, $invoke(SelectObject, [xsi].hPanelDC, [xdi].$Obj(EditorResources).StatusPanelText.hFont)
  mov xax, [xsi].pOwner
  .ifBitSet [xax].$Obj(Editor).dFlags, EDF_BLOCK_MODE
    lea xdx, szBlockModeLabel
  .elseIfBitSet [xax].$Obj(Editor).dFlags, EDF_OVERWRITE_MODE
    lea xdx, szOverwriteModeLabel
  .else
    lea xdx, szInsertModeLabel
  .endif
  sub DrawRect.right, 8                                 ;Add space from the right side
  invoke DrawText, [xsi].hPanelDC, xdx, -1, addr DrawRect, DT_SINGLELINE or DT_VCENTER or DT_RIGHT or DT_NOCLIP
  invoke SelectObject, [xsi].hPanelDC, hPrevFont
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.Done
; Purpose:    Finalize the EditorDisplay object.
; Arguments:  None.
; Return:     Nothing.

Method EditorDisplay.Done, uses xsi
  SetObject xsi
  OCall [xsi].View::EditorView.Done
  invoke SelectObject, [xsi].hPanelDC, [xsi].hPrvPanelBmp  ;xax = hViewBmp
  invoke DeleteObject, xax                              ;Delete memory bitmap
  invoke DeleteDC, [xsi].hPanelDC                       ;Delete memory DC
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.InformDeletionOf
; Purpose:    Inform that a specific lines was deleted.
; Arguments:  Arg1: Line number.
; Return:     Nothing.

Method EditorDisplay.InformDeletionOf, uses xbx xsi, dLineNumber:DWORD
  local dIndex:DWORD

  ;Note: this method is called BEFORE the EditorLine is removed from the Lines collection.
  SetObject xsi
  mov xbx, [xsi].pOwner                                 ;xbx -> Editor
  mov ecx, dLineNumber
  .if ecx < [xsi].View.FirstVisChar.dLineIndex
    ;A line before the 1st visible line is deleted => the 1st visible line moves up by one index
    dec [xsi].View.FirstVisChar.dLineIndex
    OCall [xbx].$Obj(Editor).Lines::Collection.ItemAt, dLineNumber
    .if xax != NULL
      .ifBitClr [xax].$Obj(EditorLine).dFlags, ELF_HIDDEN
        .if [xsi].View.dFirstVisLineCount != 0
          dec [xsi].View.dFirstVisLineCount             ;One visible line less above the view
        .endif
      .endif
    .endif

  .elseif ecx == [xsi].View.FirstVisChar.dLineIndex
    ;The 1st visible line is deleted => the next visible line becomes the 1st one
    m2m dIndex, dLineNumber, eax
    MoveToNextVisEditorLine xbx, dIndex
    .if xax != NULL
      mov eax, dIndex
      dec eax                                           ;Index after the deletion
      mov [xsi].View.FirstVisChar.dLineIndex, eax       ;dFirstVisLineCount does not change
    .else
      ;No next visible line => use the previous visible line
      m2m dIndex, dLineNumber, eax
      MoveToPrevVisEditorLine xbx, dIndex
      .if xax != NULL
        m2m [xsi].View.FirstVisChar.dLineIndex, dIndex, eax
        .if [xsi].View.dFirstVisLineCount != 0
          dec [xsi].View.dFirstVisLineCount
        .endif
      .else
        mov [xsi].View.FirstVisChar.dLineIndex, 0
        mov [xsi].View.dFirstVisLineCount, 0
      .endif
    .endif
  .endif

  ;Keep the caret on the same text line
  mov ecx, dLineNumber
  .if ecx < [xsi].View.CaretLocation.dLineIndex
    dec [xsi].View.CaretLocation.dLineIndex
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.InformInsertionOf
; Purpose:    Inform that a specific lines was inserted.
; Arguments:  Arg1: Line number.
; Return:     Nothing.

Method EditorDisplay.InformInsertionOf, uses xsi, dLineNumber:DWORD
  SetObject xsi
  mov ecx, dLineNumber
  .if ecx <= [xsi].View.FirstVisChar.dLineIndex                   ;A line before the 1st vis line is to be inserted
    inc [xsi].View.dFirstVisLineCount
    inc [xsi].View.FirstVisChar.dLineIndex
  .endif

  ;Keep the caret on the same text line
  mov ecx, dLineNumber
  .if ecx <= [xsi].View.CaretLocation.dLineIndex
    inc [xsi].View.CaretLocation.dLineIndex
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.Init
; Purpose:    Initialize the EditorDisplay object.
; Arguments:  Arg1: -> Owner object (Editor).
;             Arg2: -> RECT.
;             Arg3: -> EditorResources.
; Return:     eax = hWnd or 0 if failed.

Method EditorDisplay.Init, uses xbx xdi xsi, pOwner:POINTER, pRect:PRECT, pResources:$ObjPtr(EditorResources)
;  DbgText "EditorDisplay.Init"
  SetObject xsi
  ACall xsi.Init, pOwner, 0
  m2m [xsi].pResources, pResources, xax

  ;Initialize both scrollbars
  OCall xsi.SetupScrollBarHorz
  OCall xsi.SetupScrollBarVert

  ;Create the EditorDisplay window
  mov xbx, pRect
  mov xdi, pOwner
  invoke CreateWindowEx, 0, offset szEditorDisplayClassName, NULL, WS_CHILD, \
                         [xbx].RECT.left, [xbx].RECT.top, [xbx].RECT.right, [xbx].RECT.bottom, \
                         [xdi].$Obj(Editor).hWnd, 0, hInstance, xsi
  invoke ShowWindow, [xsi].hWnd, SW_SHOWNORMAL          ;Show the window
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.OnCreate
; Purpose:    Event procedure for WM_CREATE message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero to continue the window creation process and -1 to stop it.

Method EditorDisplay.OnCreate, uses xsi, wParam:WPARAM, lParam:LPARAM
  local hDC:HDC, ClientRect:RECT, DefStruc:DEF_SCROLLBAR

  ANNOTATION use:wParam lParam

;  DbgText "EditorDisplay.OnCreate"
  SetObject xsi
  invoke GetClientRect, [xsi].hWnd, addr ClientRect

  mov xcx, [xsi].pResources
  mov eax, [xcx].$Obj(EditorResources).ScrollBarMetric.x
  sub ClientRect.right, eax
  mov eax, [xcx].$Obj(EditorResources).ScrollBarMetric.y
  sub ClientRect.bottom, eax
  OCall [xsi].View::EditorView.Init, xsi, addr ClientRect, [xsi].pResources

  m2z DefStruc.dExStyle
  m2z DefStruc.pTitle
  m2z DefStruc.sdPosX
  m2z DefStruc.sdPosY
  m2z DefStruc.dWidth
  m2z DefStruc.dHeight

  ;Create the 2 scrollbars
  mov DefStruc.dStyle, SBS_VERT
  mov DefStruc.xCtlID, IDC_SCROLLBARVERT
  OCall [xsi].ScrollBarVert::ScrollBar.Init, xsi, [xsi].hWnd, addr DefStruc

  mov DefStruc.dStyle, SBS_HORZ
  mov DefStruc.xCtlID, IDC_SCROLLBARHORZ
  OCall [xsi].ScrollBarHorz::ScrollBar.Init, xsi, [xsi].hWnd, addr DefStruc

  mov hDC, $invoke(GetWindowDC, [xsi].hWnd)
  mov [xsi].hPanelDC, $invoke(CreateCompatibleDC, hDC)
  invoke SetBkMode, [xsi].hPanelDC, TRANSPARENT
  invoke CreateCompatibleBitmap, hDC, 1, 1
  mov [xsi].hPanelBmp, xax
  mov [xsi].hPrvPanelBmp, $invoke(SelectObject, [xsi].hPanelDC, [xsi].hPanelBmp)

  invoke ReleaseDC, [xsi].hWnd, hDC
MethodEnd

; --------------------------------------------------------------------------------------------------
; Procedure:  DrawSplitGlyph
; Purpose:    Draw the symbol of the splitter square: a window divided into four panes.
; Arguments:  Arg1: Device context HANDLE.
;             Arg2: -> Splitter RECT.
;             Arg3: Color.
; Return:     Nothing.

DrawSplitGlyph proc uses xbx xdi hDC:HDC, pRect:PRECT, dColor:COLORREF
  local Box:RECT, dMidX:DWORD, dMidY:DWORD, dInset:DWORD, hPrvPen:HPEN, hPrvBrush:HBRUSH

  ;Square box centered in the RECT, inset by 1/4 of the smaller side (at least 2 pixels)
  mov xbx, pRect
  mov eax, [xbx].RECT.right
  sub eax, [xbx].RECT.left
  mov ecx, [xbx].RECT.bottom
  sub ecx, [xbx].RECT.top
  .if ecx < eax
    mov eax, ecx
  .endif
  .if SDWORD ptr eax < 8
    ret                                                 ;Too small
  .endif
  mov ecx, eax
  shr ecx, 2
  .if ecx < 2
    mov ecx, 2
  .endif
  mov dInset, ecx
  shl ecx, 1
  sub eax, ecx                                          ;eax = box side
  mov edx, [xbx].RECT.right
  add edx, [xbx].RECT.left
  sub edx, eax
  sar edx, 1
  mov Box.left, edx
  add edx, eax
  mov Box.right, edx
  mov edx, [xbx].RECT.bottom
  add edx, [xbx].RECT.top
  sub edx, eax
  sar edx, 1
  mov Box.top, edx
  add edx, eax
  mov Box.bottom, edx
  mov eax, Box.left
  add eax, Box.right
  sar eax, 1
  mov dMidX, eax
  mov eax, Box.top
  add eax, Box.bottom
  sar eax, 1
  mov dMidY, eax

  ;Frame and cross with the stock DC pen
  invoke GetStockObject, DC_PEN
  mov hPrvPen, $invoke(SelectObject, hDC, xax)
  invoke SetDCPenColor, hDC, dColor
  invoke GetStockObject, NULL_BRUSH
  mov hPrvBrush, $invoke(SelectObject, hDC, xax)
  invoke Rectangle, hDC, Box.left, Box.top, Box.right, Box.bottom
  invoke MoveToEx, hDC, dMidX, Box.top, NULL
  invoke LineTo, hDC, dMidX, Box.bottom
  invoke MoveToEx, hDC, Box.left, dMidY, NULL
  invoke LineTo, hDC, Box.right, dMidY
  invoke SelectObject, hDC, hPrvBrush
  invoke SelectObject, hDC, hPrvPen
  ret
DrawSplitGlyph endp

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.OnPaint
; Purpose:    Event procedure for WM_PAINT message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method EditorDisplay.OnPaint, uses xsi, wParam:WPARAM, lParam:LPARAM
  local PS:PAINTSTRUCT, hDC:HDC, hBrush:HBRUSH, dGlyphColor:COLORREF

  ANNOTATION use:wParam lParam

;  DbgText "EditorDisplay.OnPaint"
  SetObject xsi
  mov hDC, $invoke(BeginPaint, [xsi].hWnd, addr PS)     ;Hides the caret automatically

  OCall [xsi].pOwner::Editor.FoldingUpdate             ;Rebuild the folds if the text has changed
  OCall xsi.SetupScrollBarHorz
  OCall xsi.SetupScrollBarVert

  ;Fill the SplitterRect and draw the split glyph
  mov xcx, [xsi].pResources
  mov xax, [xcx].$Obj(EditorResources).StatusPanelText.Background.hBrush
  lea xdx, [xsi].SplitterRect
  invoke FillRect, hDC, xdx, xax

  OCall xsi.DrawStatusPanel
  ;Same color as the INS/OVR/BLK text of the status panel
  mov dGlyphColor, $32($invoke(GetTextColor, [xsi].hPanelDC))
  invoke DrawSplitGlyph, hDC, addr [xsi].SplitterRect, dGlyphColor
  ;Copy bitmap to screen
  invoke BitBlt, hDC, [xsi].StatusPanelRect.left, [xsi].StatusPanelRect.top, \
                      [xsi].StatusPanelRect.right, [xsi].StatusPanelRect.bottom, \
                      [xsi].hPanelDC, 0, 0, SRCCOPY

  invoke EndPaint, [xsi].hWnd, addr PS                  ;Restores the caret if it was previously
  xor eax, eax                                          ;   hidden by BeginPaint
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.OnScrollHorz
; Purpose:    Event procedure for WM_HSCROLL message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method EditorDisplay.OnScrollHorz, uses xsi, wParam:WPARAM, lParam:LPARAM
  local dNeedRedrawing:DWORD, ScrollInfo:SCROLLINFO

  ANNOTATION use:wParam lParam

  SetObject xsi
;  DbgText "EditorDisplay.OnScrollHorz"
  mov dNeedRedrawing, 0

  ;While the thumb is dragged, the scrollbar must not be changed by the program (it would move the
  ;  thumb under the mouse). It is synchronized when the drag operation ends.
  mov xax, wParam
  .if ax == SB_THUMBTRACK
    mov [xsi].dThumbTracking, TRUE
  .elseif ax == SB_ENDSCROLL
    mov [xsi].dThumbTracking, FALSE
    OCall xsi.SetupScrollBarHorz
  .endif

  mov xax, wParam
  .if ax == SB_THUMBTRACK || ax == SB_THUMBPOSITION
    shr eax, 16
    mov ScrollInfo.cbSize, sizeof ScrollInfo
    mov ScrollInfo.fMask, SIF_TRACKPOS
    invoke GetScrollInfo, [xsi].ScrollBarHorz.hWnd, SB_CTL, addr ScrollInfo
    ;Keep the stored position at the dragged position. Otherwise any repaint of the scrollbar
    ;  draws the thumb at the old position and it jumps back and forth while dragging.
    invoke SetScrollPos, [xsi].ScrollBarHorz.hWnd, SB_CTL, ScrollInfo.nTrackPos, FALSE
    mov edx, [xsi].View.FirstVisChar.dCharIndex
    mov eax, ScrollInfo.nTrackPos
    .if edx < eax
      sub eax, edx
      OCall [xsi].View::EditorView.ScrollPageRight, eax  ;Goto right eax lines with saturation
      .if eax != 0
        inc dNeedRedrawing
;        add [xsi].View.CaretLocation.dCharIndex, ecx
        OCall [xsi].View::EditorView.CaretSet
      .endif

    .elseif edx > eax
      sub edx, eax
      OCall [xsi].View::EditorView.ScrollPageLeft, edx   ;Goto left edx lines with saturation
      .if eax != 0
        inc dNeedRedrawing
;        add [xsi].View.CaretLocation.dCharIndex, ecx
        OCall [xsi].View::EditorView.CaretSet
      .endif
    .endif

  .elseif ax == SB_LEFT
    OCall [xsi].View::EditorView.ScrollPageLeft, -1     ;Goto the leftmost position
    .if eax != 0
      inc dNeedRedrawing
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_RIGHT
    OCall [xsi].View::EditorView.ScrollPageRight, -1    ;Goto the rightmost position
    .if eax != 0
      inc dNeedRedrawing
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_PAGELEFT
    OCall [xsi].View::EditorView.ScrollPageLeft, [xsi].ScrollPage.x  ;Goto previous page with saturation
    .if eax != 0
      inc dNeedRedrawing
;      add [xsi].View.CaretLocation.dCharIndex, ecx
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_PAGERIGHT
    OCall [xsi].View::EditorView.ScrollPageRight, [xsi].ScrollPage.x ;Goto next page with saturation
    .if eax != 0
      inc dNeedRedrawing
;      add [xsi].View.CaretLocation.dCharIndex, ecx
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_LINELEFT
    OCall [xsi].View::EditorView.ScrollLineLeft         ;Goto previous line with saturation
    .if eax != 0
      inc dNeedRedrawing
;      inc [xsi].View.CaretLocation.dCharIndex
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_LINERIGHT
    OCall [xsi].View::EditorView.ScrollLineRight        ;Goto next line with saturation
    .if eax != 0
      inc dNeedRedrawing
;      dec [xsi].View.CaretLocation.dCharIndex
      OCall [xsi].View::EditorView.CaretSet
    .endif
  .endif

  .if dNeedRedrawing != 0
    ;The View moved its content (EditorView.ScrollContent) and invalidated only the exposed part.
    ;  Paint it now; the scrollbars are updated by SetScrollPos.
    invoke RedrawWindow, [xsi].hWnd, NULL, 0, RDW_UPDATENOW or RDW_ALLCHILDREN
  .endif

  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.OnScrollVert
; Purpose:    Event procedure for WM_VSCROLL message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method EditorDisplay.OnScrollVert, uses xsi, wParam:WPARAM, lParam:LPARAM
  local dNeedRedrawing:DWORD, ScrollInfo:SCROLLINFO

  ANNOTATION use:wParam lParam

;  DbgText "EditorDisplay.OnScrollVert"
  SetObject xsi
  mov dNeedRedrawing, 0

  ;While the thumb is dragged, the scrollbar must not be changed by the program (it would move the
  ;  thumb under the mouse). It is synchronized when the drag operation ends.
  mov xax, wParam
  .if ax == SB_THUMBTRACK
    mov [xsi].dThumbTracking, TRUE
  .elseif ax == SB_ENDSCROLL
    mov [xsi].dThumbTracking, FALSE
    OCall xsi.SetupScrollBarVert
  .endif

  mov xax, wParam
  .if ax == SB_THUMBTRACK || ax == SB_THUMBPOSITION
    mov ScrollInfo.cbSize, sizeof ScrollInfo
    mov ScrollInfo.fMask, SIF_TRACKPOS
    invoke GetScrollInfo, [xsi].ScrollBarVert.hWnd, SB_CTL, addr ScrollInfo
    ;Keep the stored position at the dragged position. Otherwise any repaint of the scrollbar
    ;  draws the thumb at the old position and it jumps back and forth while dragging.
    invoke SetScrollPos, [xsi].ScrollBarVert.hWnd, SB_CTL, ScrollInfo.nTrackPos, FALSE
    ;The scrollbar position counts visible lines (not line indices, folded lines are hidden)
    OCall [xsi].View::EditorView.GetCodeData, [xsi].View.FirstVisChar.dLineIndex   ;Exact count
    mov edx, [xsi].View.dFirstVisLineCount
    mov eax, ScrollInfo.nTrackPos
    .if edx < eax
      sub eax, edx
      OCall [xsi].View::EditorView.ScrollVisPageDown, eax ;Goto down eax lines with saturation
      .if eax != 0
        inc dNeedRedrawing
        OCall [xsi].View::EditorView.CaretSet
      .endif
    .elseif edx > eax
      sub edx, eax
      OCall [xsi].View::EditorView.ScrollVisPageUp, edx ;Goto up edx lines with saturation
      .if eax != 0
        inc dNeedRedrawing
        OCall [xsi].View::EditorView.CaretSet
      .endif
    .endif

  .elseif ax == SB_TOP
    OCall [xsi].View::EditorView.ScrollVisPageUp, -1    ;Goto the first line (saturation)
    .if eax != 0
      inc dNeedRedrawing
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_BOTTOM
    OCall [xsi].View::EditorView.ScrollVisPageDown, -1  ;Goto the last line (saturation)
    .if eax != 0
      inc dNeedRedrawing
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_PAGEUP
    OCall [xsi].View::EditorView.ScrollVisPageUp, [xsi].ScrollPage.y    ;Goto previous page with saturation
    .if eax != 0
      inc dNeedRedrawing
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_PAGEDOWN
    OCall [xsi].View::EditorView.ScrollVisPageDown, [xsi].ScrollPage.y  ;Goto next page with saturation
    .if eax != 0
      inc dNeedRedrawing
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_LINEUP
    OCall [xsi].View::EditorView.ScrollVisLineUp        ;Goto previous visible line with saturation
    .if eax != 0
      inc dNeedRedrawing
      OCall [xsi].View::EditorView.CaretSet
    .endif

  .elseif ax == SB_LINEDOWN
    OCall [xsi].View::EditorView.ScrollVisLineDown      ;Goto next visible line with saturation
    .if eax != 0
      inc dNeedRedrawing
      OCall [xsi].View::EditorView.CaretSet
    .endif
  .endif

  .if dNeedRedrawing != 0
    ;The View moved its content (EditorView.ScrollContent) and invalidated only the exposed part.
    ;  Paint it now; the scrollbars are updated by SetScrollPos.
    invoke RedrawWindow, [xsi].hWnd, NULL, 0, RDW_UPDATENOW or RDW_ALLCHILDREN
  .endif

  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.OnSize
; Purpose:    Event procedure for WM_SIZE message.
; Arguments:  Arg1: First message parameter. wParam = SIZE_xxx
;             Arg2: Second message parameter. lParam = POINTS containing client area size.
; Return:     eax = Zero if handled.

Method EditorDisplay.OnSize, uses xsi, wParam:WPARAM, lParam:LPARAM
  ANNOTATION use:wParam lParam

;  DbgText "EditorDisplay.OnSize"
  SetObject xsi
  .if wParam != SIZE_MINIMIZED && lParam != 0           ;x = 0 & y = 0
    OCall xsi.SetGuiLayout
    ;Children are moved without repainting => repaint all (new page sizes of the scrollbars)
    invoke RedrawWindow, [xsi].hWnd, NULL, 0, RDW_ALLCHILDREN or RDW_INVALIDATE
    xor eax, eax
  .else
    mov eax, -1
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.OnSetFocus
; Purpose:    Event procedure for WM_SETFOCUS message.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method EditorDisplay.OnSetFocus,, wParam:WPARAM, lParam:LPARAM
  ANNOTATION use:wParam lParam

;  DbgText "EditorDisplay.OnSetFocus"
  SetObject xcx
  mov xdx, [xcx].pOwner
  mov xax, [xdx].$Obj(Editor).pFocusedView
  .if xax != NULL
    invoke SetFocus, [xax].$Obj(EditorView).hWnd
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.OnLButtonDblClk
; Purpose:    Event procedure for WM_LBUTTONDBLCLK message.
;             - Status panel: collapse all blocks, or expand them all if none is expanded.
;             - Splitter square: close all split views.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method EditorDisplay.OnLButtonDblClk, uses xsi, wParam:WPARAM, lParam:LPARAM
  local Pos:POINT

  SetObject xsi
  PntS2Pnt Pos, lParam
  mov eax, Pos.x
  mov ecx, Pos.y
  .if SDWORD ptr eax >= [xsi].StatusPanelRect.left && SDWORD ptr eax < [xsi].StatusPanelRect.right && \
      SDWORD ptr ecx >= [xsi].StatusPanelRect.top && SDWORD ptr ecx < [xsi].StatusPanelRect.bottom
    OCall [xsi].pOwner::Editor.FoldAll
  .elseif SDWORD ptr eax >= [xsi].SplitterRect.left && SDWORD ptr eax < [xsi].SplitterRect.right && \
          SDWORD ptr ecx >= [xsi].SplitterRect.top && SDWORD ptr ecx < [xsi].SplitterRect.bottom
    OCall [xsi].pOwner::Editor.SplitRemoveAll, xsi      ;Close all split views
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.OnLButtonDown
; Purpose:    Event procedure for WM_LBUTTONDOWN message. Dragging the splitter square splits the
;             Editor (see ADE_EditorSplit.inc).
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     eax = Zero if handled.

Method EditorDisplay.OnLButtonDown, uses xsi, wParam:WPARAM, lParam:LPARAM
  local Pos:POINT

  SetObject xsi
  PntS2Pnt Pos, lParam
  mov eax, Pos.x
  mov ecx, Pos.y
  .if SDWORD ptr eax >= [xsi].SplitterRect.left && SDWORD ptr eax < [xsi].SplitterRect.right && \
      SDWORD ptr ecx >= [xsi].SplitterRect.top && SDWORD ptr ecx < [xsi].SplitterRect.bottom
    OCall [xsi].pOwner::Editor.SplitDragStart, SPD_X or SPD_Y
  .endif
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.OnSetCursor
; Purpose:    Event procedure for WM_SETCURSOR message. Over the splitter square the cursor shows
;             that the View can be split.
; Arguments:  Arg1: First message parameter (window under the cursor).
;             Arg2: Second message parameter (hit test code, mouse message).
; Return:     eax = TRUE if the cursor was set.

Method EditorDisplay.OnSetCursor, uses xsi, wParam:WPARAM, lParam:LPARAM
  local CursorPos:POINT

  SetObject xsi
  mov xax, wParam
  .if xax == [xsi].hWnd && WORD ptr lParam == HTCLIENT
    invoke GetCursorPos, addr CursorPos
    invoke ScreenToClient, [xsi].hWnd, addr CursorPos
    mov eax, CursorPos.x
    mov ecx, CursorPos.y
    .if SDWORD ptr eax >= [xsi].SplitterRect.left && SDWORD ptr eax < [xsi].SplitterRect.right && \
        SDWORD ptr ecx >= [xsi].SplitterRect.top && SDWORD ptr ecx < [xsi].SplitterRect.bottom
      invoke LoadCursor, NULL, IDC_SIZEALL
      invoke SetCursor, xax
      mov eax, TRUE
      ExitMethod
    .endif
  .endif
  invoke DefWindowProc, [xsi].hWnd, WM_SETCURSOR, wParam, lParam
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.SetGuiLayout
; Purpose:    Define the position an size of all GUI elements in the EditorDisplay.
; Arguments:  None.
; Return:     Nothing.

Method EditorDisplay.SetGuiLayout, uses xdi xsi
  local ClientRect:RECT, PanelSize:POINT

;  DbgText "EditorDisplay.SetGuiLayout"
  SetObject xsi
  mov xdi, [xsi].pResources
  invoke GetClientRect, [xsi].hWnd, addr ClientRect

  ;Define the coords of the StatusPanel RECT
  mov [xsi].StatusPanelRect.left, 0
  mov eax, [xsi].View.dSelBarWidth
  mov [xsi].StatusPanelRect.right, eax
  mov eax, ClientRect.bottom
  mov [xsi].StatusPanelRect.bottom, eax
  sub eax, [xdi].$Obj(EditorResources).ScrollBarMetric.y
  mov [xsi].StatusPanelRect.top, eax

  ;Define the coords of the Splitter RECT
  mov [xsi].SplitterRect.top, eax
  mov eax, ClientRect.bottom
  mov [xsi].SplitterRect.bottom, eax
  mov eax, ClientRect.right
  mov [xsi].SplitterRect.right, eax
  sub eax, [xdi].$Obj(EditorResources).ScrollBarMetric.x
  mov [xsi].SplitterRect.left, eax

  ;Create a new bitmap for the StatusPanel
  mov eax, [xsi].StatusPanelRect.right
  sub eax, [xsi].StatusPanelRect.left
  mov PanelSize.x, eax
  mov ecx, [xsi].StatusPanelRect.bottom
  sub ecx, [xsi].StatusPanelRect.top
  mov PanelSize.y, ecx
  .if PanelSize.x > 0 && PanelSize.y > 0
    invoke CreateCompatibleBitmap, [xsi].hPanelDC, PanelSize.x, PanelSize.y
    mov [xsi].hPanelBmp, xax
    invoke SelectObject, [xsi].hPanelDC, xax            ;Use it in the memory DC
    invoke DeleteObject, xax                            ;Discard the old bitmap
  .endif

  ;Position the 2 scrollbars
  mov eax, ClientRect.right
  sub eax, PanelSize.x
  sub eax, [xdi].$Obj(EditorResources).ScrollBarMetric.x
  invoke MoveWindow, [xsi].ScrollBarHorz.hWnd, \
                     [xsi].StatusPanelRect.right, [xsi].StatusPanelRect.top, \
                     eax, [xdi].$Obj(EditorResources).ScrollBarMetric.y, FALSE
  mov eax, [xdi].$Obj(EditorResources).ScrollBarMetric.x
  sub ClientRect.right, eax
  mov eax, [xdi].$Obj(EditorResources).ScrollBarMetric.y
  sub ClientRect.bottom, eax
  invoke MoveWindow, [xsi].ScrollBarVert.hWnd, \
                     ClientRect.right, ClientRect.top, \
                     [xdi].$Obj(EditorResources).ScrollBarMetric.x, ClientRect.bottom, FALSE

  ;Position the EditorView using the modified ClientRect
  invoke MoveWindow, [xsi].View.hWnd, \
                     ClientRect.left, ClientRect.top, \
                     ClientRect.right, ClientRect.bottom, FALSE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.SetupScrollBarHorz
; Purpose:    Configure the horizontal scrollbar.
; Arguments:  None.
; Return:     Nothing.

Method EditorDisplay.SetupScrollBarHorz, uses xbx xsi
  local dPage:DWORD, dMax:DWORD, dPos:DWORD, dEnable:DWORD

;  DbgText "EditorDisplay.SetupScrollBarHorz"
  SetObject xsi
  .if [xsi].dThumbTracking != FALSE
    ExitMethod                                          ;Synchronized at SB_ENDSCROLL
  .endif
  mov xbx, [xsi].pOwner                                 ;xbx -> Editor

  ;Page = fully visible chars of the View (scroll unit = 1 char)
  mov eax, [xsi].View.dCharMaxFullVis
  .if eax == 0
    inc eax
  .endif
  mov [xsi].ScrollPage.x, eax
  mov dPage, eax

  mov ecx, [xbx].$Obj(Editor).dMaxLineCharCount
  mov edx, [xsi].View.FirstVisChar.dCharIndex
  .if ecx <= eax && edx == 0
    ;All lines fit horizontally
    dec eax
    mov dMax, eax                                       ;Range = page => no scrolling
    mov dPos, 0
    mov dEnable, FALSE
  .else
    ;The last char of the longest line can be scrolled to the left border
    ;  => max. position = dMaxLineCharCount - 1. Keep a position beyond it reachable.
    inc edx
    .if ecx < edx
      mov ecx, edx
    .endif
    lea ecx, [ecx + eax - 2]
    mov dMax, ecx
    m2m dPos, [xsi].View.FirstVisChar.dCharIndex, edx
    mov dEnable, TRUE
  .endif
  invoke UpdateScrollBar, [xsi].ScrollBarHorz.hWnd, dMax, dPage, dPos, dEnable
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.SetupScrollBarVert
; Purpose:    Configure the vertical scrollbar.
; Arguments:  None.
; Return:     Nothing.

Method EditorDisplay.SetupScrollBarVert, uses xbx xsi
  local dPage:DWORD, dMax:DWORD, dPos:DWORD, dEnable:DWORD

;  DbgText "EditorDisplay.SetupScrollBarVert"
  SetObject xsi
  .if [xsi].dThumbTracking != FALSE
    ExitMethod                                          ;Synchronized at SB_ENDSCROLL
  .endif
  mov xbx, [xsi].pOwner                                 ;xbx -> Editor
  ;Exact line counts (dVisLineCount & dFirstVisLineCount) instead of incrementally updated ones
  .if [xsi].View.hWnd != 0
    OCall [xsi].View::EditorView.GetCodeData, [xsi].View.FirstVisChar.dLineIndex
  .endif

  ;Page = fully visible lines of the View. Scroll unit = 1 visible line, i.e. the position is
  ;  dFirstVisLineCount (hidden/folded lines are not counted).
  mov eax, [xsi].View.dLineMaxFullVis
  .if eax == 0
    inc eax
  .endif
  mov [xsi].ScrollPage.y, eax
  mov dPage, eax

  mov ecx, [xbx].$Obj(Editor).dVisLineCount
  mov edx, [xsi].View.dFirstVisLineCount
  .if ecx <= eax && edx == 0
    ;All lines fit vertically
    dec eax
    mov dMax, eax                                       ;Range = page => no scrolling
    mov dPos, 0
    mov dEnable, FALSE
  .else
    ;Scrolling ends with the last line at the bottom of the View => max. position =
    ;  dVisLineCount - page, i.e. nMax = dVisLineCount - 1. If the View is scrolled further
    ;  (e.g. after deleting lines), the range is extended to keep the thumb at the bottom.
    add edx, eax                                        ;edx = dFirstVisLineCount + page
    .if ecx < edx
      mov ecx, edx
    .endif
    dec ecx
    mov dMax, ecx
    m2m dPos, [xsi].View.dFirstVisLineCount, edx
    mov dEnable, TRUE
  .endif
  invoke UpdateScrollBar, [xsi].ScrollBarVert.hWnd, dMax, dPage, dPos, dEnable
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.Startup
; Purpose:    Register the EditorDisplay object with the OS.
; Arguments:  None.
; Return:     Nothing.

Method EditorDisplay.Startup
  local WC:WNDCLASSEX

  mov WC.cbSize, sizeof WNDCLASSEX
  mov WC.style, CS_DBLCLKS
  m2m WC.lpfnWndProc, $MethodAddr(EditorDisplay.WndProc), xdx
  m2z WC.cbClsExtra
  m2z WC.cbWndExtra
  m2m WC.hInstance, hInstance, edx
  m2z WC.hbrBackground
  m2z WC.lpszMenuName
  m2m WC.lpszClassName, offset szEditorDisplayClassName, xdx
  m2z WC.hIcon
  mov WC.hCursor, $invoke(LoadCursor, 0, IDC_ARROW)
  m2z WC.hIconSm

  invoke RegisterClassEx, addr WC
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     EditorDisplay.WindowProc
; Purpose:    Dispatching of window messages.
; Arguments:  Arg1: Message identifier.
;             Arg2: First message parameter.
;             Arg3: Second message parameter.
; Return:     eax = This value is the result of the message processing and depends on the msg ID.
;             Window HANDLE is passed in pSelf (hidden parameter).

Method EditorDisplay.WndProc, uses xsi, uMsg:DWORD, wParam:WPARAM, lParam:LPARAM
  ANNOTATION use:wParam

;  DbgMessage uMsg, "EditorDisplay.WndProc"
  .if uMsg == WM_NCCREATE
    mov xax, lParam
    mov xsi, [xax].CREATESTRUCT.lpCreateParams
    test xsi, xsi
    jz @@DefProc                                        ;Goto handler defined in DispatchEvent
    mrm [xsi].$Obj(Window).hWnd, pSelf, xcx             ;pSelf = hWnd
    invoke SetWindowLongPtr, xcx, GWLP_USERDATA, xsi
  .else
    invoke GetWindowLongPtr, pSelf, GWLP_USERDATA       ;If GWLP_USERDATA wasn't set,
    test xax, xax                                       ;  it returns NULL
    jz @@DefProc                                        ;Goto handler defined in DispatchEvent
    mov xsi, xax
  .endif
  DispatchEvent <DefWindowProc, pSelf>                  ;xsi -> Object Instance
MethodEnd
