; ==================================================================================================
; Title:      ADE_NCStaticThemes.inc
; Author:     G. Friedrich
; Version:    C.1.1
; Purpose:    Static Non Client themes for Window objects.
; Notes:      Version C.1.0, November 2025
;               - Initial release.
;             Version C.1.1, November 2026
;               - Button and stripe colors are part of every color set (NC_THEME_CLRSET, Window
;                 C.1.3). New colors for the hovered and pressed buttons of the inactive and the
;                 flashing state, and for the stripes of the inactive state.
;               - Unused definitions removed.
;
;             Usage:
;               OCall pMyWindow::Window.SetNCTheme, addr NCBlueTheme
;               OCall pMyWindow::Window.SetNCTheme, NULL     ;Back to the standard OS frame
;               OCall pMyWindow::Window.SetNCFlash, 800, NCFP_BLINK, NCFP_BLINK_BITS
;               OCall pMyWindow::Window.SetNCFlash, 0, 0, 0  ;Stops the flashing
;
;             All structures are constant, they need no initialization. A metric set to zero is
;             taken from the native geometry of the OS and scales with the DPI.
;
;             Naming scheme:
;               NCT_<TAG>_<name>    Color of one theme   NCT_AMB_DEEP
;               NCT_<TAG>_<name>_I  Same color for the inactive window
;               NCT_FLAGS_<name>    Flag set             NCT_FLAGS_BASE
;               NC<Name>Theme       Theme structure      NCWarningTheme
;             Tags: BLU blue, GRN green, RED red, BLK black, AMB amber, ERR error red,
;                   CRM crimson.
;
;             Color values are COLORREF, that is 00BBGGRRh.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Flag sets
; --------------------------------------------------------------------------------------------------
; NCT_FLAGS_BASE is shared by all themes of this file:
;   NCF_KEEP_SIZE       the visible window size doesn't change when the theme is installed
;   NCF_KEEP_MENU       a menu bar of the window stays alive. Costs nothing without a menu.
;   NCF_MDL2_GLYPHS     caption glyphs drawn with the symbol font of the OS
;   NCF_SQUARE_CORNERS  square corners. Remove it to keep the corner treatment of the OS and
;                       with it the drop shadow.

NCT_FLAGS_BASE      equ   NCF_ENABLED or NCF_SHOW_ICON or NCF_SHOW_TEXT or NCF_ALL_BUTTONS or \
                          NCF_SIZEABLE or NCF_KEEP_SIZE or NCF_KEEP_MENU or NCF_MDL2_GLYPHS or \
                          NCF_SQUARE_CORNERS

NCT_FLAGS_GRADIENT  equ   NCT_FLAGS_BASE or NCF_GRADIENT
NCT_FLAGS_SOLID     equ   NCT_FLAGS_BASE or NCF_CENTER_TEXT
NCT_FLAGS_TAPE      equ   NCT_FLAGS_BASE or NCF_CAPTION_TAPE or NCF_CENTER_TEXT
NCT_FLAGS_TAPE_LEFT equ   NCT_FLAGS_BASE or NCF_CAPTION_TAPE  ;Left aligned text, tape right of it
;Chevrons instead of hazard tape beside the caption: [ ] <<<<< Caption >>>>> [ ] [ ] [ ]
;Both use the same ribbon and the same two colors, dClrCaption2 and dClrStripe, so a theme is
;switched from one look to the other by exchanging the flag set alone.
NCT_FLAGS_CHEVRON   equ   NCT_FLAGS_BASE or NCF_CAPTION_CHEVRON or NCF_CENTER_TEXT


; --------------------------------------------------------------------------------------------------
; Colors
; --------------------------------------------------------------------------------------------------
; Hovered and pressed buttons need a color of their own in every state: a hover color made for
; the active caption is hardly visible on the inactive one. The close button keeps the red of the
; OS in all states, as native windows do.

;--- Common ---------------------------------------------------------------------------------------
NCT_WHITE           equ   00FFFFFFh       ;RGB(255,255,255)
NCT_CLOSE_HOT       equ   002311E8h       ;RGB(232, 17, 35)   The red the OS uses itself
NCT_CLOSE_PUSHED    equ   006A3A8Bh       ;RGB(139, 58, 106)  Pressed close button, as the OS does
NCT_NO_STRIPE       equ   0               ;Theme without stripes, chevrons or tape

