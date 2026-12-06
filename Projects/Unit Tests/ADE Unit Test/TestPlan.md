# ADE test plan

Plan for testing the complete ADE functionality (`Projects\X\AsmDevEnv`). No code was changed to
write it. Status: draft, December 2026.

## 1. Starting point

What the survey of the sources showed, and what the plan builds on:

| Fact | Consequence for testing |
|---|---|
| ~50 source files, ~66,000 lines, ~1,200 procedures and methods. | Full coverage of every procedure is not realistic. The plan covers every *feature* at least once and puts unit tests on the logic that can fail silently. |
| A unit test exists: `Experimental\ADE\LineMarks` (extracts code unchanged with `ExtractAdeCode.ps1`, reuses `ObjMem\Common\TestCommon.inc` / `TestRunner.inc`, exit code = failed checks). | The pattern works. It becomes the template for all layer 1 groups. |
| Many helpers are pure: they call only ObjMem string procedures or the Win32 API (e.g. `TextCol2Index`, `AdePathRelative`, `GotoParseNum`, `KeyFromText`, `SupParseColor`, `FoldMatchSeq`, `RxExpand`, `UriFind`, `IsUtf16LeText`, `WspChkU32`, `MCursorSort`). | They can be extracted like the line mark procedures, with no or very small stand-ins. |
| The Lua engine registers 4 tables: `Application` (28 functions), `Editor` (39), `Http` (1), `Canvas` (28) (`SEP_SetupState`, `ADE_ScriptEngine.inc`). | Most of the editor text model can be tested through Lua today. Find/Replace, Undo/Redo, folding, bookmarks, workspace and menu commands cannot (see section 4). |
| Scripts are started only from the solution tree (`IDM_PROJ_SCP_EXECUTE`) and run **synchronously on the UI thread** (`ScriptEngine.Execute` is called directly; `ScriptEngine.Start`, the thread variant, is unused). | Posted messages (`WM_ADE_CHECKFILES`, `WM_ADE_OPENMARKS`, timers, ...) are not processed while a script runs. A test script needs a way to pump messages, and a way to be started without a click. |
| Script errors and many questions are shown with `MsgBox`. | Unattended runs block on the first error. A test mode is needed. |
| `ADE.ini` is read from the folder of `ADE.exe`, not the current directory. | Tests can run on an isolated copy (sandbox folder with `ADE.exe`, DLLs, `.lst`/API files and a fixture `ADE.ini`) without touching the real configuration. No code change is needed for that. |
| `WM_COPYDATA` with `dwData = "ADEO"` opens `file[:line[:col]]` in a running ADE. | Usable by the UI smoke test as it is. |
| `AddedSoftware\Lua\Bin\lua54.exe` exists. | Pure Lua code (`ADE_BuildLib.lua`, `json.lua`, script logic) can be unit tested outside ADE. |
| `Experimental\UIAutomation` has the UIA include files. | Available if the smoke test is later written in ObjAsm; the plan uses PowerShell first. |

Recent fixes worth a regression test each: MRU / UTF-16 `ADE.ini` conversion, the Lua script crash
guard (`SEP_ProtectedRun`), context save/load (`IDM_FILE_SAVE_CTX` / `IDM_FILE_LOAD_CTX`), the line
marks of the output pane.

## 2. The layers

### Layer 1: unit tests (ObjAsm, no GUI)

