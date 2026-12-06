; ==================================================================================================
; Title:      ConsoleApp.asm
; Author:     G. Friedrich
; Version:    C.2.1
; Purpose:    ObjAsm ConsoleApp demonstration.
; Notes:      Version C.2.1, December 2026
;               - Menu driven tour of the ConsoleApp features: colors, cursor, keyboard and line
;                 input, spinner and progress bar, caption and icon, host detection, Print
;                 versus Write and virtual terminal sequences.
;               - Without console input (e.g. "echo. | ConsoleApp") a short report is printed
;                 instead of the menu, which could never be answered.
;               - The cursor is shown again after it was hidden, colors, caption and icon are
;                 restored at the end.
;               - An exclamation mark in a $OfsCStr string is lost (also when doubled), so
;                 it is written as 21h.
;             Version C.2.0, January 2023
;               - Initial release.
; ==================================================================================================


% include @Environ(OBJASM_PATH)\Code\Macros\Model.inc
SysSetup OOP, CON32, WIDE_STRING, CPU(SSE2, FPU), DEBUG(WND)

% include &IncPath&Windows\tlhelp32.inc

MakeObjects Primer, Stream, ConsoleApp

include ConsoleApp_Shared.inc

DEMO_CAPTION        textequ <"ObjAsm ConsoleApp demo">
PROMPT_ROW          equ   23                                    ;Row of the "Press any key" line
FRAME_LEFT          equ   2                                     ;Cursor demo frame
FRAME_TOP           equ   4
FRAME_RIGHT         equ   61
FRAME_BOTTOM        equ   17

if TARGET_STR_TYPE eq STR_TYPE_WIDE                             ;Box drawing characters
  BOX_H             equ   2500h
  BOX_V             equ   2502h
  BOX_TL            equ   250Ch
  BOX_TR            equ   2510h
  BOX_BL            equ   2514h
  BOX_BR            equ   2518h
else
  BOX_H             equ   '-'
  BOX_V             equ   '|'
  BOX_TL            equ   '+'
  BOX_TR            equ   '+'
  BOX_BL            equ   '+'
  BOX_BR            equ   '+'
endif

Object Application, ApplicationID, ConsoleApp                   ;Console application
  RedefineMethod    Run                                         ;Run method redefinition
  StaticMethod      DemoCaption
  StaticMethod      DemoColors
  StaticMethod      DemoCursor
  StaticMethod      DemoHost
  StaticMethod      DemoKeyboard
  StaticMethod      DemoProgress
  StaticMethod      DemoVT
  StaticMethod      DrawFrame,        DWORD, DWORD, DWORD, DWORD
  StaticMethod      GotoXY,           DWORD, DWORD
  StaticMethod      Header,           PSTRING
  StaticMethod      MenuItem,         DWORD, PSTRING
  StaticMethod      Report
  StaticMethod      WaitForKey
  StaticMethod      WriteAt,          DWORD, DWORD, PSTRING
  StaticMethod      WriteChars,       DWORD, DWORD

  DefineVariable    dTop,             DWORD,    0               ;Buffer row of the screen top
  DefineVariable    dWidth,           DWORD,    80              ;Window width in characters
  DefineVariable    wAttrText,        WORD,     FOREGROUND_WHITE
  DefineVariable    wAttrHilite,      WORD,     FOREGROUND_INTENSE_YELLOW
  DefineVariable    wAttrTitle,       WORD,     FOREGROUND_INTENSE_WHITE or BACKGROUND_BLUE
  DefineVariable    pOrgCaption,      PSTRING,  NULL            ;Caption found at start
  DefineVariable    dIconChanged,     DWORD,    FALSE
ObjectEnd


.data
;Pairs of CAF_xxx flag and description, used by DemoHost and Report
FlagTable label POINTER
  POINTER CAF_REDIRECTED,    $OfsCStr("stdout is redirected            CAF_REDIRECTED   ")
  POINTER CAF_INTERACTIVE,   $OfsCStr("stdin is a console              CAF_INTERACTIVE  ")
  POINTER CAF_OWNCONSOLE,    $OfsCStr("console closes with the program CAF_OWNCONSOLE   ")
  POINTER CAF_HOST_CMD,      $OfsCStr("started from cmd.exe            CAF_HOST_CMD     ")
  POINTER CAF_HOST_PS,       $OfsCStr("started from PowerShell         CAF_HOST_PS      ")
  POINTER CAF_HOST_WT,       $OfsCStr("inside Windows Terminal         CAF_HOST_WT      ")
  POINTER CAF_HOST_CONEMU,   $OfsCStr("inside ConEmu                   CAF_HOST_CONEMU  ")
  POINTER CAF_HOST_EXPLORER, $OfsCStr("started from Explorer           CAF_HOST_EXPLORER")
FLAG_COUNT equ ($ - FlagTable)/(2*sizeof(POINTER))