;--- BLU: blue, the accent of a fresh Windows installation -----------------------------------------
NCT_BLU_CAPTION1    equ   00D77800h       ;RGB(  0,120,215)   Caption gradient start
NCT_BLU_CAPTION2    equ   009E5A00h       ;RGB(  0, 90,158)   Caption gradient end, also the frame
NCT_BLU_TEXT        equ   NCT_WHITE
NCT_BLU_BTN_HOT     equ   00DF9133h       ;RGB( 51,145,223)
NCT_BLU_BTN_PUSHED  equ   00E7AC66h       ;RGB(102,172,231)
NCT_BLU_CAPTION_I   equ   007A6040h       ;RGB( 64, 96,122)   Inactive, desaturated
NCT_BLU_TEXT_I      equ   00EEE4D8h       ;RGB(216,228,238)
NCT_BLU_BTN_HOT_I   equ   00987A56h       ;RGB( 86,122,152)   Lighter than the inactive caption
NCT_BLU_BTN_PUSHED_I equ  00B0926Eh       ;RGB(110,146,176)

;--- GRN: green, the accent the OS uses for its own success states ---------------------------------
NCT_GRN_CAPTION1    equ   00107C10h       ;RGB( 16,124, 16)   Caption gradient start
NCT_GRN_CAPTION2    equ   000C5A0Ch       ;RGB( 12, 90, 12)   Caption gradient end, also the frame
NCT_GRN_TEXT        equ   NCT_WHITE
NCT_GRN_BTN_HOT     equ   002D962Dh       ;RGB( 45,150, 45)
NCT_GRN_BTN_PUSHED  equ   0050AF50h       ;RGB( 80,175, 80)
NCT_GRN_CAPTION_I   equ   00405A40h       ;RGB( 64, 90, 64)   Inactive, desaturated
NCT_GRN_TEXT_I      equ   00DCE8DCh       ;RGB(220,232,220)
NCT_GRN_BTN_HOT_I   equ   00547454h       ;RGB( 84,116, 84)
NCT_GRN_BTN_PUSHED_I equ  006A8C6Ah       ;RGB(106,140,106)

;--- RED: red frame in the native geometry ---------------------------------------------------------
NCT_RED_CAPTION     equ   001010B0h       ;RGB(176, 16, 16)   Caption and frame
NCT_RED_TEXT        equ   NCT_WHITE
NCT_RED_BTN_HOT     equ   003A3AD0h       ;RGB(208, 58, 58)
NCT_RED_BTN_PUSHED  equ   0000008Ch       ;RGB(140,  0,  0)
NCT_RED_CAPTION_I   equ   004A4A8Ch       ;RGB(140, 74, 74)   Inactive, desaturated
NCT_RED_TEXT_I      equ   00E8E8F0h       ;RGB(240,232,232)
NCT_RED_BTN_HOT_I   equ   006060A6h       ;RGB(166, 96, 96)   Lighter, pressed darker, as active
NCT_RED_BTN_PUSHED_I equ  00343470h       ;RGB(112, 52, 52)

;--- BLK: black ------------------------------------------------------------------------------------
NCT_BLK_CAPTION     equ   001B1B1Bh       ;RGB( 27, 27, 27)   Caption, flat
NCT_BLK_BORDER      equ   003F3F3Fh       ;RGB( 63, 63, 63)   Frame, clearly lighter than the
                                          ;  caption so that the window keeps a visible outline
                                          ;  on a dark desktop
NCT_BLK_TEXT        equ   NCT_WHITE       ;                   17.2 : 1
NCT_BLK_CAPTION_I   equ   00393939h       ;RGB( 57, 57, 57)   Inactive, a gray instead of a
                                          ;  second black. The difference to the active caption
                                          ;  is what tells the two states apart on a dark
                                          ;  desktop, and 27 against 43 was hard to see.
NCT_BLK_BORDER_I    equ   00595959h       ;RGB( 89, 89, 89)   Inactive, keeps the 1.6 : 1 step
                                          ;  to the caption that the active frame has as well