- One project per group in `Experimental\ADE\<Group>\`, same layout as `LineMarks`.
- Code under test is extracted unchanged before each build. To avoid ten copies of the script,
  move `ExtractAdeCode.ps1` to `Experimental\ADE\Common\` and give each group a block list file
  (`Blocks.psd1`: file, first line regex, last line regex). `BUILD_PRE.cmd` passes the list.
- Shared stand-ins (only the members the extracted code uses) go to `Common\AdeStandIns.inc`, so
  that all groups use the same member names as `ADE_Main.inc`. A wrong name then breaks the build,
  which is wanted.
- Procedures that call `AppMsgBox*` or read `$ObjTmpl(Application)` get a small stub procedure
  in the group (e.g. `AppMsgBoxF` that counts calls), not a change in ADE.

### Layer 1b: pure Lua unit tests (lua54.exe, no ADE)

- `Experimental\ADE\Lua\RunLuaTests.cmd` runs `lua54.exe TestMain.lua` with `package.path` set
  to the ADE `Scripts` folder.
- A stub `Application` / `Editor` table records calls (enough to load `ADE_BuildLib.lua`).
- Targets: `ADE_BuildLib.lua` (`Clean`, `OemToUtf8`, `LineKind`, `LineLocation`, `IsStepLine`,
  `ExpandPath`, `FileExists`/`DirOf`/`NameOf`), `json.lua` (round trip), the text logic of
  `ADE_Spc2Tab`, `ADE_Tab2Spc`, `ADE_TrimEnd`, `ADE_AlignComments`, `ADE_GotoDefinition` parsing.
- Hook H12 is needed because the interesting functions are `local`.

### Layer 2: scripted tests inside ADE (Lua engine)

- A test library `ADE_TestLib.lua` (`T.eq`, `T.ok`, `T.fails(fn)`, `T.suite`, result summary)
  writes the results to the Output pane **and** to a result file (`TestResults.txt`, one line per
  check, last line `RESULT: n failed`).
- Suites are plain scripts (`Test_EditorText.lua`, `Test_FileIO.lua`, ...) in
  `Experimental\ADE\Scripted\`, with fixtures in `Scripted\Fixtures\`.
- A runner script loads all suites with `pcall(dofile, ...)`, so one broken suite does not stop
  the others.
- Runs in the sandbox copy of ADE, started by `RunScripted.cmd` with hook H1 (`/script:`) and
  ended by hook H2 (`Application.Exit(code)`). The exit code is the number of failed checks, like
  layer 1.

### Layer 3: UI automation smoke test (external)

- `Experimental\ADE\Smoke\SmokeTest.ps1` (PowerShell, Win32 via `Add-Type`, UIA through
  `System.Windows.Automation` where useful). No extra software.
- Sends menu commands as `WM_COMMAND` with the `IDM_*` values (the menus are owner drawn XMenu,
  so clicking menu items through UIA is fragile), and checks windows by class/title.
- Short on purpose: it proves that ADE starts, the main commands open and close their windows,
  and ADE ends cleanly. Detailed behaviour belongs to layers 1 and 2.

## 3. Feature inventory

Priority: **P1** data loss, corruption or crash if broken. **P2** core editing and project
features. **P3** comfort and cosmetic features.
Layer: **1** unit, **1b** pure Lua, **2** scripted in ADE, **3** UI smoke.
"Today" means testable with the current bindings; otherwise the needed hook is named (section 4).

### 3.1 Files, encodings, persistence

| Feature | Source | Layer | Prio | Test idea | Needs |
|---|---|---|---|---|---|
| Load/save ANSI, UTF-8, UTF-8 BOM, UTF-16 LE BOM | `Editor.Load/Save/SaveTo`, `IsUtf16LeText` | 1 + 2 | P1 | Fixture per encoding: open, `SaveTo` temp, compare bytes with `io.open`; `IsUtf16LeText` on byte patterns | Today (byte compare); H7 `GetEncoding` for direct checks |
| Line ends CR, LF, CRLF, mixed, NULL | `Editor.Load/Save` | 2 | P1 | Same round trip; content of `GetText`/`GetLineCount` | Today; H7 `GetLineEnd` |
| Large files (`TestFiles\Test_Big_*`) | `Editor.Load`, `EditorView` | 2 | P2 | Load time budget, line count, last line text | Today |
| External change detection / reload | `Editor.FileCheckChanged`, `Reload`, `GetFileStamp` | 2 | P1 | Change file with `io.open`, pump messages, expect reload (clean) / question (dirty) | H3, H5 |
| Undo persistence (`.adeudo`) | `ADE_Undo.inc`: `UdoSave/UdoLoad/UdoTextHash/UdoLineID` | 1 + 2 | P1 | Unit: `UdoFileName`; scripted: edit, close, reopen, undo restores text; hash mismatch ignores stale history | H7 Undo, H9 |
| Backups | `ADE_Backup.inc` | 2 | P2 | Timer writes a backup of a dirty editor into the backup folder | H5 |
| Workspace save/load/switch (`.adewsp`) | `ADE_Workspace.inc` | 1 + 2 | P1 | Unit: `WspChkU32/WspChkStr/WspCheckFile` on valid, truncated and random files (must reject, never crash); scripted: open 3 editors, save workspace, close, open, compare files/carets/view | H9 |
| Context save/load | `IDM_FILE_SAVE_CTX/LOAD_CTX`, `Application.SaveContext/LoadContext` | 2 + 3 | P1 | Save, close all, load, compare open editors | H6 |
| `ADE.ini` UTF-16 conversion, MRU lists | `IniToUnicode`, `MruInit/MruAdd/MruRewrite`, `IniFile.inc` | 1 | P1 | Convert an ANSI copy, compare sections and umlauts; MRU order, duplicates, max count, `%OBJASM_PATH%` replacement; `IniFile` Get/Set A/W | Stand-in for `MruAdd` owner |
| Ini value parsing | `GetColorFromString`, `GetStringFromString`, `GetIntegerFromString`, `GetFgBgAttrFromString`, `GetFontDefFromString`, `GetFileFromString`, `GetVersionFromString`, `Sup*` parse/format | 1 | P2 | Table tests and parse/format round trips (`SupParseColor`/`SupFmtColor`, `SupParseStyle`/`SupFmtStyle`, `SupFtNormalize`) | None |
| Setup dialog writes only changed values | `SupWriteIfChanged`, `SupListSave`, `SupIniNormalize` | 1 | P2 | Temp ini, write same value, file time unchanged | None |

### 3.2 Editing

| Feature | Source | Layer | Prio | Test idea | Needs |
|---|---|---|---|---|---|
| Text model: set/get text, lines, insert, delete, new line | `EditorLine.*`, `Editor*` bindings | 2 | P1 | `SetText`, `InsertText`, `SetLineText`, `DelLine`, `NewLine`, `GetLineCount`, `GetText` against expected strings, incl. empty doc, last line, tabs, surrogate pairs | Today |
| Selection, caret, view, goto line | `EditorView.Caret*`, `Selection*`, `EditorGotoLine` | 2 | P2 | `SelSet`/`GetSelText`/`ReplaceSel`, `Get/SetCaretPos`, `Get/SetViewLocation`, `GotoLine` with folds | Today |
| Tab columns | `TextColCount`, `TextIndex2Col`, `TextCol2Index`, `EditorLine.Index2Col/Col2Index`, `LineIndentCol` | 1 | P1 | Tables with tab width 2/4/8, index beyond end, mixed tabs | None |
| Undo/Redo, action groups | `ActionCollection`, `EditorLine.Undo/Redo`, `BeginUndo/EndUndo` | 1 + 2 | P1 | Unit: `ActionCollection` insert, get undo/redo, dispose history; scripted: every edit kind, undo all = original, redo all = final | H7 `Undo/Redo` |
| Clipboard cut/copy/paste/delete | `Editor.ClpBrd*`, `EditorView.ClpBrd*` | 2 | P2 | Select, cut, `GetClipboard`, paste at other place | H6 (or H7 key sim) |
| Indent/outdent, comment/uncomment, upper/lower case, trim end blanks | `Editor.Selection*`, `IDM_EDIT_*` | 2 | P2 | Golden text before/after per command | H6 |
| Insert/overwrite/block mode, multi cursor | `EditorView.OnChar/OnKeyDown`, `MultiEdit`, `MultiPaste`, `MCursorSort/Dedupe` | 1 + 2 | P2 | Unit: sort/dedupe; scripted: type into block selection, compare lines | H7 `TypeText`/`Key`, `GetCursors` |
| Autocomplete rules | `AcTrim/AcRuleNew/AcExpand/AcCompareKey/AcTry` | 1 + 2 | P2 | Unit: rule parsing and expansion from `[ASM Autocomplete Rules]`; scripted: type trigger, check text | H7 `TypeText` |
| Folding | `FoldMatchSeq*`, `FoldRuleNew`, `Editor.Fold*` | 1 + 2 | P2 | Unit: rule matching (case, sequences); scripted: fold all, toggle, reveal on goto, display count | H7 fold bindings |
| Find/Replace (plain, case, whole word, regex, scope, all editors) | `FindDialog.*`, `RxCompile/RxFindInLine/RxExpand` | 1 + 2 | P1 (ReplaceAll) | Unit: regex find and `$n` expansion, bad pattern reported; scripted: find next/prev wrap, replace all counts and text, selection scope | H7 `Find/ReplaceAll` |
| Bookmarks | `ADE_Bookmarks.inc` | 1 + 2 | P2 | Unit: `BmKeyStr/BmKeyToIndex/BmIndexToKey/BmCmpPos`; scripted: set, next/prev, survive edits above, JSON save/load | H7 bookmark bindings |
| Change marks, line attributes | `SetChangeMarks`, `Get/SetLineAttr` | 2 | P3 | Set and read back | Today |
| URLs in text, open selection URL, internet search | `UriMatch/UriFind`, `UrlEncodeAppend` | 1 | P3 | Table tests (http, https, trailing punctuation, UTF-8 encoding) | None |
| Zoom, split views, display | `EditorResources.Zoom`, `ADE_EditorSplit.inc` | 2 + 3 | P3 | Zoom in/out/reset by command; split layout via smoke | H6 |
| Key bindings | `KeyToText/KeyFromText/KeyFindBinding/KeyAdd/KeyRemove/KeyLoadIni/KeySaveIni` | 1 | P2 | Text round trip for all keys, conflicts, ini round trip on a temp file | None |

### 3.3 Code intelligence

| Feature | Source | Layer | Prio | Test idea | Needs |
|---|---|---|---|---|---|
| Syntax keywords, content type by extension | `KeywordCollection`, `FileTypeCollection`, `GetFileTypeArgs` | 1 + 2 | P2 | Unit: `Find` in sorted keyword list; scripted: `GetContentType` for .asm/.inc/.rc/.txt/.adeout/unknown | Today (scripted) |
| Code tips (API args, structures, objects) | `ADE_CodeTips.inc` (118 procs) | 1 + 2 | P3 | Unit: `CtHash`, `CtCompare`, `CtIsIdent`, `CtArgSplit`, `CtScLine` on sample lines; scripted: tip text at a position | H10 |
| Member completion list | `ADE_CodeComplete.inc` | 2 | P3 | Type `xsi.` in a fixture, read list items | H7 `TypeText`, H10 |
| Goto definition / goto back | `ADE_GotoDefinition.lua`, `ADE_GotoBack.lua` | 1b + 2 | P2 | 1b: parsing; 2: run on fixture project, check opened file and line | H1 |

### 3.4 Solution, projects, build

| Feature | Source | Layer | Prio | Test idea | Needs |
|---|---|---|---|---|---|
| Solution/project open, save, save as, close, export as solution | `SolutionManager.*` | 2 | P1 | Open fixture `.adesln`, `GetSolution`/`GetSolutionFiles`, save to temp, compare JSON | Today (open/read); H8 (save, close, add, remove) |
| Add/remove files, groups, scripts, commands | `FileAdd`, `GroupNew`, `ItemDelete`, `ProjItemInsert`, `ADE_AddToProject.inc` | 2 | P2 | Add, remove, duplicates rejected (`IsFileAlreadyPresent`, `SlnPruneDuplicates`) | H8 |
| Path variables and relative paths | `AdePathToVars`, `AdePathExpand`, `SlnExpandVars`, `ApvMatch`, `AdePathCombine`, `AdePathRelative`, `AdePathRemoveFileSpec` | 1 | P1 | Tables incl. `%OBJASM_PATH%`, UNC, trailing backslash, `..`; set the environment variable inside the test | Stand-in for `SlnVarValue` |
| Commands (`SlnSplitCommand`, `SlnRunCommand`, `SlnShellExec`) | `ADE_SolutionManager.inc` | 1 + 2 | P2 | Unit: split with quotes and spaces; scripted: run a command item | H6 |
| Command line and `WM_COPYDATA` open (`file:line:col`, drive letters, search in solution) | `GotoParseNum`, `StripNumSuffix`, `Application.OpenArgument` | 1 + 3 | P1 | Unit: `C:\a.asm:12:3`, `a.asm:12`, `C:\a.asm`, `a:1`; smoke: start with args, send ADEO | None |
| Build chain (`ADE_BuildLib.lua`, `RunCommand`, line marks, output folding) | `ADE_Build*.lua`, `ApplicationRunCommand`, `ScriptOutput*` | 1b + 2 | P1 | 1b: line classification; 2: build a tiny fixture project (ok + syntax error), check result line, `OutputState`, first error selected, exit codes, timeout | H1, H3 |
| Output pane, line marks | `ScriptOutput*`, `LineMark*` | 1 + 2 | P2 | Layer 1 done (LineMarks); scripted: mark of a written line | H7 `GetLineMark` |
| Solution tree drag & drop | `*_IDropTarget.inc` | 3 (optional) | P3 | Manual or `WM_DROPFILES` to client | None |

### 3.5 Script engine and bindings

| Feature | Source | Layer | Prio | Test idea | Needs |
|---|---|---|---|---|---|
| Error handling: syntax, runtime, `error()`, traceback | `SEP_GlobalErrorHandler`, `Execute` | 2 | P1 | Child script via `load`/`pcall`; and a failing suite run by the runner must report, not block | H3 |
| Native exception and panic guard | `SEP_ProtectedRun`, `SEP_PanicHandler`, stack overflow re-arm | 2 | P1 | Deliberate access violation, panic, deep recursion; ADE must survive and run the next script | H11 |
| Binding argument checks | `ScriptGetEditor` and all 96 bindings | 2 | P1 | Table driven: call every binding with nil, wrong type, invalid handle inside `pcall`; must give a Lua error, never a crash | Today (with H1/H3 for unattended) |
| Stop request, busy curtain, freeze/unfreeze UI | `SEP_HookProc`, `BusyStart/Stop`, `FreezeUI` | 2 | P2 | Busy start/stop pairs; Stop flag ends a loop | H5 |
| `require` next to the script | `ScriptSetPackagePath` | 2 | P2 | Suite requires a fixture module | Today |
| Clipboard, secrets (DPAPI) | `Get/SetClipboard`, `Get/SetSecret`, `ScriptHex*` | 1 + 2 | P2 | Round trips; hex encode/decode unit | Today |
| Http | `HttpRequest` | 2 | P3 | Optional, only with network: request to a known URL, status code | Today |
| Canvas | `ADE_ScriptCanvas.inc` | 2 | P3 | Open, size, draw, `GetText/SetText`, `IsOpen`, close; canvas left open is destroyed after an error | Today |
| Dialog bindings | `MsgBox`, `InpBox`, `ListBox`, `WizardBox` | 2 | P3 | Pre-set answers in test mode | H3 |
| Shipped scripts (TrimEnd, Spc2Tab, Tab2Spc, Upper/LowerCase, AlignComments, NewSolution, ColorPicker, AsciiTable) | `Scripts\*.lua` | 1b + 2 | P2 | Golden files: fixture before, run with `dofile`, compare text | H1 |

### 3.6 Application shell (layer 3 mostly)

| Feature | Source | Prio | Smoke check |
|---|---|---|---|
| Start, open args, single instance, close with dirty editor | `Application.Init/Startup/OnClose`, `CheckEditorDirty` | P1 | Starts, title shows file, `WM_CLOSE` shows save question, "No" ends with exit code 0 |
| MDI windows: new (MASM/RC/text), cascade, tile, next/prev, close all | `IDM_FILE_NEW_*`, `IDM_WINDOW_*` | P2 | Child count before/after |
| Views and toolbars | `IDM_VIEW_*` | P3 | Toggle twice, no crash |
| Dialogs: Find, Setup, About, properties, print preview, page/printer setup | `IDM_EDIT_FIND`, `IDM_FILE_SETUP`, `IDM_HELP_ABOUT`, `IDM_FILE_PRINTPREVIEW` | P2 | Window appears, closes with Esc/`IDCANCEL` |
| Language switch (6 languages) | `Application.ChangeLanguage` | P3 | Switch through all, back to English, menu item count stays |
| Themes, icons, statusbar | `ADE_NCStaticThemes.inc`, resources | P3 | Screenshot on failure only |
| Clean exit, `ADE.ini` still valid | `Application.Done/Store` | P1 | Exit code 0, no WER window, `ADE.ini` is UTF-16 and has all sections |

## 4. Missing hooks and bindings

Ordered by what they unlock. All are additions; none changes existing behaviour outside test mode.

| Id | Hook | Where | Unlocks |
|---|---|---|---|
| H1 | Command line `/script:<file.lua>`: after `Startup`, post a message that loads and runs the script (same path as `IDM_PROJ_SCP_EXECUTE`). | `ADE.asm` comment block, `Application.OpenArgument` | All of layer 2 unattended |
| H2 | `Application.Exit([dExitCode])`: close without questions, process exit code. | `ADE_ScriptProcs.inc` | Runner result for CI |
| H3 | Test mode (`/test` switch or `ADE_TEST=1`): script errors, `AppMsgBox*` questions and script dialogs do not show a window; they take a pre-set answer (`Application.TestAnswer(...)` queue, default "No"/"Cancel") and are written to the output / result file. Also no `SetForegroundWindow`. | `ADE_Messages.inc`, `ScriptEngine.Execute`, dialog bindings | Unattended runs, error tests, dirty-close tests |
| H4 | Config isolation. First choice: the sandbox copy (works today). Optional later: `/ini:<path>`. | `RunScripted.cmd` | Tests never change the real `ADE.ini`, MRU, workspace |
| H5 | `Application.DoEvents([dMs])`: pump messages (and timers) for a time, because scripts run on the UI thread. | `ADE_ScriptProcs.inc` | File change detection, backups, code tips scan, posted `WM_ADE_*` |
| H6 | `Application.Command(dId)` plus an `IDM` table in Lua (names from `ADE_Shared.inc`). | `ADE_ScriptProcs.inc`, `SEP_SetupState` | Every menu command from scripts: edit commands, zoom, context save/load, windows |
| H7 | Editor bindings: `Undo`, `Redo`, `CanUndo`; `Find`, `Replace`, `ReplaceAll` (pattern, flags, scope; headless, using the `FindDialog` logic); `FoldAll`, `FoldToggle`, `IsFolded`; `BookmarkSet/Get/Next`; `GetEncoding/SetEncoding`, `GetLineEnd/SetLineEnd`; `GetMode`; `TypeText(s)` and `Key(vk, mods)` (through `OnChar`/`OnKeyDown`); `GetCursors`; `GetLineMark(line)`; `Close(hEd, bDiscard)`. | `ADE_ScriptProcs.inc` | Sections 3.1 to 3.3 |
| H8 | Solution bindings: `SolutionSave(To)`, `SolutionClose(bNoAsk)`, `ProjectAddFile`, `ItemRemove`, `GetProjects`. | `ADE_ScriptProcs.inc` | Section 3.4 |
| H9 | Workspace bindings: `WorkspaceSaveAs(path)`, `WorkspaceOpen(path)`, `WorkspaceClose()`. | `ADE_ScriptProcs.inc` | Workspace and undo persistence |
| H10 | Popup queries: `Editor.GetPopupText()` / `GetCompletionItems()`. | `ADE_CodeTips.inc`, `ADE_CodeComplete.inc` | Code tips and completion |
| H11 | Fault injection, DEBUG builds only: `Application._Fault("av" \| "panic" \| "stack")`. | `ADE_ScriptProcs.inc` | Crash guard regression |
| H12 | `ADE_BuildLib.lua` exports its local helpers for tests (`M._test = { LineKind = LineKind, ... }`). | `Scripts\ADE_BuildLib.lua` | Layer 1b |
| H13 | Shared `ExtractAdeCode.ps1` with a block list per group; shared `AdeStandIns.inc`. | `Experimental\ADE\Common\` (no ADE change) | All new layer 1 groups |

## 5. Layout and running

```
Experimental\ADE\
  TestPlan.md             this file
  README.md
  RunAllTests.cmd         builds and runs every group, sums the exit codes
  Common\                 ExtractAdeCode.ps1, AdeStandIns.inc, Sandbox.cmd
  LineMarks\  TextColumns\  Paths\  IniMru\  ConfigParse\  Keys\  Rules\  Regex\  Workspace\ ...
  Lua\                    layer 1b (TestMain.lua, stubs, RunLuaTests.cmd)
  Scripted\               layer 2 (ADE_TestLib.lua, Test_*.lua, Fixtures\, RunScripted.cmd)
  Smoke\                  layer 3 (SmokeTest.ps1)
