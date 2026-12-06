; ==================================================================================================
; Title:      D3D11About.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm about dialog of the Direct3D 11 demos.
; Notes:      Version C.1.0, December 2026
;               - Replaces the plain DialogAbout box. Like the about dialogs of other ObjAsm
;                 projects (SRPS, DebugCenter, ADE), the text is a TextView markup string: title,
;                 version, copyright, build information (tooltip) and links.
;               - The logo is the icon "ICON_ABOUT" (Res\DirectXLogo.ico, 96, 128 and 256 pixels),
;                 drawn into the TextView cover area {C 0} with DrawIconEx.
;               - A demo can show its own picture instead: a PNG resource "ABOUT_PICTURE" (type PNG,
;                 with alpha), loaded with LoadPngFromResource (GDI+) and drawn with AlphaBlend.
;                 The demo then defines D3DA_LOGO_WIDTH (picture width in pixels) before this
;                 file; the text moves right and the dialog gets wider by the difference to 96,
;                 or by D3DA_DIALOG_EXTRA pixels if the demo defines it.
;               - Dialog template IDD_D3D11_ABOUT and the logo icon are in Res\D3D11About.rc,
;                 which every demo .rc includes.
;               - Before this file, the demo defines szAppTitle, ABOUT_TEXT, COPYRIGHT,
;                 VER_PRODUCTVERSION_STR, BUILD_NUMBER and BUILD_DATE_STR (*_Shared.inc).
;               - Requires CommCtrl.inc and the objects TextView, Collection, DataCollection, SortedCollection,
;                 SortedDataCollection and XWCollection (MakeObjects).
; ==================================================================================================


% includelib &LibPath&Windows\shell32.lib
% includelib &LibPath&Windows\gdiplus.lib
% includelib &LibPath&Windows\ole32.lib
% includelib &LibPath&Windows\msimg32.lib

IDD_D3D11_ABOUT           equ 2900                      ;Res\D3D11About.rc
IDC_D3D11_ABOUT_VIEW      equ 2901                      ;TextView control

D3DA_LOGO_SIZE            equ 96                        ;Logo icon size in pixels
ifndef D3DA_LOGO_WIDTH
  D3DA_LOGO_WIDTH         equ D3DA_LOGO_SIZE            ;Width of the logo or of ABOUT_PICTURE
endif
D3DA_LOGO_GAP             equ 10                        ;Logo to padding, border to logo
                                                        ;  = padding + gap = logo to text
ifndef D3DA_DIALOG_EXTRA
  D3DA_DIALOG_EXTRA       equ D3DA_LOGO_WIDTH - D3DA_LOGO_SIZE  ;Dialog wider than the template
endif
D3DA_TEXT_INDENT          equ D3DA_LOGO_WIDTH + 2*D3DA_LOGO_GAP + 20  ;20 = padding
D3DA_TEXT_HEIGHT          equ 145                       ;Height of the text next to the logo

D3DA_TAB_GAP              equ 12                        ;Between label and link
D3DA_APP_OBJASM           equ 0                         ;Links
D3DA_APP_MASM             equ 1
D3DA_APP_EMAIL            equ 2
D3DA_INFO_BUILD           equ 0                         ;Tooltips

; --------------------------------------------------------------------------------------------------
; Object:     D3D11About
; Purpose:    Modal about dialog with a TextView. Usage:
;               New Dlg::D3D11About
;               OCall Dlg::D3D11About.Init, pOwner, hParent
;               OCall Dlg::D3D11About.Show
;               OCall Dlg::D3D11About.Done

Object D3D11About,, DialogModal
  RedefineMethod    CtlsSet
  RedefineMethod    Done
  RedefineMethod    Init,             POINTER, HWND
  VirtualEvent      OnCtlColorStatic, WM_CTLCOLORSTATIC
  VirtualEvent      OnNotify,         WM_NOTIFY

  DefineVariable    hLogo,            HICON,      0       ;Icon or
  DefineVariable    hPicture,         HBITMAP,    0       ;  32 bit picture (ABOUT_PICTURE)
  DefineVariable    PicSize,          POINT,      {}

  Embed             TxtView,          TextView
ObjectEnd


; ==================================================================================================

if IMPLEMENT

D3DA_Quoted macro Args:vararg
  exitm @CatStr(<!">, %Args, <!">)
endm

ifdef __UASM__
  D3DA_ASM_NAME     textequ <UASM>
  D3DA_ASM_VERSION  equ __UASM__
