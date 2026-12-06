; ==================================================================================================
; Title:      Test_System.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - System, process, CPU and runtime.
; Version:    See ObjMemTest.asm
; ==================================================================================================


;FindModuleByAddrA/W use GetFileTitle (comdlg32)
% includelib &LibPath&Windows\comdlg32.lib

ifndef QCF_COUNT
  % include &IncPath&ObjAsm\QueryCpu.inc
endif

;Application option storage used by GetOption / GetOptions
SYS_OPT_STORAGE struct
  bVerbose  BYTE      ?
  dBits     DWORD     ?
  cChar     WORD      ?
  dNumber   DWORD     ?
  pString   POINTER   ?
SYS_OPT_STORAGE ends

.const
CBStr Sys_SwVerbose, "/V"
CBStr Sys_SwBits,    "/B:"
CBStr Sys_SwChar,    "/C:"
CBStr Sys_SwNumber,  "/N:"
CBStr Sys_SwString,  "/S:"

align 8
Sys_OptTable \
  OPTION_ENTRY <offset Sys_SwVerbose, OPT_IS_BOOL,    SYS_OPT_STORAGE.bVerbose>
  OPTION_ENTRY <offset Sys_SwBits,    OPT_IS_BIT,     SYS_OPT_STORAGE.dBits>
  OPTION_ENTRY <offset Sys_SwChar,    OPT_IS_CHAR,    SYS_OPT_STORAGE.cChar>
  OPTION_ENTRY <offset Sys_SwNumber,  OPT_IS_DECIMAL, SYS_OPT_STORAGE.dNumber>
  OPTION_ENTRY <offset Sys_SwString,  OPT_IS_STRING,  SYS_OPT_STORAGE.pString>
  OPTION_ENTRY <NULL, 0, 0>

.code
TestSystemFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local cModA[MAX_PATH]:BYTE, cModW[MAX_PATH]:WORD
  local cNameA[64]:BYTE, cNameW[64]:WORD
  local hHandle:HANDLE, hWnd:HANDLE, hInst:HANDLE, xRet:XWORD
  local dRet:DWORD, dCount:DWORD, dTemp:DWORD
  local WCW:WNDCLASSEXW
  local StInfo:STARTUPINFOW, PrInfo:PROCESS_INFORMATION
  local hToken:HANDLE, dElevation:DWORD, dSize:DWORD
  local dMajor:DWORD, dMinor:DWORD, dBuild:DWORD, OsVer[300]:BYTE
  local SysInfo:SYSTEM_INFO, MaskTab[64]:DWORD
  local xProcAff1:XWORD, xSysAff1:XWORD, xProcAff2:XWORD, xSysAff2:XWORD
  local Storage:SYS_OPT_STORAGE, ArgList[4]:POINTER
  local dCpu0EAX:DWORD, dCpu1EAX:DWORD, dCpu1ECX:DWORD, dCpu1EDX:DWORD, bIntel:DWORD
  local CpuVer:QCSTRUCT_CPU_VERSION, CpuVal:CPU_VALUE

  DbgText "Test group: System, process, CPU and runtime"
  DbgLine

; ==================================================================================================
; GetSingletonHandleA / GetSingletonHandleW  (named mutex => first instance gets a handle)
; ==================================================================================================
  ;Unique name: prefix + PID + tick count
  invoke StrCopyA, addr cNameA, $OfsCStrA("ObjMemTest_Singleton_")
  invoke GetCurrentProcessId
  mov dTemp, eax
  invoke StrEndA, addr cNameA
  invoke dword2hexA, xax, dTemp
  invoke GetTickCount
  mov dTemp, eax
  invoke StrEndA, addr cNameA
  invoke dword2hexA, xax, dTemp

  CheckProc <invoke GetSingletonHandleA, addr cNameA>, <GetSingletonHandleA>
  mov hHandle, xax
  TestAssert <(hHandle !!= 0) && (hHandle !!= INVALID_HANDLE_VALUE)>, <GetSingletonHandleA test 1>
  ;Second attempt => another instance owns it
  CheckProc <invoke GetSingletonHandleA, addr cNameA>, <GetSingletonHandleA>
  TestAssert <xax == 0>, <GetSingletonHandleA test 2>
  invoke CloseHandle, hHandle
  ;After releasing, it can be acquired again
  CheckProc <invoke GetSingletonHandleA, addr cNameA>, <GetSingletonHandleA>
  mov hHandle, xax
  TestAssert <(hHandle !!= 0) && (hHandle !!= INVALID_HANDLE_VALUE)>, <GetSingletonHandleA test 3>
  invoke CloseHandle, hHandle

  ;WIDE: use the same name with a "W" suffix
  invoke StrCatA, addr cNameA, $OfsCStrA("W")
  invoke MultiByteToWideChar, CP_ACP, 0, addr cNameA, -1, addr cNameW, lengthof cNameW
  CheckProc <invoke GetSingletonHandleW, addr cNameW>, <GetSingletonHandleW>
  mov hHandle, xax
  TestAssert <(hHandle !!= 0) && (hHandle !!= INVALID_HANDLE_VALUE)>, <GetSingletonHandleW test 1>
  CheckProc <invoke GetSingletonHandleW, addr cNameW>, <GetSingletonHandleW>
  TestAssert <xax == 0>, <GetSingletonHandleW test 2>
  invoke CloseHandle, hHandle

  DbgLine