.code
; --------------------------------------------------------------------------------------------------
; Method:     Application.DemoCaption
; Purpose:    Show GetCaption, GetOriginalCaption, SetCaption and SetIcon.
; Arguments:  None.
; Return:     Nothing.

Method Application.DemoCaption, uses xbx xsi
  SetObject xsi
  OCall xsi.Header, $OfsCStr("Caption and icon: GetCaption, GetOriginalCaption, SetCaption, SetIcon")

  OCall xsi.WriteAt, 2, 2, $OfsCStr("GetCaption:         ")
  OCall xsi.GetCaption
  mov xbx, xax
  OCall xsi.SetColor, [xsi].wAttrHilite
  OCall xsi.Write, xbx
  OCall xsi.SetColor, [xsi].wAttrText
  invoke StrDispose, xbx                                ;GetCaption returns a new string

  OCall xsi.WriteAt, 2, 3, $OfsCStr("GetOriginalCaption: ")
  OCall xsi.GetOriginalCaption
  mov xbx, xax
  OCall xsi.SetColor, [xsi].wAttrHilite
  OCall xsi.Write, xbx
  OCall xsi.SetColor, [xsi].wAttrText
  invoke StrDispose, xbx

  OCall xsi.SetCaption, $OfsCStr("Caption changed by ConsoleApp.SetCaption")
  OCall xsi.WriteAt, 2, 5, $OfsCStr("After SetCaption:   ")
  OCall xsi.GetCaption
  mov xbx, xax
  OCall xsi.SetColor, [xsi].wAttrHilite
  OCall xsi.Write, xbx
  OCall xsi.SetColor, [xsi].wAttrText
  invoke StrDispose, xbx
  OCall xsi.WriteAt, 2, 6, $OfsCStr("Look at the title bar or the tab of the terminal.")

  invoke LoadIcon, hInstance, $OfsCStr("ICON_APP")
  .if xax != NULL
    OCall xsi.SetIcon, xax
    mov [xsi].dIconChanged, TRUE
    OCall xsi.WriteAt, 2, 8, $OfsCStr("SetIcon has put the ObjAsm icon on the console window.")
    OCall xsi.WriteAt, 2, 9, $OfsCStr("Only a classic console window shows it, Windows Terminal ignores it.")
  .endif

  OCall xsi.WaitForKey
  OCall xsi.SetCaption, $OfsCStr(DEMO_CAPTION)
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DemoColors
; Purpose:    Show all 256 combinations of foreground and background colors.
; Arguments:  None.
; Return:     Nothing.

Method Application.DemoColors, uses xbx xdi xsi
  local cBuffer[16]:CHR, dColumn:DWORD, dRow:DWORD

  SetObject xsi
  OCall xsi.Header, $OfsCStr("Colors: SetColor with all foreground and background combinations")
  OCall xsi.WriteAt, 2, 2, $OfsCStr("Foreground 0 to F from left to right, background 0 to F from top to bottom.")

  xor edi, edi                                          ;Column headers
  .while edi < 16
    mov eax, edi
    shl eax, 2
    add eax, 6
    mov dColumn, eax
    invoke wsprintf, addr cBuffer, $OfsCStr("%X"), edi
    OCall xsi.WriteAt, dColumn, 4, addr cBuffer
    inc edi
  .endw

  xor ebx, ebx                                          ;Background
  .while ebx < 16
    lea eax, [ebx + 5]
    mov dRow, eax
    OCall xsi.SetColor, [xsi].wAttrText
    invoke wsprintf, addr cBuffer, $OfsCStr("%X"), ebx
    OCall xsi.WriteAt, 2, dRow, addr cBuffer
    OCall xsi.Write, $OfsCStr("  ")
    xor edi, edi                                        ;Foreground
    .while edi < 16
      mov eax, ebx
      shl eax, 4
      or eax, edi
      OCall xsi.SetColor, ax
      OCall xsi.Write, $OfsCStr(" Ab ")
      inc edi
    .endw
    inc ebx
  .endw

  OCall xsi.SetColor, [xsi].wAttrText
  OCall xsi.WriteAt, 2, 21, $OfsCStr("Example: SetColor, FOREGROUND_INTENSE_YELLOW or BACKGROUND_BLUE gives ")
  OCall xsi.SetColor, FOREGROUND_INTENSE_YELLOW or BACKGROUND_BLUE
  OCall xsi.Write, $OfsCStr(" 1E ")
  OCall xsi.SetColor, [xsi].wAttrText
  OCall xsi.WaitForKey
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DemoCursor
; Purpose:    Move a star with the arrow keys using SetCursorPos and GetCursorPos.
; Arguments:  None.
; Return:     Nothing.