elseifdef __JWASM__
  D3DA_ASM_NAME     textequ <JWASM>
  D3DA_ASM_VERSION  equ __JWASM__
elseifdef __ASMC__
  D3DA_ASM_NAME     textequ <ASMC>
  D3DA_ASM_VERSION  equ __ASMC__
else
  D3DA_ASM_NAME     textequ <MASM>
  D3DA_ASM_VERSION  equ @Version
endif

D3DA_LOGO_COLOR   equ   <C#107CBE>
D3DA_LINK_COLOR   equ   <C#0000EE>

.data
%String szD3D11AboutMarkup, \
  "{PA 20}", \
  "[H+1]", \
    "{C 0}", \
    "[FI ", D3DA_Quoted(%D3DA_TEXT_INDENT), "]", \
      "[H+3,B]&APP_TITLE{B}[~]", \
      "&ABOUT_TEXT{B}", \
      "[I]Version &VER_PRODUCTVERSION_STR{P}[~]", \
      "[C#3F3F3F]", \
        "Designed with ObjAsm and Direct3D 11{B}", \
        169, " &COPYRIGHT{P}", \
          D3DA_Quoted(BUILD_DATE_STR, <<  -  Build: >>, %BUILD_NUMBER, <->, \
                      %ASSEMBLER, <->, %TARGET_MODE_STR, <->, %TARGET_BITNESS), \
          "    [TIP ", D3DA_Quoted(D3DA_INFO_BUILD), ",F'Webdings',H+1,", \
                       D3DA_Quoted(D3DA_LOGO_COLOR), "]{#F069}[~]", \
      "[~]{B}", \
    "[~]", \
  "[~]"
;Links below the divider. CtlsSet puts "{TR x}{TL y}" in front, computed from the dialog width,
;so that the block is centered.
%String szD3D11AboutLinks, \
  "[FI 0,H+1]{B}{LINE}{B}", \
    "{T}[F'Webdings',C#FF5F5F,H+7]{#F07E}[~]", \
    "  Visit the ObjAsm project", \
    "{T}[APP ", D3DA_Quoted(D3DA_APP_OBJASM), ",", D3DA_Quoted(D3DA_LINK_COLOR), \
      ",U]objasm.x10host.com[~]{B}", \
    "{T}or the MASM web portal", \
    "{T}[APP ", D3DA_Quoted(D3DA_APP_MASM), ",", D3DA_Quoted(D3DA_LINK_COLOR), \
      ",U]masm32.com[~]{P}", \
    "{T}[F'Wingdings',C#0000FF,H+1]{#F02A}[~]", \
    "  Send an e-mail to", \
    "{T}[APP ", D3DA_Quoted(D3DA_APP_EMAIL), ",", D3DA_Quoted(D3DA_LINK_COLOR), \
      ",U]objasm@gmx.net[~]", \
  "[~]"

%CStr szD3D11AboutBuild,  "Build number:", 9, D3DA_Quoted(%BUILD_NUMBER), 13, \
                          "Build date:", 9, D3DA_Quoted(BUILD_DATE_STR), 13, \
                          "Assembler:", 9, D3DA_Quoted(D3DA_ASM_NAME), " ", \
                                           D3DA_Quoted(%D3DA_ASM_VERSION), 13, \
                          "Distribution:", 9, D3DA_Quoted(TARGET_MODE_STRING), 13, \
                          "Bitness:", 9, D3DA_Quoted(%TARGET_BITNESS)

.code
; --------------------------------------------------------------------------------------------------
; Method:     D3D11About.CtlsSet
; Purpose:    Set the caption, load the logo and create the TextView above the OK button.
; Arguments:  None.
; Return:     Nothing.