; ==================================================================================================
; GetPrevInstanceA / GetPrevInstanceW  (named semaphore + FindWindow of a class)
;   Note: on the first call the proc keeps the semaphore handle open by design (instance marker);
;         it is released when the process ends.
; ==================================================================================================
  ;Hidden helper window with a private class (never shown, destroyed afterwards)
  invoke GetModuleHandleW, NULL
  mov hInst, xax
  invoke MemZero, addr WCW, sizeof WCW
  mov WCW.cbSize, sizeof WCW
  invoke GetModuleHandleW, $OfsCStrW("user32.dll")
  invoke GetProcAddress, xax, $OfsCStrA("DefWindowProcW")
  mov WCW.lpfnWndProc, xax
  m2m WCW.hInstance, hInst, xax
  mov xax, $OfsCStrW("ObjMemTestPrevInstCls")
  mov WCW.lpszClassName, xax
  invoke RegisterClassExW, addr WCW
  invoke CreateWindowExW, 0, $OfsCStrW("ObjMemTestPrevInstCls"), $OfsCStrW("ObjMemTest"), 0, \
                          0, 0, 10, 10, NULL, NULL, hInst, NULL
  mov hWnd, xax

  invoke StrCopyA, addr cNameA, $OfsCStrA("ObjMemTest_PrevInst_")
  invoke StrEndA, addr cNameA
  invoke dword2hexA, xax, dTemp                         ;Tick count from above

  ;First instance => 0
  CheckProc <invoke GetPrevInstanceA, addr cNameA, $OfsCStrA("ObjMemTestNoSuchClass_7F3A")>, <GetPrevInstanceA>
  TestAssert <xax == 0>, <GetPrevInstanceA test 1>
  ;Second call, but no window of that class => 0
  CheckProc <invoke GetPrevInstanceA, addr cNameA, $OfsCStrA("ObjMemTestNoSuchClass_7F3A")>, <GetPrevInstanceA>
  TestAssert <xax == 0>, <GetPrevInstanceA test 2>
  ;Second call with an existing window => its HWND
  CheckProc <invoke GetPrevInstanceA, addr cNameA, $OfsCStrA("ObjMemTestPrevInstCls")>, <GetPrevInstanceA>
  TestAssert <(xax == hWnd) && (xax !!= 0)>, <GetPrevInstanceA test 3>

  invoke StrCatA, addr cNameA, $OfsCStrA("W")
  invoke MultiByteToWideChar, CP_ACP, 0, addr cNameA, -1, addr cNameW, lengthof cNameW
  CheckProc <invoke GetPrevInstanceW, addr cNameW, $OfsCStrW("ObjMemTestNoSuchClass_7F3A")>, <GetPrevInstanceW>
  TestAssert <xax == 0>, <GetPrevInstanceW test 1>
  CheckProc <invoke GetPrevInstanceW, addr cNameW, $OfsCStrW("ObjMemTestPrevInstCls")>, <GetPrevInstanceW>
  TestAssert <(xax == hWnd) && (xax !!= 0)>, <GetPrevInstanceW test 2>

  invoke DestroyWindow, hWnd
  invoke UnregisterClassW, $OfsCStrW("ObjMemTestPrevInstCls"), hInst

  DbgLine

; ==================================================================================================
; WaitForProcess  (wait for a process ID with timeout)
; ==================================================================================================
  ;Short-lived hidden child process: cmd.exe /c exit 0
  invoke MemZero, addr StInfo, sizeof StInfo
  mov StInfo.cb, sizeof StInfo
  invoke MemZero, addr PrInfo, sizeof PrInfo
  invoke StrCopyW, addr BufW, $OfsCStrW("cmd.exe /c exit 0")
  invoke CreateProcessW, NULL, addr BufW, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, \
                         addr StInfo, addr PrInfo
  .if eax != FALSE
    CheckProc <invoke WaitForProcess, PrInfo.dwProcessId, 30000>, <WaitForProcess>
    TestAssert <eax == WAIT_OBJECT_0>, <WaitForProcess test 1>
    invoke CloseHandle, PrInfo.hThread
    invoke CloseHandle, PrInfo.hProcess
  .else
    TestFail "WaitForProcess test 1: FAIL (CreateProcess failed)"
  .endif
  ;Own process never ends during the wait => timeout
  invoke GetCurrentProcessId
  mov dTemp, eax
  CheckProc <invoke WaitForProcess, dTemp, 10>, <WaitForProcess>
  TestAssert <eax == WAIT_TIMEOUT>, <WaitForProcess test 2>
  ;Invalid process ID => -1
  CheckProc <invoke WaitForProcess, 0, 10>, <WaitForProcess>
  TestAssert <eax == -1>, <WaitForProcess test 3>

  DbgLine

