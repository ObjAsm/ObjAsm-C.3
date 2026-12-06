# ADE unit tests

Unit tests for ADE (`Projects\X\AsmDevEnv`) code that can run without the ADE GUI. One ADE project
per functional group; the infrastructure of the ObjMem tests is reused
(`..\ObjMem Unit Test\Common\TestCommon.inc`, `TestRunner.inc`). The overall plan (unit, scripted and UI
tests) is in `TestPlan.md`.

## Layout

| Path | Content |
|---|---|
| `RunAllTests.cmd` | Builds and runs all groups (or the ones named), sums the failures |
| `Common\ExtractAdeCode.ps1` | Copies the ADE code listed in a group's `Blocks.psd1` unchanged into its `ADE_Extract.inc` |
| `Common\AdeStandIns.inc` | Minimal stand-ins of the ADE objects (only the members the extracted code uses) |
| `<Group>\ADETest_<Group>.asm` | Project main file (64 bit, WIDE, OOP, debug build) |
| `<Group>\Test_<Group>.inc` | The tests of the group |
| `<Group>\Blocks.psd1` | ADE declarations and procedures under test |
| `<Group>\BUILD_PRE.cmd` | Runs `ExtractAdeCode.ps1`; called by `OA_BUILD.cmd` before every build |
| `<Group>\ADE_Extract.inc` | GENERATED - do not edit |
| `<Group>\ADETest_<Group>.adeprj`, `Make.cmd` | ADE project and build script |

## Build and run

- All groups: `RunAllTests.cmd` (options `LOG`, `BUILDONLY`, `NOPAUSE`, group names). Its exit
  code is the number of failed builds plus the number of groups with failed checks.
- One group: `Make.cmd` in the group folder (or "Build all" in ADE). The tests run at once; output
  goes to the DebugCenter window (`DEBUG(WND)`).
- Set `ADE_TEST_LOG=1` before building to write the output to `ADETEST_<GROUP>.dbg` instead
  (`RunAllTests.cmd LOG` does this).
- The exit code of a test program is the number of failed checks (0 = all passed).

## Extracting the ADE code

The ADE sources are not copied by hand and not changed: before each build, `BUILD_PRE.cmd` calls
`..\Common\ExtractAdeCode.ps1 -BlockFile Blocks.psd1`, so the test always runs the current ADE
code. A block is one of:

```powershell
@{ File = 'ADE_Helper.inc'; Proc   = 'StrCCPos' }                       # Name proc .. Name endp
@{ File = 'ADE_Editor.inc'; Method = 'Editor.SelectAll' }               # Method .. MethodEnd
@{ File = 'ADE_Main.inc';   First  = '^LINEMARK_MAX\s'; Last = '^PLINEMARK\s+typedef' }
@{ Text = '.code' }                                                     # Own line(s)
```

`File` is a plain file name of the ADE folder (never a `.orig` or `.bak_*` copy). The build fails
if a block is not found, e.g. after a procedure was renamed in ADE.

## Adding a group

1. Copy `LineMarks` to `<Group>`, rename `ADETest_LineMarks.*` and `Test_LineMarks.inc`, delete
   `ADE_Extract.inc` and the build output.
2. In `ADETest_<Group>.asm`: set `TEST_GROUP_PROC` and the include of `Test_<Group>.inc`.
3. List the code under test in `Blocks.psd1`.
4. If the extracted code uses object members, add them to `Common\AdeStandIns.inc` (names as in
   `ADE_Main.inc`). Procedures that call into the application (`AppMsgBox*`,
   `$ObjTmpl(Application)`) get a small stub in the group, not a change in ADE.
5. `RunAllTests.cmd` finds the new group by its `ADETest_<Group>.asm`.

## Groups

### TextColumns

Tab columns, number checks and string searches (`ADE_Helper.inc`): `TextColCount`,
`TextIndex2Col`, `TextCol2Index` (incl. index => column => index round trips), `IsBinNumber`,
`IsDecNumber`, `IsHexNumber`, `IsOctNumber`, `StrCCIPos`, `StrRCCPos`, `StrRCCIPos`.

- The char table of `ADE_EditorLine.inc` (`CHR_xxx`, `CharTable`) and the `GetCharType` macro are
  extracted too; the table switches to `.const`, so a `Text = '.code'` entry follows it.
- The "Sign handling" checks describe the expected behaviour of a heading `+`/`-` and fail with
  the current ADE code (see the notes in `Test_TextColumns.inc`).

### LineMarks

Output pane line marks (`[OUT Line Marks]` of `ADE.ini`): `StrCCPos`, `GetColorFromString`,
`ChangeColorEntry`, `LineMarkParse`, `LineMarkAtEnd`, `LineMarkFind`, `LineMarksFree`.

- `LineMarksLoad` is not extracted (it needs `IniReadMStr`, `WriteF` and a DC). The test reads the
  same section key by key (`LM0`, `LM1`, ... until the first missing key) and calls the original
  `LineMarkParse` for every value.
- The output line checks use the real `%OBJASM_PATH%\Projects\X\AsmDevEnv\ADE.ini`, so they test
  the configuration as well: build lines like `Building ObjMemTest_Error project ...` must not be
  marked, tool messages like `File(12) : error A2008`, `: Warning A4305`, `LINK : fatal error`,
  `**** ERROR` must be marked with the first matching entry.