Method D3D11About.CtlsSet, uses xsi
  local CRect:RECT, BRect:RECT, Def:DEF_TEXTVIEW, cCaption[128]:CHR, hBtn:HWND, Bmp:BITMAP
  local cTabs[64]:CHR, sdTabR:SDWORD, sdTabL:SDWORD, cMarkup[3072]:CHR

  SetObject xsi
  invoke wsprintf, addr cCaption, $OfsCStr("About %s"), offset szAppTitle
  invoke SetWindowText, [xsi].hWnd, addr cCaption
  ;Own picture of the demo or the DirectX logo
  invoke FindResource, hInstance, $OfsCStr("ABOUT_PICTURE"), $OfsCStr("PNG")
  .if xax != 0
    mov [xsi].hPicture, $invoke(LoadPngFromResource, $OfsCStr("ABOUT_PICTURE"))
    .if xax != 0
      invoke GetObject, [xsi].hPicture, sizeof(BITMAP), addr Bmp
      m2m [xsi].PicSize.x, Bmp.bmWidth, eax
      m2m [xsi].PicSize.y, Bmp.bmHeight, ecx
    .endif
  .endif
  .if [xsi].hPicture == 0
    invoke LoadImage, hInstance, $OfsCStr("ICON_ABOUT"), IMAGE_ICON, \
                      D3DA_LOGO_SIZE, D3DA_LOGO_SIZE, LR_DEFAULTCOLOR
    mov [xsi].hLogo, xax
  .endif

  mov hBtn, $invoke(GetDlgItem, [xsi].hWnd, IDOK)
  if D3DA_DIALOG_EXTRA gt 0
    ;Wider logo: widen the dialog, keep it centered and the OK button at the right
    invoke GetWindowRect, [xsi].hWnd, addr CRect
    mov eax, CRect.right                                ;CRect becomes x, y, width, height
    sub eax, CRect.left
    add eax, D3DA_DIALOG_EXTRA
    mov CRect.right, eax
    mov eax, CRect.bottom
    sub eax, CRect.top
    mov CRect.bottom, eax
    sub CRect.left, D3DA_DIALOG_EXTRA/2
    invoke SetWindowPos, [xsi].hWnd, 0, CRect.left, CRect.top, CRect.right, CRect.bottom, \
                         SWP_NOZORDER or SWP_NOACTIVATE
    invoke GetWindowRect, hBtn, addr BRect
    invoke MapWindowPoints, HWND_DESKTOP, [xsi].hWnd, addr BRect, 2
    add BRect.left, D3DA_DIALOG_EXTRA
    invoke SetWindowPos, hBtn, 0, BRect.left, BRect.top, 0, 0, \
                         SWP_NOZORDER or SWP_NOSIZE or SWP_NOACTIVATE
  endif

  invoke GetClientRect, [xsi].hWnd, addr CRect
  invoke GetWindowRect, hBtn, addr BRect
  invoke MapWindowPoints, HWND_DESKTOP, [xsi].hWnd, addr BRect, 2
  mov eax, BRect.top
  sub eax, 12                                           ;Gray band around the OK button
  mov Def.dHeight, eax
  mov Def.xCtlID, IDC_D3D11_ABOUT_VIEW
  mov Def.dStyle, 0
  mov Def.dExStyle, 0
  mov Def.sdPosX, 0
  mov Def.sdPosY, 0
  m2m Def.dWidth, CRect.right, ecx

  ;Center the link block: the labels end at the right tab stop, the links start at the left one.
  ;The labels (with the icons) are about 50 pixels wider than the links, so the border between
  ;them is 25 pixels right of the center. Tab stops are relative to the padding (20 pixels).
  mov eax, Def.dWidth
  shr eax, 1
  sub eax, 20 - 25 + D3DA_TAB_GAP/2
  mov sdTabR, eax
  add eax, D3DA_TAB_GAP
  mov sdTabL, eax
  invoke wsprintf, addr cTabs, $OfsCStr("{TR %d}{TL %d}"), sdTabR, sdTabL
  invoke StrCopy, addr cMarkup, offset szD3D11AboutMarkup
  invoke StrCat, addr cMarkup, addr cTabs
  invoke StrCat, addr cMarkup, offset szD3D11AboutLinks
  lea xax, cMarkup
  mov Def.pText, xax
  OCall [xsi].TxtView::TextView.Init, xsi, [xsi].hWnd, addr Def
  ;Use the full control width, not only the width of the longest text line. Otherwise {LINE}
  ;ends at the longest line and the divider is not centered.
  m2m [xsi].TxtView.Extent.x, Def.dWidth, eax
  or [xsi].TxtView.dFlags, TVIF_EXTENT_X_SET
  OCall [xsi].TxtView::TextView.SetExtent
  invoke InvalidateRect, [xsi].TxtView.hWnd, NULL, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11About.Done
; Purpose:    Finalize the object.
; Arguments:  None.
; Return:     Nothing.

Method D3D11About.Done, uses xsi
  SetObject xsi
  OCall [xsi].TxtView::TextView.Done
  .if [xsi].hLogo != 0
    invoke DestroyIcon, [xsi].hLogo
    mov [xsi].hLogo, 0
  .endif
  .if [xsi].hPicture != 0
    invoke DeleteObject, [xsi].hPicture
    mov [xsi].hPicture, 0
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11About.Init
; Purpose:    Initialize the dialog with the IDD_D3D11_ABOUT template.
; Arguments:  Arg1: -> Owner object.
;             Arg2: Parent window HANDLE.
; Return:     Nothing.