; ==================================================================================================
; IsProcessElevated / IsAdmin
; ==================================================================================================
  ;Reference: TokenElevation of the current process
  mov dElevation, 0
  invoke GetCurrentProcess
  mov xcx, xax
  invoke OpenProcessToken, xcx, TOKEN_QUERY, addr hToken
  .if eax != 0
    invoke GetTokenInformation, hToken, TokenElevation, addr dElevation, sizeof DWORD, addr dSize
    invoke CloseHandle, hToken
  .endif
  invoke GetCurrentProcess
  mov hHandle, xax
  CheckProc <invoke IsProcessElevated, hHandle>, <IsProcessElevated>
  mov dRet, eax
  mov eax, dElevation
  TestAssert <eax == dRet>, <IsProcessElevated test 1>
  TestAssert <dRet !< 2>, <IsProcessElevated test 2>
  ;Invalid handle => FALSE
  CheckProc <invoke IsProcessElevated, NULL>, <IsProcessElevated>
  TestAssert <eax == FALSE>, <IsProcessElevated test 3>

  ; Was CRASH (fixed in the library): IsAdmin (64\IsAdmin.asm) computes the SID address as
  ;        "mov rdx, Groups.Sid[rbx] / mov rax, 16 / mul esi / add rdx, rax". MUL overwrites edx
  ;        (zero-extended into rdx), so rdx = 16*i instead of -> TOKEN_GROUPS.Groups[i].Sid.
  ;        EqualSid is called with the pointer 0 => access violation (0xC0000005).
  ;        Even without MUL, the index would be added to the first SID pointer, not to the array.
  CheckProc <invoke IsAdmin>, <IsAdmin>
  mov xRet, xax
  TestAssert <xRet !< 2>, <IsAdmin test 1>
  ;An elevated process always has the Administrators group in its token
  .if dElevation != 0
    TestAssert <xRet == TRUE>, <IsAdmin test 2>
  .else
    TestPass "IsAdmin test 2: Pass (not elevated, no constraint)"
  .endif

  DbgLine

; ==================================================================================================
; GetWinVersion / IsWinNT
; ==================================================================================================
  mov dMajor, -1
  mov dMinor, -1
  mov dBuild, -1
  CheckProc <invoke GetWinVersion, addr dMajor, addr dMinor, addr dBuild>, <GetWinVersion>
  ;Reference: RtlGetVersion (OSVERSIONINFOW, not affected by manifest compatibility)
  invoke MemZero, addr OsVer, sizeof OsVer
  mov DWORD ptr [OsVer], 276                            ;sizeof(OSVERSIONINFOW)
  invoke GetModuleHandleW, $OfsCStrW("ntdll.dll")
  invoke GetProcAddress, xax, $OfsCStrA("RtlGetVersion")
  .if xax != NULL
    lea xcx, OsVer
    if TARGET_BITNESS eq 32
    push ecx                                            ;stdcall argument
    endif
    call xax
  .endif
  mov eax, DWORD ptr [OsVer + 4]
  TestAssert <eax == dMajor>, <GetWinVersion test 1>
  mov eax, DWORD ptr [OsVer + 8]
  TestAssert <eax == dMinor>, <GetWinVersion test 2>
  mov eax, dBuild
  and eax, 0FFFFh                                       ;Upper bits are flags (0F0000000h)
  TestAssert <eax == DWORD ptr [OsVer + 12]>, <GetWinVersion test 3>
  TestAssert <dMajor !>= 6>, <GetWinVersion test 4>
  ;All pointers NULL is allowed
  CheckProc <invoke GetWinVersion, NULL, NULL, NULL>, <GetWinVersion>
  TestPass "GetWinVersion test 5: Pass"

  CheckProc <invoke IsWinNT>, <IsWinNT>
  TestAssert <eax == TRUE>, <IsWinNT test 1>

  DbgLine

; ==================================================================================================
; GetLogProcCount  (number of logical CPUs, optional table of affinity masks)
; ==================================================================================================
  invoke GetSystemInfo, addr SysInfo
  invoke GetCurrentProcess
  mov hHandle, xax
  invoke GetProcessAffinityMask, hHandle, addr xProcAff1, addr xSysAff1
  invoke MemZero, addr MaskTab, sizeof MaskTab
  CheckProc <invoke GetLogProcCount, addr MaskTab>, <GetLogProcCount>
  mov dCount, eax
  mov eax, SysInfo.dwNumberOfProcessors
  ; Was LIBRARY BUG (fixed): 64\GetLogProcCount.asm declares dProcessAffinity/dSystemAffinity as DWORD, but
  ;               GetProcessAffinityMask writes DWORD_PTR (8 bytes) on x64. The extra bytes
  ;               overwrite the adjacent local hCurrentProcessHandle, so every
  ;               SetProcessAffinityMask call fails. Observed: 0 instead of 8, empty mask table.
  TestAssert <eax == dCount>, <GetLogProcCount test 1>
  TestAssert <(DWORD ptr [MaskTab] == 1) && (DWORD ptr [MaskTab + 4] !!= 0)>, <GetLogProcCount test 2>
  ;Process affinity restored
  invoke GetProcessAffinityMask, hHandle, addr xProcAff2, addr xSysAff2
  mov xax, xProcAff1
  TestAssert <xax == xProcAff2>, <GetLogProcCount test 3>
  ;Without table
  CheckProc <invoke GetLogProcCount, NULL>, <GetLogProcCount>
  TestAssert <eax == dCount>, <GetLogProcCount test 4>

  DbgLine