NCT_BLK_TEXT_I      equ   00AAAAAAh       ;RGB(170,170,170)    5.0 : 1, raised with the
                                          ;  background to hold the readability it had
NCT_BLK_BTN_HOT     equ   00454545h       ;RGB( 69, 69, 69)   Lighter than both captions, the
NCT_BLK_BTN_PUSHED  equ   00585858h       ;RGB( 88, 88, 88)     hover has to show on an
                                          ;  inactive window too, where the band is 57
NCT_BLK_BTN_HOT_I   equ   004E4E4Eh       ;RGB( 78, 78, 78)   On the inactive gray (57)
NCT_BLK_BTN_PUSHED_I equ  00666666h       ;RGB(102,102,102)

;--- AMB: amber, the warning signal ----------------------------------------------------------------
NCT_AMB_INK         equ   00141414h       ;RGB( 20, 20, 20)   Caption text, tape diagonals
NCT_AMB_DEEP        equ   000C7EF0h       ;RGB(240,126, 12)   Phase A, orange pole, 30 deg,  6.8 : 1
NCT_AMB_ACCENT_HI   equ   0000B9FFh       ;RGB(255,185,  0)   Phase B, yellow pole
NCT_AMB_ACCENT      equ   0000E1FCh       ;RGB(252,225,  0)   Tape base, not flashing
NCT_AMB_DARK        equ   000458B0h       ;RGB(176, 88,  4)   Frame, bezel below the caption
NCT_AMB_BTN_HOT     equ   0078DEFFh       ;RGB(255,222,120)   14.2 : 1
NCT_AMB_BTN_PUSHED  equ   000064CAh       ;RGB(202,100,  0)   4.7 : 1
NCT_AMB_BTN_HOT_A   equ   0000BEE6h       ;RGB(230,190,  0)   Flashing, on the yellow caption
NCT_AMB_BTN_PUSHED_A equ  000096C8h       ;RGB(200,150,  0)     darker instead of lighter
NCT_AMB_DEEP_I      equ   00225670h       ;RGB(112, 86, 34)   Inactive,           5.4 : 1
NCT_AMB_DARK_I      equ   001C4256h       ;RGB( 86, 66, 28)
NCT_AMB_TEXT_I      equ   00CEE2ECh       ;RGB(236,226,206)   Inactive caption text
NCT_AMB_ACCENT_I    equ   00206C92h       ;RGB(146,108, 32)   Inactive tape base
NCT_AMB_INK_I       equ   001E303Ch       ;RGB( 60, 48, 30)   Inactive tape diagonals, faded
NCT_AMB_BTN_HOT_I   equ   00346E8Ch       ;RGB(140,110, 52)
NCT_AMB_BTN_PUSHED_I equ  00164258h       ;RGB( 88, 66, 22)

;--- ERR: error, flat red --------------------------------------------------------------------------
NCT_ERR_CAPTION     equ   0000008Ch       ;RGB(140,  0,  0)   Caption and frame
NCT_ERR_TEXT        equ   NCT_WHITE
NCT_ERR_BTN_HOT     equ   003A3AD0h       ;RGB(208, 58, 58)
NCT_ERR_BTN_PUSHED  equ   000000B4h       ;RGB(180,  0,  0)
NCT_ERR_CAPTION_I   equ   00323268h       ;RGB(104, 50, 50)   Inactive
NCT_ERR_TEXT_I      equ   00E8E8F0h       ;RGB(240,232,232)
NCT_ERR_BTN_HOT_I   equ   00484886h       ;RGB(134, 72, 72)
NCT_ERR_BTN_PUSHED_I equ  00242454h       ;RGB( 84, 36, 36)
NCT_ERR_ACCENT      equ   000000D2h       ;RGB(210,  0,  0)   Tape base beside the caption text
NCT_ERR_INK         equ   00FFFFFFh       ;RGB(255,255,255)   Tape diagonals, white
NCT_ERR_ACCENT_I    equ   00484888h       ;RGB(136, 72, 72)   Inactive tape base
NCT_ERR_INK_I       equ   00B4B4C8h       ;RGB(200,180,180)   Inactive tape diagonals, faded white