Method D3D11About.Init,, pOwner:POINTER, hParent:HWND
  SetObject xcx
  ACall xcx.Init, pOwner, hParent, IDD_D3D11_ABOUT
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11About.OnCtlColorStatic
; Purpose:    Event procedure for WM_CTLCOLORSTATIC: white background of the TextView.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     xax = Brush HANDLE.

Method D3D11About.OnCtlColorStatic,, wParam:WPARAM, lParam:LPARAM
  invoke GetStockObject, WHITE_BRUSH
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11About.OnNotify
; Purpose:    Event procedure for WM_NOTIFY: links, tooltip and logo of the TextView.
; Arguments:  Arg1: First message parameter.
;             Arg2: Second message parameter.
; Return:     Nothing.

Method D3D11About.OnNotify, uses xdi xsi, wParam:WPARAM, lParam:LPARAM
  local sdX:SDWORD, sdY:SDWORD, hMemDC:HDC, hPrvBmp:HBITMAP, bfn:BLENDFUNCTION

  SetObject xsi
  .if wParam == IDC_D3D11_ABOUT_VIEW
    mov xdi, lParam
    .if [xdi].NMHDR.code == TVNMC_APP_MOUSEUP
      .if [xdi].TVNM_APP.dID == D3DA_APP_OBJASM
        invoke ShellExecute, [xsi].hWnd, $OfsCStr("open"), \
                             $OfsCStr("http://objasm.x10host.com"), NULL, NULL, SW_SHOW
      .elseif [xdi].TVNM_APP.dID == D3DA_APP_MASM
        invoke ShellExecute, [xsi].hWnd, $OfsCStr("open"), \
                             $OfsCStr("https://masm32.com/"), NULL, NULL, SW_SHOW
      .elseif [xdi].TVNM_APP.dID == D3DA_APP_EMAIL
        invoke ShellExecute, [xsi].hWnd, $OfsCStr("open"), \
                             $OfsCStr("mailto:objasm@gmx.net"), NULL, NULL, SW_SHOW
      .endif

    .elseif [xdi].NMHDR.code == TVNMC_TIP
      .if [xdi].TVNM_TIP.dID == D3DA_INFO_BUILD
        c2m [xdi].TVNM_TIP.pText, offset szD3D11AboutBuild, xax
      .endif

    .elseif [xdi].NMHDR.code == TVNMC_DRAW
      .if [xdi].TVNM_DRAW.dID == 0
        ;Logo, the same distance to the border and to the text, vertically centered.
        ;The drawing coordinates start inside the padding.
        mov sdX, D3DA_LOGO_GAP
        .if [xsi].hPicture != 0
          mov eax, D3DA_TEXT_HEIGHT
          sub eax, [xsi].PicSize.y
        .else
          mov eax, D3DA_TEXT_HEIGHT - D3DA_LOGO_SIZE
        .endif
        sar eax, 1
        mov sdY, eax
        .if [xsi].hPicture != 0
          ;Premultiplied 32 bit bitmap from GDI+
          mov hMemDC, $invoke(CreateCompatibleDC, [xdi].TVNM_DRAW.hDC)
          mov hPrvBmp, $invoke(SelectObject, hMemDC, [xsi].hPicture)
          mov bfn.BlendOp, AC_SRC_OVER
          mov bfn.BlendFlags, 0
          mov bfn.SourceConstantAlpha, 255
          mov bfn.AlphaFormat, AC_SRC_ALPHA
          invoke AlphaBlend, [xdi].TVNM_DRAW.hDC, sdX, sdY, [xsi].PicSize.x, [xsi].PicSize.y, \
                             hMemDC, 0, 0, [xsi].PicSize.x, [xsi].PicSize.y, bfn
          invoke SelectObject, hMemDC, hPrvBmp
          invoke DeleteDC, hMemDC
        .elseif [xsi].hLogo != 0
          invoke DrawIconEx, [xdi].TVNM_DRAW.hDC, sdX, sdY, [xsi].hLogo, \
                             D3DA_LOGO_SIZE, D3DA_LOGO_SIZE, 0, 0, DI_NORMAL
        .endif

      .endif
    .endif
  .endif
MethodEnd

endif