; ==================================================================================================
; FindModuleByAddrA / FindModuleByAddrW  (module file title containing an address)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): (32 bit) FindModuleByAddrA passes a WIDE literal to LoadLibraryA => always returns 0.
  ;Address inside the executable
  invoke GetModuleHandleW, NULL
  add xax, 1000h
  mov pTemp, xax
  CheckProc <invoke FindModuleByAddrA, pTemp, addr cModA>, <FindModuleByAddrA>
  mov dRet, eax
  invoke StrCICompA, addr cModA, $OfsCStrA("ObjMemTest"), 10
  TestAssert <eax == 0>, <FindModuleByAddrA test 1>
  invoke StrLengthA, addr cModA
  TestAssert <(eax == dRet) && (eax !> 0)>, <FindModuleByAddrA test 2>
  ;Address inside kernel32.dll
  invoke GetModuleHandleW, $OfsCStrW("kernel32.dll")
  add xax, 1000h
  mov pTemp, xax
  CheckProc <invoke FindModuleByAddrA, pTemp, addr cModA>, <FindModuleByAddrA>
  ; Was LIBRARY BUG (fixed): FindModuleByAddrA/W (64 bit) walk the HMODULE array with a stride of 4 bytes
  ;               ("add rsi, 4") and compute the count with "shr rdi, 2", although HMODULEs are
  ;               8 bytes wide. Only the first module (the exe) is evaluated correctly.
  invoke StrCICompA, addr cModA, $OfsCStrA("kernel32"), 8
  TestAssert <eax == 0>, <FindModuleByAddrA test 3>
  ;NULL address => no module
  CheckProc <invoke FindModuleByAddrA, NULL, addr cModA>, <FindModuleByAddrA>
  TestAssert <eax == 0>, <FindModuleByAddrA test 4>
  ;The base address belongs to the module. Was LIBRARY BUG (fixed): it was excluded
  invoke GetModuleHandleW, $OfsCStrW("kernel32.dll")
  mov pTemp, xax
  CheckProc <invoke FindModuleByAddrA, pTemp, addr cModA>, <FindModuleByAddrA>
  invoke StrCICompA, addr cModA, $OfsCStrA("kernel32"), 8
  TestAssert <eax == 0>, <FindModuleByAddrA test 5>

  invoke GetModuleHandleW, NULL
  add xax, 1000h
  mov pTemp, xax
  CheckProc <invoke FindModuleByAddrW, pTemp, addr cModW>, <FindModuleByAddrW>
  mov dRet, eax
  invoke StrCICompW, addr cModW, $OfsCStrW("ObjMemTest"), 10
  TestAssert <eax == 0>, <FindModuleByAddrW test 1>
  invoke StrLengthW, addr cModW
  TestAssert <(eax == dRet) && (eax !> 0)>, <FindModuleByAddrW test 2>
  invoke GetModuleHandleW, $OfsCStrW("kernel32.dll")
  add xax, 1000h
  mov pTemp, xax
  CheckProc <invoke FindModuleByAddrW, pTemp, addr cModW>, <FindModuleByAddrW>
  invoke StrCICompW, addr cModW, $OfsCStrW("kernel32"), 8
  TestAssert <eax == 0>, <FindModuleByAddrW test 3>
  ;The base address belongs to the module. Was LIBRARY BUG (fixed): it was excluded
  invoke GetModuleHandleW, $OfsCStrW("kernel32.dll")
  mov pTemp, xax
  CheckProc <invoke FindModuleByAddrW, pTemp, addr cModW>, <FindModuleByAddrW>
  invoke StrCICompW, addr cModW, $OfsCStrW("kernel32"), 8
  TestAssert <eax == 0>, <FindModuleByAddrW test 4>

  DbgLine

; ==================================================================================================
; ParseCmdLineArgs  (split a WIDE command line in place, returns PSTRINGW array + count)
; ==================================================================================================
  invoke StrCopyW, addr BufW, $OfsCStrW("  abc ", 34, "d e", 34, 9, "f", 13, 10)
  CheckProc <invoke ParseCmdLineArgs, addr BufW>, <ParseCmdLineArgs>
  mov pTemp, xax
  mov dCount, ecx
  TestAssert <dCount == 3>, <ParseCmdLineArgs test 1>
  .if pTemp != NULL
    mov xax, pTemp
    invoke StrCompW, POINTER ptr [xax], $OfsCStrW("abc")
    TestAssert <eax == 0>, <ParseCmdLineArgs test 2>
    mov xax, pTemp
    invoke StrCompW, POINTER ptr [xax + 1*sizeof(POINTER)], $OfsCStrW("d e")
    TestAssert <eax == 0>, <ParseCmdLineArgs test 3>
    mov xax, pTemp
    invoke StrCompW, POINTER ptr [xax + 2*sizeof(POINTER)], $OfsCStrW("f")
    TestAssert <eax == 0>, <ParseCmdLineArgs test 4>
    mov xax, pTemp
    TestAssert <POINTER ptr [xax + 3*sizeof(POINTER)] == NULL>, <ParseCmdLineArgs test 5>
    MemFree pTemp
  .else
    TestFail "ParseCmdLineArgs test 2: FAIL"
  .endif
  ;Single argument, even number of pushes
  invoke StrCopyW, addr BufW, $OfsCStrW("one two")
  CheckProc <invoke ParseCmdLineArgs, addr BufW>, <ParseCmdLineArgs>
  mov pTemp, xax
  mov dCount, ecx
  TestAssert <dCount == 2>, <ParseCmdLineArgs test 6>
  .if pTemp != NULL
    mov xax, pTemp
    invoke StrCompW, POINTER ptr [xax + 1*sizeof(POINTER)], $OfsCStrW("two")
    TestAssert <eax == 0>, <ParseCmdLineArgs test 7>
    MemFree pTemp
  .endif
  ;Only white space => 0 arguments
  invoke StrCopyW, addr BufW, $OfsCStrW(" ", 9, " ", 13, 10)
  CheckProc <invoke ParseCmdLineArgs, addr BufW>, <ParseCmdLineArgs>
  mov pTemp, xax
  mov dCount, ecx
  TestAssert <dCount == 0>, <ParseCmdLineArgs test 8>
  .if pTemp != NULL
    MemFree pTemp
  .endif

  DbgLine