Method Application.DemoCursor, uses xbx xdi xsi
  local cBuffer[128]:CHR, dPosX:DWORD, dPosY:DWORD, dHidden:DWORD, dAbsY:DWORD

  SetObject xsi
  OCall xsi.Header, $OfsCStr("Cursor: SetCursorPos, GetCursorPos, HideCursor and ShowCursor")
  OCall xsi.WriteAt, 2, 2, $OfsCStr("Move the star with the arrow keys, H hides or shows the cursor, Esc returns.")
  OCall xsi.DrawFrame, FRAME_LEFT, FRAME_TOP, FRAME_RIGHT, FRAME_BOTTOM

  mov dPosX, (FRAME_LEFT + FRAME_RIGHT)/2
  mov dPosY, (FRAME_TOP + FRAME_BOTTOM)/2
  mov dHidden, FALSE
  .while TRUE
    OCall xsi.SetColor, [xsi].wAttrHilite
    OCall xsi.WriteAt, dPosX, dPosY, $OfsCStr("*")
    OCall xsi.SetColor, [xsi].wAttrText

    ;Put the cursor on the star and ask the console where it is
    mov eax, dPosY
    add eax, [xsi].dTop
    mov dAbsY, eax
    OCall xsi.SetCursorPos, dPosX, dAbsY
    OCall xsi.GetCursorPos
    mov ebx, eax
    mov edi, ecx
    .if dHidden == FALSE
      mov xax, $OfsCStr("visible")
    .else
      mov xax, $OfsCStr("hidden ")
    .endif
    invoke wsprintf, addr cBuffer, $OfsCStr("GetCursorPos: column %2u, row %4u    cursor %s"), \
                     ebx, edi, xax
    OCall xsi.WriteAt, 2, FRAME_BOTTOM + 2, addr cBuffer
    OCall xsi.SetCursorPos, dPosX, dAbsY

    OCall xsi.GetInputChar
    mov ebx, eax
    movzx edi, dx                                       ;Virtual key code
    .break .if edi == VK_ESCAPE || (ebx == 0 && edi == 0)
    OCall xsi.WriteAt, dPosX, dPosY, $OfsCStr(" ")            ;Remove the star
    .if edi == VK_LEFT
      .if dPosX > FRAME_LEFT + 1
        dec dPosX
      .endif
    .elseif edi == VK_RIGHT
      .if dPosX < FRAME_RIGHT - 1
        inc dPosX
      .endif
    .elseif edi == VK_UP
      .if dPosY > FRAME_TOP + 1
        dec dPosY
      .endif
    .elseif edi == VK_DOWN
      .if dPosY < FRAME_BOTTOM - 1
        inc dPosY
      .endif
    .elseif edi == 'H'
      .if dHidden == FALSE
        OCall xsi.HideCursor
        mov dHidden, TRUE
      .else
        OCall xsi.ShowCursor
        mov dHidden, FALSE
      .endif
    .endif
  .endw
  OCall xsi.ShowCursor                                  ;Never leave the cursor hidden
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DemoHost
; Purpose:    Show what Init detected and the difference between Print and Write.
; Arguments:  None.
; Return:     Nothing.

Method Application.DemoHost, uses xbx xdi xsi
  local cBuffer[256]:CHR, dRow:DWORD, dMode:DWORD, csbi:CONSOLE_SCREEN_BUFFER_INFO
  local dW1:DWORD, dW2:DWORD, dW3:DWORD, dW4:DWORD

  SetObject xsi
  OCall xsi.Header, $OfsCStr("Host detection: what Init found out about the console")

  mov dRow, 2
  lea xbx, FlagTable
  xor edi, edi
  .while edi < FLAG_COUNT
    OCall xsi.WriteAt, 4, dRow, POINTER ptr [xbx + sizeof(POINTER)]
    OCall xsi.Write, $OfsCStr("  ")
    mov xax, POINTER ptr [xbx]
    .if ([xsi].dFlags & eax)
      OCall xsi.SetColor, [xsi].wAttrHilite
      OCall xsi.Write, $OfsCStr("yes")
      OCall xsi.SetColor, [xsi].wAttrText
    .else
      OCall xsi.Write, $OfsCStr("no")
    .endif
    add xbx, 2*sizeof(POINTER)
    inc dRow
    inc edi
  .endw

  invoke GetConsoleScreenBufferInfo, [xsi].hConsole, addr csbi
  movzx eax, csbi.dwSize.X
  mov dW1, eax
  movzx eax, csbi.dwSize.Y
  mov dW2, eax
  movzx eax, csbi.srWindow.Right
  movzx ecx, csbi.srWindow.Left
  sub eax, ecx
  inc eax
  mov dW3, eax
  movzx eax, csbi.srWindow.Bottom
  movzx ecx, csbi.srWindow.Top
  sub eax, ecx
  inc eax
  mov dW4, eax
  invoke wsprintf, addr cBuffer, $OfsCStr("Screen buffer %u x %u, window %u x %u characters"), \
                   dW1, dW2, dW3, dW4
  OCall xsi.WriteAt, 4, 11, addr cBuffer
  m2z dMode
  invoke GetConsoleMode, [xsi].hConsole, addr dMode
  invoke wsprintf, addr cBuffer, $OfsCStr("Output mode 0x%04X, input mode 0x%04X"), \
                   dMode, [xsi].dInputMode
  OCall xsi.WriteAt, 4, 12, addr cBuffer

  OCall xsi.WriteAt, 2, 14, $OfsCStr("Print follows a redirection of stdout, Write always reaches the console:")
  mov eax, [xsi].dTop
  add eax, 15
  mov dRow, eax
  OCall xsi.SetCursorPos, 4, dRow
  OCall xsi.Print, $OfsCStr("This line was written with Print.")
  OCall xsi.PrintLn, NULL
  OCall xsi.WriteAt, 4, 16, $OfsCStr("This line was written with Write.")
  .ifBitSet [xsi].dFlags, CAF_REDIRECTED
    OCall xsi.WriteAt, 2, 18, $OfsCStr("stdout is redirected, so the Print line went there.")
  .else
    OCall xsi.WriteAt, 2, 18, $OfsCStr("Redirect stdout to a file and the Print line goes there.")
  .endif
  OCall xsi.WaitForKey
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DemoKeyboard
; Purpose:    Show the values returned by GetInputChar and read a line with ReadConsole.
; Arguments:  None.
; Return:     Nothing.