;--- CRM: crimson, the error signal of the blink theme ---------------------------------------------
NCT_CRM_DEEP        equ   002020A3h       ;RGB(163, 32, 32)   Caption,            7.5 : 1
NCT_CRM_DARK        equ   0015156Eh       ;RGB(110, 21, 21)   Frame
NCT_CRM_LOUD        equ   001C2BC4h       ;RGB(196, 43, 28)   Tape base
NCT_CRM_TAPE_LINE   equ   00E4E6F0h       ;RGB(240,230,228)   Tape diagonals
NCT_CRM_BTN_HOT     equ   003A3ABCh       ;RGB(188, 58, 58)
NCT_CRM_BTN_PUSHED  equ   0014147Eh       ;RGB(126, 20, 20)
NCT_CRM_DEEP_I      equ   003A3A6Eh       ;RGB(110, 58, 58)   Inactive
NCT_CRM_DARK_I      equ   0028284Eh       ;RGB( 78, 40, 40)
NCT_CRM_TEXT_I      equ   00DADAEAh       ;RGB(234,218,218)
NCT_CRM_LOUD_I      equ   00333A7Ah       ;RGB(122, 58, 51)   Inactive tape base
NCT_CRM_TAPE_LINE_I equ   00ACB0C4h       ;RGB(196,176,172)   Inactive tape diagonals, faded
NCT_CRM_BTN_HOT_I   equ   0050508Ah       ;RGB(138, 80, 80)
NCT_CRM_BTN_PUSHED_I equ  002A2A56h       ;RGB( 86, 42, 42)
NCT_CRM_BRIGHT      equ   004E5AFFh       ;RGB(255, 90, 78)   Caption of the bright phase
NCT_CRM_ACCENT      equ   003834D1h       ;RGB(209, 52, 56)   Tape base while flashing
NCT_CRM_ACCENT_HI   equ   006B6BFFh       ;RGB(255,107,107)   Frame while flashing
NCT_CRM_INK         equ   00080A2Ah       ;RGB( 42, 10,  8)   Text on it,         6.0 : 1
NCT_CRM_BTN_HOT_A   equ   007882FFh       ;RGB(255,130,120)   Flashing, on the bright caption
NCT_CRM_BTN_PUSHED_A equ  00323CDCh       ;RGB(220, 60, 50)


; --------------------------------------------------------------------------------------------------
; Theme structures
; --------------------------------------------------------------------------------------------------
; Field order:
;   dFlags
;   dCaptionHeight, dBorderWidth, dBottomHeight, dButtonWidth, dIconSize, dPadding
;   ClrActive    {dClrCaption1, dClrCaption2, dClrText, dClrBorder, dClrGlyph,
;                 dClrBtnHot, dClrBtnPushed, dClrBtnCloseHot, dClrBtnClosePushed, dClrStripe}
;   ClrInactive  {the same ten, for the inactive window}
;   ClrAlternate {the same ten, used while the frame is flashing}
;   hFont
;
; The three color sets are NC_THEME_CLRSET structures, so each of them is written as one braced
; group of ten colors: five for caption and frame, then hot, pushed, close hot, close pushed and
; stripe.
;
; The alternate set is only used while the frame is flashing (Window.SetNCFlash). Where it repeats
; the active set, a SetNCFlash call that was forgotten somewhere cannot make the window blink.
; Only the two blink themes have a different alternate set, and there the whole caption takes
; part: a dark caption with white text alternates with a bright one carrying dark text, so the
; window title stays readable in both phases.

.data