; ==================================================================================================
; GetOption / GetOptions  (option table driven parsing of WIDE arguments)
; ==================================================================================================
  invoke MemZero, addr Storage, sizeof Storage
  ;Bool
  CheckProc <invoke GetOption, offset Sys_OptTable, addr Storage, $OfsCStrW("/V")>, <GetOption>
  TestAssert <(eax == TRUE) && (Storage.bVerbose == TRUE)>, <GetOption test 1>
  ;Bool with trailing chars => no match
  CheckProc <invoke GetOption, offset Sys_OptTable, addr Storage, $OfsCStrW("/VX")>, <GetOption>
  TestAssert <eax == FALSE>, <GetOption test 2>
  ;Bit
  CheckProc <invoke GetOption, offset Sys_OptTable, addr Storage, $OfsCStrW("/B:3")>, <GetOption>
  TestAssert <(eax == TRUE) && (Storage.dBits == 8)>, <GetOption test 3>
  CheckProc <invoke GetOption, offset Sys_OptTable, addr Storage, $OfsCStrW("/B:0")>, <GetOption>
  TestAssert <(eax == TRUE) && (Storage.dBits == 9)>, <GetOption test 4>
  CheckProc <invoke GetOption, offset Sys_OptTable, addr Storage, $OfsCStrW("/B:12")>, <GetOption>
  TestAssert <eax == FALSE>, <GetOption test 5>
  ;Char
  CheckProc <invoke GetOption, offset Sys_OptTable, addr Storage, $OfsCStrW("/C:x")>, <GetOption>
  TestAssert <(eax == TRUE) && (Storage.cChar == "x")>, <GetOption test 6>
  ;Decimal
  CheckProc <invoke GetOption, offset Sys_OptTable, addr Storage, $OfsCStrW("/N:1234")>, <GetOption>
  TestAssert <(eax == TRUE) && (Storage.dNumber == 1234)>, <GetOption test 7>
  ;String (quotes removed, argument must be writable)
  invoke StrCopyW, addr BufW, $OfsCStrW("/S:", 34, "a b", 34)
  CheckProc <invoke GetOption, offset Sys_OptTable, addr Storage, addr BufW>, <GetOption>
  TestAssert <eax == TRUE>, <GetOption test 8>
  .if Storage.pString != NULL
    invoke StrCompW, Storage.pString, $OfsCStrW("a b")
    TestAssert <eax == 0>, <GetOption test 9>
    invoke StrDisposeW, Storage.pString
    mov Storage.pString, NULL
  .else
    TestFail "GetOption test 9: FAIL"
  .endif
  ;Unknown switch
  CheckProc <invoke GetOption, offset Sys_OptTable, addr Storage, $OfsCStrW("/Q")>, <GetOption>
  TestAssert <eax == FALSE>, <GetOption test 10>

  ;GetOptions: all valid
  invoke MemZero, addr Storage, sizeof Storage
  mov xax, $OfsCStrW("/V")
  mov ArgList[0*sizeof(POINTER)], xax
  mov xax, $OfsCStrW("/N:7")
  mov ArgList[1*sizeof(POINTER)], xax
  mov xax, $OfsCStrW("/B:1")
  mov ArgList[2*sizeof(POINTER)], xax
  mov ArgList[3*sizeof(POINTER)], NULL
  CheckProc <invoke GetOptions, offset Sys_OptTable, addr Storage, addr ArgList>, <GetOptions>
  TestAssert <eax == TRUE>, <GetOptions test 1>
  TestAssert <(Storage.bVerbose == TRUE) && (Storage.dNumber == 7) && (Storage.dBits == 2)>, <GetOptions test 2>
  ;GetOptions: second argument invalid => FALSE, ecx = 1, rdx -> argument
  mov xax, $OfsCStrW("/Q")
  mov ArgList[1*sizeof(POINTER)], xax
  CheckProc <invoke GetOptions, offset Sys_OptTable, addr Storage, addr ArgList>, <GetOptions>
  mov dRet, eax
  mov dCount, ecx
  mov pTemp, xdx
  TestAssert <(dRet == FALSE) && (dCount == 1)>, <GetOptions test 3>
  mov xax, ArgList[1*sizeof(POINTER)]
  TestAssert <xax == pTemp>, <GetOptions test 4>
  ;Empty list
  mov ArgList[0*sizeof(POINTER)], NULL
  CheckProc <invoke GetOptions, offset Sys_OptTable, addr Storage, addr ArgList>, <GetOptions>
  TestAssert <eax == TRUE>, <GetOptions test 5>

  DbgLine