Method Application.DemoKeyboard, uses xbx xdi xsi
  local cBuffer[256]:CHR, cState[96]:CHR, cName[64]:CHR, cChar[8]:CHR
  local dChar:DWORD, dState:DWORD, dVKey:DWORD, dScan:DWORD, dRow:DWORD, dRead:DWORD

  SetObject xsi
  OCall xsi.Header, $OfsCStr("Keyboard: GetInputChar returns the character, the key codes and the shift state")
  OCall xsi.WriteAt, 2, 2, $OfsCStr("Press any keys, also together with Shift, Ctrl or Alt. Esc ends the key test.")
  OCall xsi.SetColor, [xsi].wAttrHilite
  OCall xsi.WriteAt, 2, 4, $OfsCStr("Character  Virtual key  Scan code  Control key state")
  OCall xsi.SetColor, [xsi].wAttrText

  mov dRow, 5
  .while TRUE
    OCall xsi.GetInputChar
    mov dChar, eax
    mov dState, ecx
    movzx eax, dx
    mov dVKey, eax
    shr edx, 16
    mov dScan, edx
    .break .if dVKey == VK_ESCAPE || (dChar == 0 && dVKey == 0)

    ;Character, or a dash for keys without one
    .if dChar >= ' '
      invoke wsprintf, addr cChar, $OfsCStr("'%c'"), dChar
    .else
      invoke wsprintf, addr cChar, $OfsCStr(" -")
    .endif

    ;Control key state as text
    mov cState, 0
    mov ebx, dState
    .ifBitSet ebx, SHIFT_PRESSED
      invoke StrCat, addr cState, $OfsCStr("Shift ")
    .endif
    .ifBitSet ebx, LEFT_CTRL_PRESSED or RIGHT_CTRL_PRESSED
      invoke StrCat, addr cState, $OfsCStr("Ctrl ")
    .endif
    .ifBitSet ebx, LEFT_ALT_PRESSED or RIGHT_ALT_PRESSED
      invoke StrCat, addr cState, $OfsCStr("Alt ")
    .endif
    .ifBitSet ebx, CAPSLOCK_ON
      invoke StrCat, addr cState, $OfsCStr("CapsLock ")
    .endif
    .ifBitSet ebx, NUMLOCK_ON
      invoke StrCat, addr cState, $OfsCStr("NumLock ")
    .endif
    .ifBitSet ebx, SCROLLLOCK_ON
      invoke StrCat, addr cState, $OfsCStr("ScrollLock ")
    .endif
    .ifBitSet ebx, ENHANCED_KEY
      invoke StrCat, addr cState, $OfsCStr("Enhanced")
    .endif

    invoke wsprintf, addr cBuffer, $OfsCStr("  %-6s   0x%02X (%3u)   0x%02X       %-50s"), \
                     addr cChar, dVKey, dVKey, dScan, addr cState
    OCall xsi.WriteAt, 2, dRow, addr cBuffer
    inc dRow
    .if dRow > 16                                       ;Start again at the top of the list
      mov dRow, 5
    .endif
    OCall xsi.WriteAt, 2, dRow, $OfsCStr(" ")           ;Mark the next line ...
    OCall xsi.WriteChars, ' ', 76                       ;... by clearing it
  .endw

  ;Line input: ConsoleApp has no method for it, but hInput is a normal console input handle
  invoke FlushConsoleInputBuffer, [xsi].hInput          ;Drop the release of the Esc key
  OCall xsi.WriteAt, 2, 18, $OfsCStr("Line input with ReadConsole on hInput. Type your name and press Enter: ")
  OCall xsi.SetColor, [xsi].wAttrHilite
  m2z dRead
  invoke ReadConsole, [xsi].hInput, addr cName, lengthof(cName) - 1, addr dRead, NULL
  OCall xsi.SetColor, [xsi].wAttrText
  mov eax, dRead
  .while eax != 0                                       ;Remove CR and LF
    .break .if CHR ptr cName[xax*sizeof(CHR) - sizeof(CHR)] != 13 && \
               CHR ptr cName[xax*sizeof(CHR) - sizeof(CHR)] != 10
    dec eax
  .endw
  mov CHR ptr cName[xax*sizeof(CHR)], 0
  invoke FlushConsoleInputBuffer, [xsi].hInput          ;Drop what did not fit into cName
  .if cName != 0
    invoke wsprintf, addr cBuffer, $OfsCStr("Hello, %s", 21h), addr cName
    OCall xsi.WriteAt, 2, 20, addr cBuffer
  .endif
  OCall xsi.WaitForKey
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DemoProgress
; Purpose:    Show the spinner and the progress bar.
; Arguments:  None.
; Return:     Nothing.