align 4
NCBlueTheme           NC_THEME  {NCT_FLAGS_GRADIENT, \
                           0, 0, 0, 0, 0, 0, \
                           {NCT_BLU_CAPTION1, NCT_BLU_CAPTION2, NCT_BLU_TEXT, \
                            NCT_BLU_CAPTION2, NCT_BLU_TEXT, \
                            NCT_BLU_BTN_HOT, NCT_BLU_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_BLU_CAPTION_I, NCT_BLU_CAPTION_I, NCT_BLU_TEXT_I, \
                            NCT_BLU_CAPTION_I, NCT_BLU_TEXT_I, \
                            NCT_BLU_BTN_HOT_I, NCT_BLU_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_BLU_CAPTION1, NCT_BLU_CAPTION2, NCT_BLU_TEXT, \
                            NCT_BLU_CAPTION2, NCT_BLU_TEXT, \
                            NCT_BLU_BTN_HOT, NCT_BLU_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           0}

align 4
NCGreenTheme          NC_THEME  {NCT_FLAGS_GRADIENT, \
                           0, 0, 0, 0, 0, 0, \
                           {NCT_GRN_CAPTION1, NCT_GRN_CAPTION2, NCT_GRN_TEXT, \
                            NCT_GRN_CAPTION2, NCT_GRN_TEXT, \
                            NCT_GRN_BTN_HOT, NCT_GRN_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_GRN_CAPTION_I, NCT_GRN_CAPTION_I, NCT_GRN_TEXT_I, \
                            NCT_GRN_CAPTION_I, NCT_GRN_TEXT_I, \
                            NCT_GRN_BTN_HOT_I, NCT_GRN_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_GRN_CAPTION1, NCT_GRN_CAPTION2, NCT_GRN_TEXT, \
                            NCT_GRN_CAPTION2, NCT_GRN_TEXT, \
                            NCT_GRN_BTN_HOT, NCT_GRN_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           0}

align 4
NCRedTheme            NC_THEME  {NCT_FLAGS_BASE, \
                           0, 0, 0, 0, 0, 0, \
                           {NCT_RED_CAPTION, NCT_RED_CAPTION, NCT_RED_TEXT, \
                            NCT_RED_CAPTION, NCT_RED_TEXT, \
                            NCT_RED_BTN_HOT, NCT_RED_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_RED_CAPTION_I, NCT_RED_CAPTION_I, NCT_RED_TEXT_I, \
                            NCT_RED_CAPTION_I, NCT_RED_TEXT_I, \
                            NCT_RED_BTN_HOT_I, NCT_RED_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_RED_CAPTION, NCT_RED_CAPTION, NCT_RED_TEXT, \
                            NCT_RED_CAPTION, NCT_RED_TEXT, \
                            NCT_RED_BTN_HOT, NCT_RED_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           0}

;Frame and MDI child themes: active = blue caption, inactive and flashing = black/gray, so their
;buttons take the black hover colors in those two states.
align 4
NcFrameTheme          NC_THEME  {NCT_FLAGS_BASE, \
                           0, 3, 0, 0, 0, 0, \
                           {NCT_BLU_CAPTION1, NCT_BLU_CAPTION1, NCT_BLK_TEXT, \
                            NCT_BLU_CAPTION1, NCT_BLK_TEXT, \
                            NCT_BLU_BTN_HOT, NCT_BLU_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_BLK_CAPTION_I, NCT_BLK_CAPTION_I, NCT_BLK_TEXT_I, \
                            NCT_BLK_BORDER_I, NCT_BLK_TEXT_I, \
                            NCT_BLK_BTN_HOT_I, NCT_BLK_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_BLK_CAPTION, NCT_BLK_CAPTION, NCT_BLK_TEXT, \
                            NCT_BLK_BORDER, NCT_BLK_TEXT, \
                            NCT_BLK_BTN_HOT, NCT_BLK_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           0}

align 4
NcMdiChildTheme       NC_THEME  {NCT_FLAGS_BASE, \
                           0, 3, 0, 0, 0, 0, \
                           {NCT_BLU_CAPTION1, NCT_BLU_CAPTION1, NCT_BLK_TEXT, \
                            NCT_BLU_CAPTION1, NCT_BLK_TEXT, \
                            NCT_BLU_BTN_HOT, NCT_BLU_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_BLK_CAPTION_I, NCT_BLK_CAPTION_I, NCT_BLK_TEXT_I, \
                            NCT_BLK_BORDER_I, NCT_BLK_TEXT_I, \
                            NCT_BLK_BTN_HOT_I, NCT_BLK_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_BLK_CAPTION, NCT_BLK_CAPTION, NCT_BLK_TEXT, \
                            NCT_BLK_BORDER, NCT_BLK_TEXT, \
                            NCT_BLK_BTN_HOT, NCT_BLK_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           0}

align 4
;Warning: amber caption, left aligned text like the error theme
NCWarningTheme        NC_THEME  {NCT_FLAGS_BASE, \
                           0, 0, 0, 0, 0, 0, \
                           {NCT_AMB_DEEP, NCT_AMB_DEEP, NCT_WHITE, \
                            NCT_AMB_DARK, NCT_WHITE, \
                            NCT_AMB_BTN_HOT, NCT_AMB_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_AMB_DEEP_I, NCT_AMB_DEEP_I, NCT_AMB_TEXT_I, \
                            NCT_AMB_DARK_I, NCT_AMB_TEXT_I, \
                            NCT_AMB_BTN_HOT_I, NCT_AMB_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_AMB_DEEP, NCT_AMB_DEEP, NCT_WHITE, \
                            NCT_AMB_DARK, NCT_WHITE, \
                            NCT_AMB_BTN_HOT, NCT_AMB_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           0}

align 4
;Error: red caption, left aligned text, hazard tape (band) right of it
NCErrorTheme          NC_THEME  {NCT_FLAGS_TAPE_LEFT, \
                           0, 0, 0, 0, 0, 0, \
                           {NCT_ERR_CAPTION, NCT_ERR_ACCENT, NCT_ERR_TEXT, \
                            NCT_ERR_CAPTION, NCT_ERR_TEXT, \
                            NCT_ERR_BTN_HOT, NCT_ERR_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_ERR_INK}, \
                           {NCT_ERR_CAPTION_I, NCT_ERR_ACCENT_I, NCT_ERR_TEXT_I, \
                            NCT_ERR_CAPTION_I, NCT_ERR_TEXT_I, \
                            NCT_ERR_BTN_HOT_I, NCT_ERR_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_ERR_INK_I}, \
                           {NCT_ERR_CAPTION, NCT_ERR_ACCENT, NCT_ERR_TEXT, \
                            NCT_ERR_CAPTION, NCT_ERR_TEXT, \
                            NCT_ERR_BTN_HOT, NCT_ERR_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_ERR_INK}, \
                           0}

;Frame window variants (border as NcFrameTheme), used while the output pane is maximized
align 4
NcFrameErrorTheme     NC_THEME  {NCT_FLAGS_TAPE_LEFT, \
                           0, 3, 0, 0, 0, 0, \
                           {NCT_ERR_CAPTION, NCT_ERR_ACCENT, NCT_ERR_TEXT, \
                            NCT_ERR_CAPTION, NCT_ERR_TEXT, \
                            NCT_ERR_BTN_HOT, NCT_ERR_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_ERR_INK}, \
                           {NCT_ERR_CAPTION_I, NCT_ERR_ACCENT_I, NCT_ERR_TEXT_I, \
                            NCT_ERR_CAPTION_I, NCT_ERR_TEXT_I, \
                            NCT_ERR_BTN_HOT_I, NCT_ERR_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_ERR_INK_I}, \
                           {NCT_ERR_CAPTION, NCT_ERR_ACCENT, NCT_ERR_TEXT, \
                            NCT_ERR_CAPTION, NCT_ERR_TEXT, \
                            NCT_ERR_BTN_HOT, NCT_ERR_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_ERR_INK}, \
                           0}

align 4
NcFrameWarningTheme   NC_THEME  {NCT_FLAGS_BASE, \
                           0, 3, 0, 0, 0, 0, \
                           {NCT_AMB_DEEP, NCT_AMB_DEEP, NCT_WHITE, \
                            NCT_AMB_DARK, NCT_WHITE, \
                            NCT_AMB_BTN_HOT, NCT_AMB_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_AMB_DEEP_I, NCT_AMB_DEEP_I, NCT_AMB_TEXT_I, \
                            NCT_AMB_DARK_I, NCT_AMB_TEXT_I, \
                            NCT_AMB_BTN_HOT_I, NCT_AMB_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           {NCT_AMB_DEEP, NCT_AMB_DEEP, NCT_WHITE, \
                            NCT_AMB_DARK, NCT_WHITE, \
                            NCT_AMB_BTN_HOT, NCT_AMB_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_NO_STRIPE}, \
                           0}

align 4
NCBlinkAttentionTheme NC_THEME  {NCT_FLAGS_CHEVRON, \
                           0, 0, 0, 0, 0, 0, \
                           {NCT_AMB_DEEP, NCT_AMB_ACCENT, NCT_WHITE, \
                            NCT_AMB_DARK, NCT_WHITE, \
                            NCT_AMB_BTN_HOT, NCT_AMB_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_AMB_INK}, \
                           {NCT_AMB_DEEP_I, NCT_AMB_ACCENT_I, NCT_AMB_TEXT_I, \
                            NCT_AMB_DARK_I, NCT_AMB_TEXT_I, \
                            NCT_AMB_BTN_HOT_I, NCT_AMB_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_AMB_INK_I}, \
                           {NCT_AMB_ACCENT, NCT_AMB_ACCENT_HI, NCT_AMB_INK, \
                            NCT_AMB_ACCENT_HI, NCT_AMB_INK, \
                            NCT_AMB_BTN_HOT_A, NCT_AMB_BTN_PUSHED_A, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_AMB_INK}, \
                           0}

align 4
NCBlinkWarningTheme   NC_THEME  {NCT_FLAGS_TAPE, \
                           0, 0, 0, 0, 0, 0, \
                           {NCT_AMB_DEEP, NCT_AMB_ACCENT, NCT_WHITE, \
                            NCT_AMB_DARK, NCT_WHITE, \
                            NCT_AMB_BTN_HOT, NCT_AMB_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_AMB_INK}, \
                           {NCT_AMB_DEEP_I, NCT_AMB_ACCENT_I, NCT_AMB_TEXT_I, \
                            NCT_AMB_DARK_I, NCT_AMB_TEXT_I, \
                            NCT_AMB_BTN_HOT_I, NCT_AMB_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_AMB_INK_I}, \
                           {NCT_AMB_ACCENT, NCT_AMB_ACCENT_HI, NCT_AMB_INK, \
                            NCT_AMB_ACCENT_HI, NCT_AMB_INK, \
                            NCT_AMB_BTN_HOT_A, NCT_AMB_BTN_PUSHED_A, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_AMB_INK}, \
                           0}

align 4
NCBlinkErrorTheme     NC_THEME  {NCT_FLAGS_TAPE, \
                           0, 0, 0, 0, 0, 0, \
                           {NCT_CRM_DEEP, NCT_CRM_LOUD, NCT_WHITE, \
                            NCT_CRM_DARK, NCT_WHITE, \
                            NCT_CRM_BTN_HOT, NCT_CRM_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_CRM_TAPE_LINE}, \
                           {NCT_CRM_DEEP_I, NCT_CRM_LOUD_I, NCT_CRM_TEXT_I, \
                            NCT_CRM_DARK_I, NCT_CRM_TEXT_I, \
                            NCT_CRM_BTN_HOT_I, NCT_CRM_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_CRM_TAPE_LINE_I}, \
                           {NCT_CRM_BRIGHT, NCT_CRM_ACCENT, NCT_CRM_INK, \
                            NCT_CRM_ACCENT_HI, NCT_CRM_INK, \
                            NCT_CRM_BTN_HOT_A, NCT_CRM_BTN_PUSHED_A, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_CRM_TAPE_LINE}, \
                           0}

;Same as NCBlinkErrorTheme, for message boxes
align 4
NCMBBlinkErrorTheme   NC_THEME  {NCT_FLAGS_TAPE, \
                           0, 0, 0, 0, 0, 0, \
                           {NCT_CRM_DEEP, NCT_CRM_LOUD, NCT_WHITE, \
                            NCT_CRM_DARK, NCT_WHITE, \
                            NCT_CRM_BTN_HOT, NCT_CRM_BTN_PUSHED, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_CRM_TAPE_LINE}, \
                           {NCT_CRM_DEEP_I, NCT_CRM_LOUD_I, NCT_CRM_TEXT_I, \
                            NCT_CRM_DARK_I, NCT_CRM_TEXT_I, \
                            NCT_CRM_BTN_HOT_I, NCT_CRM_BTN_PUSHED_I, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_CRM_TAPE_LINE_I}, \
                           {NCT_CRM_BRIGHT, NCT_CRM_ACCENT, NCT_CRM_INK, \
                            NCT_CRM_ACCENT_HI, NCT_CRM_INK, \
                            NCT_CRM_BTN_HOT_A, NCT_CRM_BTN_PUSHED_A, NCT_CLOSE_HOT, NCT_CLOSE_PUSHED, NCT_CRM_TAPE_LINE}, \
                           0}