; ==================================================================================================
; CPU identification: own CPUID reference values
; ==================================================================================================
  xor eax, eax
  xor ecx, ecx
  cpuid
  mov dCpu0EAX, eax
  mov DWORD ptr [BufA2 + 0], ebx                        ;Vendor string reference
  mov DWORD ptr [BufA2 + 4], edx
  mov DWORD ptr [BufA2 + 8], ecx
  mov BYTE ptr [BufA2 + 12], 0
  mov bIntel, FALSE
  .if (ebx == "uneG") && (edx == "Ieni") && (ecx == "letn")
    mov bIntel, TRUE
  .endif
  mov eax, 1
  xor ecx, ecx
  cpuid
  mov dCpu1EAX, eax
  mov dCpu1ECX, ecx
  mov dCpu1EDX, edx

; ==================================================================================================
; QueryCpuidSupported
; ==================================================================================================
  CheckProc <invoke QueryCpuidSupported>, <QueryCpuidSupported>
  TestAssert <eax == TRUE>, <QueryCpuidSupported test 1>

  DbgLine

; ==================================================================================================
; QueryCpuFeature  (table driven feature test)
; ==================================================================================================
  CheckProc <invoke QueryCpuFeature, QCF_SSE2>, <QueryCpuFeature>
  mov dRet, eax
  mov eax, dCpu1EDX
  shr eax, 26
  and eax, 1
  TestAssert <eax == dRet>, <QueryCpuFeature test 1>
  CheckProc <invoke QueryCpuFeature, QCF_FPU>, <QueryCpuFeature>
  mov dRet, eax
  mov eax, dCpu1EDX
  and eax, 1
  TestAssert <eax == dRet>, <QueryCpuFeature test 2>
  CheckProc <invoke QueryCpuFeature, QCF_SSE3>, <QueryCpuFeature>
  mov dRet, eax
  mov eax, dCpu1ECX
  and eax, 1
  TestAssert <eax == dRet>, <QueryCpuFeature test 3>
  CheckProc <invoke QueryCpuFeature, QCF_HYPERVISOR>, <QueryCpuFeature>
  mov dRet, eax
  mov eax, dCpu1ECX
  shr eax, 31
  TestAssert <eax == dRet>, <QueryCpuFeature test 4>
  ;Out of range index
  CheckProc <invoke QueryCpuFeature, QCF_COUNT>, <QueryCpuFeature>
  TestAssert <eax == FALSE>, <QueryCpuFeature test 5>
  CheckProc <invoke QueryCpuFeature, 0FFFFh>, <QueryCpuFeature>
  TestAssert <eax == FALSE>, <QueryCpuFeature test 6>

  DbgLine

; ==================================================================================================
; IsHardwareFeaturePresent  (CPUID(1) EDX bits 0..31, ECX bits as 32..63)
; ==================================================================================================
  CheckProc <invoke IsHardwareFeaturePresent, 26>, <IsHardwareFeaturePresent>   ;SSE2
  mov dRet, eax
  mov eax, dCpu1EDX
  shr eax, 26
  and eax, 1
  TestAssert <eax == dRet>, <IsHardwareFeaturePresent test 1>
  CheckProc <invoke IsHardwareFeaturePresent, 23>, <IsHardwareFeaturePresent>   ;MMX
  mov dRet, eax
  mov eax, dCpu1EDX
  shr eax, 23
  and eax, 1
  TestAssert <eax == dRet>, <IsHardwareFeaturePresent test 2>
  CheckProc <invoke IsHardwareFeaturePresent, 32>, <IsHardwareFeaturePresent>   ;SSE3 (ECX bit 0)
  mov dRet, eax
  mov eax, dCpu1ECX
  and eax, 1
  TestAssert <eax == dRet>, <IsHardwareFeaturePresent test 3>
  CheckProc <invoke IsHardwareFeaturePresent, 32 + 28>, <IsHardwareFeaturePresent>  ;AVX (ECX bit 28)
  mov dRet, eax
  mov eax, dCpu1ECX
  shr eax, 28
  and eax, 1
  TestAssert <eax == dRet>, <IsHardwareFeaturePresent test 4>
  .if bIntel != FALSE
    ;Intel reserved EDX bit 10 => always FALSE
    CheckProc <invoke IsHardwareFeaturePresent, 10>, <IsHardwareFeaturePresent>
    TestAssert <eax == FALSE>, <IsHardwareFeaturePresent test 5>
  .endif

  DbgLine

; ==================================================================================================
; QueryCpuStruct  (CPUID fields into a typed structure)
; ==================================================================================================
  invoke MemFillB, addr CpuVer, sizeof CpuVer, 0FFh
  CheckProc <invoke QueryCpuStruct, QCS_CPU_VERSION, addr CpuVer>, <QueryCpuStruct>
  TestAssert <eax == 5>, <QueryCpuStruct test 1>
  mov eax, dCpu1EAX
  and eax, 0Fh
  TestAssert <eax == CpuVer.dStepping>, <QueryCpuStruct test 2>
  mov eax, dCpu1EAX
  shr eax, 4
  and eax, 0Fh
  TestAssert <eax == CpuVer.dModel>, <QueryCpuStruct test 3>
  mov eax, dCpu1EAX
  shr eax, 8
  and eax, 0Fh
  TestAssert <eax == CpuVer.dFamily>, <QueryCpuStruct test 4>
  mov eax, dCpu1EAX
  shr eax, 16
  and eax, 0Fh
  TestAssert <eax == CpuVer.dExtModel>, <QueryCpuStruct test 5>
  mov eax, dCpu1EAX
  shr eax, 20
  and eax, 0FFh
  TestAssert <eax == CpuVer.dExtFamily>, <QueryCpuStruct test 6>
  ;Out of range index
  CheckProc <invoke QueryCpuStruct, QCS_COUNT, addr CpuVer>, <QueryCpuStruct>
  TestAssert <eax == 0>, <QueryCpuStruct test 7>
  .if bIntel != FALSE
    ;AMD only structure on an Intel CPU => vendor mismatch
    CheckProc <invoke QueryCpuStruct, QCS_AMD_VERSION, addr BufA>, <QueryCpuStruct>
    TestAssert <eax == 0>, <QueryCpuStruct test 8>
  .endif

  DbgLine