PROGRESS_STEPS equ 40

Method Application.DemoProgress, uses xbx xdi xsi
  local cBuffer[32]:CHR, dRow:DWORD

  SetObject xsi
  OCall xsi.Header, $OfsCStr("Spinner and progress bar: StartSpinner, StopSpinner and SetProgressBar")
  OCall xsi.WriteAt, 2, 2, $OfsCStr("The spinner is drawn by a timer queue thread. Press any key to stop it: ")
  OCall xsi.SetColor, [xsi].wAttrHilite
  OCall xsi.StartSpinner
  OCall xsi.GetInputChar
  OCall xsi.StopSpinner
  OCall xsi.SetColor, [xsi].wAttrText

  OCall xsi.WriteAt, 2, 4, $OfsCStr("SetProgressBar draws the bar at a fixed position, here driven by a loop:")
  OCall xsi.HideCursor
  mov eax, [xsi].dTop
  add eax, 6
  mov dRow, eax
  xor ebx, ebx
  .while ebx <= PROGRESS_STEPS
    OCall xsi.SetColor, FOREGROUND_INTENSE_YELLOW or BACKGROUND_BLUE
    OCall xsi.SetProgressBar, 4, dRow, ebx, PROGRESS_STEPS
    OCall xsi.SetColor, [xsi].wAttrText
    mov eax, ebx
    mov ecx, 100
    mul ecx
    mov ecx, PROGRESS_STEPS
    div ecx
    invoke wsprintf, addr cBuffer, $OfsCStr(" %3u %%"), eax
    OCall xsi.Write, addr cBuffer
    invoke Sleep, 40
    inc ebx
  .endw

  OCall xsi.WriteAt, 2, 9, $OfsCStr("And driven by keys: + and arrow right go up, - and arrow left go down, Enter ends.")
  mov eax, [xsi].dTop
  add eax, 11
  mov dRow, eax
  mov ebx, 10
  .while TRUE
    OCall xsi.SetColor, FOREGROUND_INTENSE_WHITE or BACKGROUND_GREEN
    OCall xsi.SetProgressBar, 4, dRow, ebx, 20
    OCall xsi.SetColor, [xsi].wAttrText
    invoke wsprintf, addr cBuffer, $OfsCStr(" %2u of 20"), ebx
    OCall xsi.Write, addr cBuffer
    OCall xsi.GetInputChar
    movzx edi, dx
    .break .if edi == VK_RETURN || edi == VK_ESCAPE || (eax == 0 && edi == 0)
    .if (eax == '+' || edi == VK_RIGHT) && ebx < 20
      inc ebx
    .elseif (eax == '-' || edi == VK_LEFT) && ebx > 0
      dec ebx
    .endif
  .endw
  OCall xsi.ShowCursor
  OCall xsi.WaitForKey
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DemoVT
; Purpose:    Show some virtual terminal sequences (see the reference in ConsoleApp.inc).
; Arguments:  None.
; Return:     Nothing.