```

- `Sandbox.cmd` copies `ADE.exe`, `Lua546.dll`, the `.lst` and `API` files, `Scripts\` and a
  fixture `ADE.ini` into `%TEMP%\ADETest\` and starts ADE there.
- Every runner returns the number of failures as exit code; `RunAllTests.cmd` prints one line per
  group and a total, so it can later run before a release or from a Git hook.
- Fixtures: one file per encoding and line end kind (small, generated once and committed), a tiny
  buildable project (Hello world, 64 bit) plus one with a syntax error, a fixture solution with two
  projects, a corrupt workspace and a truncated `.adeudo`.

## 6. Order of work

| Step | Work | Layer | Hooks | Size |
|---|---|---|---|---|
| 1 | Shared extractor + stand-ins, `RunAllTests.cmd`, move LineMarks onto it | 1 | H13 | S |
| 2 | P1 unit groups: **TextColumns** (tab columns, number checks, `StrC*Pos`), **Paths** (path helpers, path variables, `GotoParseNum`, `StripNumSuffix`, `SlnSplitCommand`), **IniMru** (`IniToUnicode`, `IniFile`, MRU), **Workspace** (`WspChk*`, `IsUtf16LeText`, `UdoFileName`) | 1 | none | M |
| 3 | Lua unit tests for `ADE_BuildLib.lua`, `json.lua`, shipped text scripts | 1b | H12 | S |
| 4 | Script start/exit/test mode/message pump, then `ADE_TestLib.lua`, sandbox and the first suites: text model, file I/O round trips, binding argument checks, error handling, shipped scripts, output pane | 2 | H1, H2, H3, H5 | M |
| 5 | Smoke test | 3 | none (H1 helpful) | S |
| 6 | Command, undo, find/replace, encoding bindings and their suites (Undo/Redo, Find/ReplaceAll, edit commands, context save/load, undo persistence) | 2 | H6, H7 (part) | L |
| 7 | Workspace and solution bindings and suites; build chain on fixture projects | 2 | H8, H9 | M |
| 8 | P2 unit groups: **ConfigParse** (`Get*FromString`, `Sup*`), **Keys**, **Rules** (autocomplete, folding), **Regex**, bookmark and multi-cursor helpers | 1 | stubs only | M |
| 9 | P2/P3 scripted: folding, bookmarks, typing (autocomplete, block mode, multi cursor), crash guard, canvas, code tips and completion | 2 | H7 (rest), H10, H11 | L |

Steps 1 to 3 need no change in ADE. Step 4 is the one ADE change that pays most: four small
additions make every later scripted test unattended.

## 7. Open points

- Test mode answers: a queue (`TestAnswer`) is flexible; a fixed "always No/Cancel" is simpler.
  Start with the fixed answer, add the queue when a test needs "Yes".
- 32 bit: ADE builds for 32 and 64 bit. Layer 1 groups can build both (the ObjMem tests have
  `TestTarget.cmd`); layer 2 and 3 run on the 64 bit build only, unless a 32 bit release is planned.
- Performance budgets (load of `Test_Big_2.txt`, 276 MB) depend on the machine: report the time,
  fail only above a generous limit.
- `ADE_EditorView_1.inc` and `_2.inc` have `.orig` copies and `ADE_SolutionManager.inc` a
  `.bak_dblclk`: the extractor must name the real file, never a wildcard.