; ==================================================================================================
; QueryCpuValue  (single CPUID field)
; ==================================================================================================
  invoke MemZero, addr CpuVal, sizeof CpuVal
  CheckProc <invoke QueryCpuValue, QCV_MAX_BASIC_LEAF, addr CpuVal>, <QueryCpuValue>
  TestAssert <eax == 1>, <QueryCpuValue test 1>
  mov eax, dCpu0EAX
  TestAssert <eax == CpuVal.dVals[0]>, <QueryCpuValue test 2>
  CheckProc <invoke QueryCpuValue, QCV_FAMILY, addr CpuVal>, <QueryCpuValue>
  TestAssert <eax == 1>, <QueryCpuValue test 3>
  mov eax, dCpu1EAX
  shr eax, 8
  and eax, 0Fh
  TestAssert <eax == CpuVal.dVals[0]>, <QueryCpuValue test 4>
  CheckProc <invoke QueryCpuValue, QCV_STEPPING, addr CpuVal>, <QueryCpuValue>
  mov eax, dCpu1EAX
  and eax, 0Fh
  TestAssert <eax == CpuVal.dVals[0]>, <QueryCpuValue test 5>
  ;Out of range index
  CheckProc <invoke QueryCpuValue, QCV_COUNT, addr CpuVal>, <QueryCpuValue>
  TestAssert <eax == 0>, <QueryCpuValue test 6>
  .if bIntel != FALSE
    CheckProc <invoke QueryCpuValue, QCV_AMD_CORE_COUNT, addr CpuVal>, <QueryCpuValue>
    TestAssert <eax == 0>, <QueryCpuValue test 7>
  .endif

  DbgLine

; ==================================================================================================
; QueryCpuVendorStrA / QueryCpuVendorStrW  (CPUID(0) vendor ID)
; ==================================================================================================
  ;BufA2 = ANSI reference, BufW2 = WIDE reference
  xor ecx, ecx
  .while ecx <= 12
    movzx eax, BYTE ptr [BufA2 + xcx]
    mov WORD ptr [BufW2 + 2*xcx], ax
    inc ecx
  .endw
  invoke MemFillB, addr BufA, BUF_CHARS, "#"
  CheckProc <invoke QueryCpuVendorStrA, addr BufA>, <QueryCpuVendorStrA>
  TestAssert <eax == TRUE>, <QueryCpuVendorStrA test 1>
  invoke StrCompA, addr BufA, addr BufA2
  TestAssert <eax == 0>, <QueryCpuVendorStrA test 2>
  invoke MemFillB, addr BufW, 2*BUF_CHARS, "#"
  CheckProc <invoke QueryCpuVendorStrW, addr BufW>, <QueryCpuVendorStrW>
  TestAssert <eax == TRUE>, <QueryCpuVendorStrW test 1>
  invoke StrCompW, addr BufW, addr BufW2
  TestAssert <eax == 0>, <QueryCpuVendorStrW test 2>

  DbgLine

; ==================================================================================================
; QueryCpuBrandStrA / QueryCpuBrandStrW  (CPUID(80000002h..80000004h))
; ==================================================================================================
  mov eax, 80000000h
  xor ecx, ecx
  cpuid
  .if eax >= 80000004h
    mov eax, 80000002h
    cpuid
    mov DWORD ptr [BufA2 + 00h], eax
    mov DWORD ptr [BufA2 + 04h], ebx
    mov DWORD ptr [BufA2 + 08h], ecx
    mov DWORD ptr [BufA2 + 0Ch], edx
    mov eax, 80000003h
    cpuid
    mov DWORD ptr [BufA2 + 10h], eax
    mov DWORD ptr [BufA2 + 14h], ebx
    mov DWORD ptr [BufA2 + 18h], ecx
    mov DWORD ptr [BufA2 + 1Ch], edx
    mov eax, 80000004h
    cpuid
    mov DWORD ptr [BufA2 + 20h], eax
    mov DWORD ptr [BufA2 + 24h], ebx
    mov DWORD ptr [BufA2 + 28h], ecx
    mov DWORD ptr [BufA2 + 2Ch], edx
    mov BYTE ptr [BufA2 + 30h], 0
    mov dRet, TRUE
  .else
    mov BYTE ptr [BufA2], 0
    mov dRet, FALSE
  .endif
  xor ecx, ecx
  .while ecx <= 48
    movzx eax, BYTE ptr [BufA2 + xcx]
    mov WORD ptr [BufW2 + 2*xcx], ax
    inc ecx
  .endw
  CheckProc <invoke QueryCpuBrandStrA, addr BufA>, <QueryCpuBrandStrA>
  TestAssert <eax == dRet>, <QueryCpuBrandStrA test 1>
  invoke StrCompA, addr BufA, addr BufA2
  TestAssert <eax == 0>, <QueryCpuBrandStrA test 2>
  CheckProc <invoke QueryCpuBrandStrW, addr BufW>, <QueryCpuBrandStrW>
  TestAssert <eax == dRet>, <QueryCpuBrandStrW test 1>
  invoke StrCompW, addr BufW, addr BufW2
  TestAssert <eax == 0>, <QueryCpuBrandStrW test 2>

  DbgLine