Method Application.DemoVT, uses xbx xdi xsi
  local cBuffer[64]:CHR, dMode:DWORD, dRed:DWORD, dGreen:DWORD, dBlue:DWORD, dRow:DWORD

  SetObject xsi
  OCall xsi.Header, $OfsCStr("Virtual terminal sequences: Write with ESC[...] codes")

  m2z dMode
  invoke GetConsoleMode, [xsi].hConsole, addr dMode
  .if eax != 0
    mov edx, dMode
    or edx, ENABLE_VIRTUAL_TERMINAL_PROCESSING
    invoke SetConsoleMode, [xsi].hConsole, edx
  .endif
  .if eax == 0
    OCall xsi.WriteAt, 2, 2, $OfsCStr("This console does not accept ENABLE_VIRTUAL_TERMINAL_PROCESSING.")
    OCall xsi.WriteAt, 2, 3, $OfsCStr("Virtual terminal sequences need Windows 10 or newer.")
    OCall xsi.WaitForKey
    ExitMethod
  .endif

  OCall xsi.WriteAt, 2, 2, $OfsCStr("Text attributes: ")
  OCall xsi.Write, $OfsCStr(27, "[1mbold", 27, "[22m  ", 27, "[4munderlined", 27, "[24m  ")
  OCall xsi.Write, $OfsCStr(27, "[7mreverse", 27, "[27m  ", 27, "[3mitalic", 27, "[23m  ")
  OCall xsi.Write, $OfsCStr(27, "[9mcrossed out", 27, "[29m  (italic and crossed out: Windows Terminal)")

  OCall xsi.WriteAt, 2, 4, $OfsCStr("24 bit colors, ESC[48;2;r;g;bm:")
  mov eax, [xsi].dTop
  add eax, 5
  mov dRow, eax
  OCall xsi.SetCursorPos, 4, dRow
  xor ebx, ebx
  .while ebx < 64                                       ;Red -> green -> blue
    mov eax, ebx
    shl eax, 3                                          ;0..504
    .if eax < 256
      mov ecx, 255
      sub ecx, eax
      mov dRed, ecx
      mov dGreen, eax
      mov dBlue, 0
    .else
      sub eax, 256
      mov dRed, 0
      mov ecx, 255
      sub ecx, eax
      mov dGreen, ecx
      mov dBlue, eax
    .endif
    invoke wsprintf, addr cBuffer, $OfsCStr(27, "[48;2;%u;%u;%um "), dRed, dGreen, dBlue
    OCall xsi.Write, addr cBuffer
    inc ebx
  .endw
  OCall xsi.Write, $OfsCStr(27, "[0m")

  OCall xsi.WriteAt, 2, 7, $OfsCStr("256 color palette, ESC[48;5;nm, colors 16 to 231:")
  mov ebx, 16
  mov dRow, 8
  .while dRow < 14
    OCall xsi.GotoXY, 4, dRow
    xor edi, edi
    .while edi < 36
      invoke wsprintf, addr cBuffer, $OfsCStr(27, "[48;5;%um  "), ebx
      OCall xsi.Write, addr cBuffer
      inc ebx
      inc edi
    .endw
    OCall xsi.Write, $OfsCStr(27, "[0m")
    inc dRow
  .endw

  OCall xsi.WriteAt, 2, 15, $OfsCStr("Cursor shape, ESC[n q: press 1 to 6 to try the shapes, Esc returns.")
  OCall xsi.WriteAt, 4, 16, $OfsCStr("1 blinking block  2 block  3 blinking underline  4 underline  5 blinking bar  6 bar")
  OCall xsi.WriteAt, 4, 18, $OfsCStr("Cursor: ")
  .while TRUE
    OCall xsi.GetInputChar
    movzx edi, dx
    .break .if edi == VK_ESCAPE || (eax == 0 && edi == 0)
    .if eax >= '1' && eax <= '6'
      sub eax, '0'
      invoke wsprintf, addr cBuffer, $OfsCStr(27, "[%u q"), eax
      OCall xsi.Write, addr cBuffer
    .endif
  .endw
  OCall xsi.Write, $OfsCStr(27, "[0 q")                 ;Back to the default shape

  invoke SetConsoleMode, [xsi].hConsole, dMode
  OCall xsi.SetColor, [xsi].wAttrText                   ;ESC[0m has set the default colors
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.DrawFrame
; Purpose:    Draw a frame with box drawing characters.
; Arguments:  Arg1: Left column.
;             Arg2: Top row.
;             Arg3: Right column.
;             Arg4: Bottom row.
; Return:     Nothing.

Method Application.DrawFrame, uses xbx xsi, dLeft:DWORD, dUpper:DWORD, dRight:DWORD, dLower:DWORD
  local dInner:DWORD

  SetObject xsi
  mov eax, dRight
  sub eax, dLeft
  dec eax
  mov dInner, eax

  OCall xsi.GotoXY, dLeft, dUpper
  OCall xsi.WriteChars, BOX_TL, 1
  OCall xsi.WriteChars, BOX_H, dInner
  OCall xsi.WriteChars, BOX_TR, 1
  mov ebx, dUpper
  inc ebx
  .while ebx < dLower
    OCall xsi.GotoXY, dLeft, ebx
    OCall xsi.WriteChars, BOX_V, 1
    OCall xsi.WriteChars, ' ', dInner
    OCall xsi.WriteChars, BOX_V, 1
    inc ebx
  .endw
  OCall xsi.GotoXY, dLeft, dLower
  OCall xsi.WriteChars, BOX_BL, 1
  OCall xsi.WriteChars, BOX_H, dInner
  OCall xsi.WriteChars, BOX_BR, 1
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.GotoXY
; Purpose:    Set the cursor to a position relative to the top of the screen.
; Arguments:  Arg1: Column.
;             Arg2: Row, 0 is the title bar.
; Return:     Nothing.

Method Application.GotoXY, uses xsi, dColumn:DWORD, dRow:DWORD
  SetObject xsi
  mov eax, dRow
  add eax, [xsi].dTop
  mov dRow, eax
  OCall xsi.SetCursorPos, dColumn, dRow
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Header
; Purpose:    Clear the screen and draw a title bar over the whole width.
; Arguments:  Arg1: -> Title.
; Return:     Nothing.

Method Application.Header, uses xsi, pTitle:PSTRING
  local csbi:CONSOLE_SCREEN_BUFFER_INFO, dWritten:DWORD, dCoord:DWORD

  SetObject xsi
  OCall xsi.SetColor, [xsi].wAttrText
  OCall xsi.ClearScreen
  OCall xsi.GetCursorPos                                ;Top left corner after clearing
  mov [xsi].dTop, ecx
  invoke GetConsoleScreenBufferInfo, [xsi].hConsole, addr csbi
  .if eax != 0
    movzx eax, csbi.srWindow.Right
    movzx ecx, csbi.srWindow.Left
    sub eax, ecx
    inc eax
    mov [xsi].dWidth, eax
  .endif
  mov eax, [xsi].dTop
  shl eax, 16                                           ;COORD {0, dTop}
  mov dCoord, eax
  invoke FillConsoleOutputAttribute, [xsi].hConsole, [xsi].wAttrTitle, [xsi].dWidth, dCoord, \
                                     addr dWritten
  OCall xsi.SetColor, [xsi].wAttrTitle
  OCall xsi.WriteAt, 2, 0, pTitle
  OCall xsi.SetColor, [xsi].wAttrText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.MenuItem
; Purpose:    Write one line of the menu.
; Arguments:  Arg1: Row.
;             Arg2: -> Text. The first character is the key and is highlighted.
; Return:     Nothing.

Method Application.MenuItem, uses xbx xsi, dRow:DWORD, pText:PSTRING
  local cKey[2]:CHR

  SetObject xsi
  mov xbx, pText
  mov ax, [xbx]
  mov cKey[0], ax
  mov cKey[sizeof(CHR)], 0
  OCall xsi.SetColor, [xsi].wAttrHilite
  OCall xsi.WriteAt, 4, dRow, addr cKey
  OCall xsi.SetColor, [xsi].wAttrText
  add xbx, sizeof(CHR)
  OCall xsi.Write, xbx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Report
; Purpose:    Print what Init detected. Used when there is no console input.
; Arguments:  None.
; Return:     Nothing.

Method Application.Report, uses xbx xdi xsi
  SetObject xsi
  OCall xsi.PrintLn, $OfsCStr(DEMO_CAPTION)
  OCall xsi.PrintLn, $OfsCStr("stdin is not a console, so the interactive demo can't run.")
  lea xbx, FlagTable
  xor edi, edi
  .while edi < FLAG_COUNT
    OCall xsi.Print, $OfsCStr("  ")
    OCall xsi.Print, POINTER ptr [xbx + sizeof(POINTER)]
    mov xax, POINTER ptr [xbx]
    .if ([xsi].dFlags & eax)
      OCall xsi.PrintLn, $OfsCStr("  yes")
    .else
      OCall xsi.PrintLn, $OfsCStr("  no")
    .endif
    add xbx, 2*sizeof(POINTER)
    inc edi
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.Run
; Purpose:    Show the menu and run the selected demonstrations.
; Arguments:  None.
; Return:     Nothing.

Method Application.Run, uses xbx xsi
  SetObject xsi

  ;Build the demo colors on the background the console had at start (e.g. PowerShell blue)
  .ifBitSet [xsi].dFlags, CAF_STATE_SAVED
    movzx eax, [xsi].wOrgAttributes
    mov [xsi].wAttrText, ax
    and eax, 0F0h                                       ;Keep the background
    or eax, FOREGROUND_INTENSE_YELLOW
    .if ax == [xsi].wAttrText                           ;Yellow background: use white instead
      xor eax, FOREGROUND_INTENSE_YELLOW xor FOREGROUND_INTENSE_WHITE
    .endif
    mov [xsi].wAttrHilite, ax
  .endif

  .ifBitClr [xsi].dFlags, CAF_INTERACTIVE
    OCall xsi.Report                                    ;Nobody could answer the menu
    ExitMethod
  .endif

  OCall xsi.GetCaption
  mov [xsi].pOrgCaption, xax
  OCall xsi.SetCaption, $OfsCStr(DEMO_CAPTION)

  .while TRUE
    OCall xsi.Header, $OfsCStr(DEMO_CAPTION)
    OCall xsi.WriteAt, 2, 2, $OfsCStr("Choose a demonstration:")
    OCall xsi.MenuItem,  4, $OfsCStr("1  Colors")
    OCall xsi.MenuItem,  5, $OfsCStr("2  Cursor position and visibility")
    OCall xsi.MenuItem,  6, $OfsCStr("3  Keyboard and line input")
    OCall xsi.MenuItem,  7, $OfsCStr("4  Spinner and progress bar")
    OCall xsi.MenuItem,  8, $OfsCStr("5  Caption and icon")
    OCall xsi.MenuItem,  9, $OfsCStr("6  Host detection, Print and Write")
    OCall xsi.MenuItem, 10, $OfsCStr("7  Virtual terminal sequences")
    OCall xsi.MenuItem, 12, $OfsCStr("X  Exit (or Esc)")
    OCall xsi.GotoXY, 2, 14

    .repeat                                             ;Ignore keys without a meaning here
      OCall xsi.GetInputChar
      movzx ecx, dx                                     ;Virtual key code
      .if ecx == VK_ESCAPE || eax == 'x' || eax == 'X' || (eax == 0 && ecx == 0)
        xor eax, eax                                    ;Exit, also when input has failed
        .break
      .endif
    .until eax >= '1' && eax <= '7'
    .break .if eax == 0
    .if eax == '1'
      OCall xsi.DemoColors
    .elseif eax == '2'
      OCall xsi.DemoCursor
    .elseif eax == '3'
      OCall xsi.DemoKeyboard
    .elseif eax == '4'
      OCall xsi.DemoProgress
    .elseif eax == '5'
      OCall xsi.DemoCaption
    .elseif eax == '6'
      OCall xsi.DemoHost
    .else
      OCall xsi.DemoVT
    .endif
  .endw

  ;Leave the console as it was found. Done restores the colors and the cursor.
  OCall xsi.SetCaption, [xsi].pOrgCaption
  invoke StrDispose, [xsi].pOrgCaption
  mov [xsi].pOrgCaption, NULL
  .if [xsi].dIconChanged != FALSE
    OCall xsi.SetIcon, NULL                             ;NULL restores the original icons
  .endif
  OCall xsi.SetColor, [xsi].wAttrText
  OCall xsi.ClearScreen
  OCall xsi.PrintLn, $OfsCStr("Bye.")
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.WaitForKey
; Purpose:    Wait for a key at the bottom of the screen.
; Arguments:  None.
; Return:     Nothing.

Method Application.WaitForKey, uses xsi
  SetObject xsi
  OCall xsi.WriteAt, 2, PROMPT_ROW, $OfsCStr("Press any key to return to the menu.")
  OCall xsi.GetInputChar
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.WriteAt
; Purpose:    Write a text at a position relative to the top of the screen.
; Arguments:  Arg1: Column.
;             Arg2: Row, 0 is the title bar.
;             Arg3: -> Text.
; Return:     Nothing.

Method Application.WriteAt, uses xsi, dColumn:DWORD, dRow:DWORD, pText:PSTRING
  SetObject xsi
  mov eax, dRow
  add eax, [xsi].dTop
  mov dRow, eax
  OCall xsi.SetCursorPos, dColumn, dRow
  OCall xsi.Write, pText
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     Application.WriteChars
; Purpose:    Write a character several times at the cursor position.
; Arguments:  Arg1: Character.
;             Arg2: Count.
; Return:     Nothing.

Method Application.WriteChars, uses xbx xdi xsi, dChar:DWORD, dCount:DWORD
  local cBuffer[65]:CHR

  SetObject xsi
  mov ebx, dCount
  .while ebx != 0
    mov edi, ebx                                        ;Up to 64 characters per call
    .if edi > 64
      mov edi, 64
    .endif
    sub ebx, edi
    mov eax, dChar
    xor ecx, ecx
    .while ecx < edi
      mov CHR ptr cBuffer[xcx*sizeof(CHR)], ax
      inc ecx
    .endw
    mov CHR ptr cBuffer[xcx*sizeof(CHR)], 0
    OCall xsi.Write, addr cBuffer
  .endw
MethodEnd


.code
start proc
  SysInit
  DbgClearAll

  OCall $ObjTmpl(Application)::Application.Init, NULL   ;Initialize application
  OCall $ObjTmpl(Application)::Application.Run          ;Execute application
  OCall $ObjTmpl(Application)::Application.Done         ;Finalize application

  SysDone

  invoke ExitProcess, 0
start endp

end
