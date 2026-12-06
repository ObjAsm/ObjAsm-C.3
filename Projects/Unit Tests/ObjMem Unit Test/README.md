# ObjMem library unit tests

Unit tests for the ObjMem library (`Code\ObjMem`), one ADE project per functional group.
The tests replace and extend `Projects\Experimental\ObjMemLibTestRunner` (left unchanged): all of its
tests were moved here, unchanged except that results are now counted.

## Layout

| Path | Content |
|---|---|
| `ObjMemTests.adewsp` | ADE workspace (open this file in ADE); refers to the solution below |
| `ObjMemTests.adesln` | ADE solution containing all 18 group projects (scripts "Build All" and "Run all" included) |
| `MakeAll.cmd` | Builds (and optionally runs) all projects |
| `Common\TestCommon.inc` | `CheckProc`, `TestAssert`, `TestPass` / `TestFail` / `TestSkip`, counters |
| `Common\TestRunner.inc` | Common entry point: runs the group, prints the summary, exit code = failed checks |
| `<Group>\ObjMemTest_<Group>.asm` | Project main file (OOP, debug build; default configuration 64 bit WIDE) |
| `Common\TestTarget.cmd`, `<Group>\BUILD_PRE.cmd` | Select the build configuration (called by `OA_BUILD.cmd`) |
| `<Group>\Test_<Group>.inc` | The tests of the group (`Test<Group>Functions` procedure) |
| `BigInt\Test_BigInt32.inc` | BigInt tests used in 32 bit (`q` procedures); `Test_BigInt.inc` is used in 64 bit |
| `<Group>\ObjMemTest_<Group>.adeprj`, `Make.cmd` | ADE project and build script |

Groups: Memory, String, Charset, BStr, MStr, NumConv, BigInt, MathStat, Encode, DateTime, GuidCom,
Error, File, System, GUI, OOP, Debug, Net.

## Build and run

Every project can be built in four configurations:

| Name | Target |
|---|---|
| `32A` / `32W` | 32 bit, ANSI / WIDE |
| `64A` / `64W` | 64 bit, ANSI / WIDE |

- Single project: run `Make.cmd` in the group folder (or build from ADE) for the default 64 bit WIDE
  build `ObjMemTest_<Group>.exe`. `Make.cmd 32A` (or 32W, 64A, 64W) builds that configuration as
  `ObjMemTest_<Group>_32A.exe`. The program runs the tests at once; output goes to the DebugCenter
  window (`DEBUG(WND)`).
- All projects: `MakeAll.cmd [LOG] [RUN] [NOBUILD] [NOPAUSE] [32A] [32W] [64A] [64W] [group names]`.
  Without configuration names all four are built, without group names all groups.
  `NOBUILD` runs the test programs built before without building them.
- In ADE: the solution scripts **Build All** (Build and run all, Run all, Build all, Assemble all,
  Compile all resources, Link all) and **Run all** (run without building). They use `MakeAll.cmd`
  with `LOG`; Assemble, Compile resources and Link use the default configuration (64 bit WIDE).
  See `ObjMemTestLib.lua`.
- Unattended: `MakeAll.cmd LOG RUN NOPAUSE` builds with `DEBUG(LOG)`, runs every test program and lists
  the result per group and configuration. The output is written to
  `<Group>\OBJMEMTEST_<GROUP>_<cfg>.dbg`, the build output to `<Group>\Make_<cfg>.log`.
  The exit code is the number of failed builds and test programs.
- The exit code of every test program is the number of failed checks (0 = all passed).

## Writing tests

```
  CheckProc <invoke StrLengthA, $OfsCStrA("Hello")>, <StrLengthA>   ; call + register check
  TestAssert <eax == 5>, <StrLengthA test 1>                        ; Pass / FAIL + counter
```

- `CheckProc` loads rbx, rsi, rdi, r12..r15 with -1 before the call and reports every
  non-volatile register that was not preserved. Do not keep values in these registers across it.
- Procedures that cannot be called safely get `TestSkip "<Proc>: skipped - <reason>"`.
- Tests must build in all four configurations: use neutral registers (xax...), `$OfsCStr` for neutral
  API calls and `$OfsCStrA`/`$OfsCStrW` for explicit A/W procedures. Use `if TARGET_BITNESS eq 32/64`
  for procedures that exist in one bitness only. QWORD values: `TestSaveQ`, `TestSetQ`, `TestDiffQ`,
  `TestAssertQ`, `TestAssertQV` in `TestCommon.inc`.
- WORD/WCHAR data in `.const`/`.data` must be preceded by `align 4` (byte strings from other
  sections can leave the location counter at an odd address).
- File tests only use folders below `%TEMP%` and delete them. GUI tests only use hidden windows and
  memory DCs. Net tests use a local HTTP server thread on 127.0.0.1, no internet access is needed.
- Never change the library to make a test pass; mark the test with `; LIBRARY BUG?:` or `; CRASH:`
  (call commented out and replaced by `TestFail`).

## Limitations

- Procedures that exist in only one bitness are tested there and skipped in the other one.
- Skipped for safety or because they are not callable on Windows: all `_UEFI` variants, SysShutdown,
  SysStandby, SetPrivilegeToken, DisableCPUSerialNumber, ActivatePrevInstance, RegisterFileType,
  SetShellAssociation, SetShellPerceivedType, PdfView, MsgBox, ErrorMessageBox, SetExceptionMessage,
  EHandler, StkGrdCallback, ComEventsAdvice/Unadvice, DbgOpenCon/Wnd/Log, DbgCloseDevice,
  DbgPostServer, WndFadeIn; resource based loaders (LoadPngFromResource, Create*FromCompressedFileInRes,
  success case of DecompressFileFromRes); SetMsgBoxThemes/SetMsgBoxFlash (pull in TextView objects).
- Every failing check is a suspected library bug documented at the test (`LIBRARY BUG?` / `CRASH`).