; ==================================================================================================
; QueryCpuHypervisorVendorStrA / QueryCpuHypervisorVendorStrW  (CPUID(40000000h) if present)
; ==================================================================================================
  mov eax, dCpu1ECX
  shr eax, 31
  mov dRet, eax                                         ;Hypervisor present?
  .if eax != 0
    mov eax, 40000000h
    xor ecx, ecx
    cpuid
    mov DWORD ptr [BufA2 + 0], ebx
    mov DWORD ptr [BufA2 + 4], ecx
    mov DWORD ptr [BufA2 + 8], edx
    mov BYTE ptr [BufA2 + 12], 0
  .else
    mov BYTE ptr [BufA2], 0
  .endif
  xor ecx, ecx
  .while ecx <= 12
    movzx eax, BYTE ptr [BufA2 + xcx]
    mov WORD ptr [BufW2 + 2*xcx], ax
    inc ecx
  .endw
  invoke MemFillB, addr BufA, BUF_CHARS, "#"
  CheckProc <invoke QueryCpuHypervisorVendorStrA, addr BufA>, <QueryCpuHypervisorVendorStrA>
  TestAssert <eax == dRet>, <QueryCpuHypervisorVendorStrA test 1>
  invoke StrCompA, addr BufA, addr BufA2
  TestAssert <eax == 0>, <QueryCpuHypervisorVendorStrA test 2>
  invoke MemFillB, addr BufW, 2*BUF_CHARS, "#"
  CheckProc <invoke QueryCpuHypervisorVendorStrW, addr BufW>, <QueryCpuHypervisorVendorStrW>
  TestAssert <eax == dRet>, <QueryCpuHypervisorVendorStrW test 1>
  invoke StrCompW, addr BufW, addr BufW2
  TestAssert <eax == 0>, <QueryCpuHypervisorVendorStrW test 2>

  DbgLine

; ==================================================================================================
; _chkstk / _alloca_probe_8 / _alloca_probe_16  (64 bit: empty stubs, 32 bit: stack allocation)
; ==================================================================================================
  if TARGET_BITNESS eq 64
  mov eax, 100h
  CheckProc <call _chkstk>, <_chkstk>
  TestAssert <eax == 100h>, <_chkstk test 1>
  mov eax, 40h
  CheckProc <call _alloca_probe_8>, <_alloca_probe_8>
  TestAssert <eax == 40h>, <_alloca_probe_8 test 1>
  mov eax, 40h
  CheckProc <call _alloca_probe_16>, <_alloca_probe_16>
  TestAssert <eax == 40h>, <_alloca_probe_16 test 1>
  else
  ; 32 bit: the procs lower esp by eax bytes; the _alloca_probe_x procs also align esp down
  mov xSafeRSP, esp
  mov eax, 100h
  call _chkstk
  mov ecx, esp
  mov esp, xSafeRSP                                     ;Release the allocated stack space
  mov edx, esp
  sub edx, 100h
  TestAssert <ecx == edx>, <_chkstk test 1>
  mov xSafeRSP, esp
  mov eax, 41h
  call _alloca_probe_8
  mov ecx, esp
  mov esp, xSafeRSP                                     ;Release the allocated stack space
  mov edx, esp
  sub edx, 41h
  and edx, -8
  TestAssert <ecx == edx>, <_alloca_probe_8 test 1>
  mov xSafeRSP, esp
  mov eax, 41h
  call _alloca_probe_16
  mov ecx, esp
  mov esp, xSafeRSP                                     ;Release the allocated stack space
  mov edx, esp
  sub edx, 41h
  and edx, -16
  TestAssert <ecx == edx>, <_alloca_probe_16 test 1>
  endif

  DbgLine

; ==================================================================================================
; Procedures not called (they change the system or need user interaction)
; ==================================================================================================
  ; skipped: SysShutdown shuts down / restarts the system.
  TestSkip "SysShutdown: skipped - shuts down the system"
  ; skipped: SysStandby puts the system into standby.
  TestSkip "SysStandby: skipped - suspends the system"
  ; skipped: SetPrivilegeTokenA/W change the process token privileges.
  TestSkip "SetPrivilegeTokenA: skipped - changes token privileges"
  TestSkip "SetPrivilegeTokenW: skipped - changes token privileges"
  ; skipped: DisableCPUSerialNumber writes an MSR (privileged instruction).
  TestSkip "DisableCPUSerialNumber: skipped - privileged CPU operation"
  ; skipped: ActivatePrevInstanceA/W bring another application window to the foreground.
  TestSkip "ActivatePrevInstanceA: skipped - activates foreign windows"
  TestSkip "ActivatePrevInstanceW: skipped - activates foreign windows"

  DbgLine

  ret
TestSystemFunctions endp
