-- Title: ADE_RunCmd.lua
-- Purpose: Run a CMD/BAT file or a command line and show its output in the Output pane.
--          - If the active editor holds a .cmd or .bat file, that file is run (saved state on disk).
--            Otherwise a command line is asked for.
--          - The busy curtain with the spinner is shown while the command runs.
--          - stdout and stderr are captured. stdin is empty (<nul), so "pause" or prompts do not
--            block the run.
--          - Esc aborts the command (and the programs it started).
--          - Output pane (content type OUT): "# " title with the [folder], "= " result line. Error
--            and warning lines are colored, a double click on "File(Line) : ..." opens the file.
--          - The working directory is the directory of the file (or of the active file).
-- Author: G. Friedrich
-- Version 1.2, November 2026

local TITLE = "Run command"

local function DirOf(sPath)
  return sPath:match("^(.*)[\\/][^\\/]*$")
end

local function NameOf(sPath)
  return sPath:match("([^\\/]+)$") or sPath
end

-- The ObjAsm folder (OBJASM_PATH) is shown as $(ObjAsmDir), as ADE stores paths: the output file
--   (.adeout) holds no absolute paths of this PC. The output pane expands it again.
local OBJASM_PAT
do
  local sRoot = (os.getenv("OBJASM_PATH") or ""):gsub("[\\/]+$", "")
  if #sRoot > 3 then
    OBJASM_PAT = sRoot:gsub("%W", "%%%0"):gsub("%a", function(c) return "[" .. c:lower() .. c:upper() .. "]" end)
  end
end

local function ToVars(s)
  if not OBJASM_PAT or not s then return s end
  s = s:gsub(OBJASM_PAT .. "([\\/\"%s%]])", "$(ObjAsmDir)%1")
  return (s:gsub(OBJASM_PAT .. "$", "$(ObjAsmDir)"))
end

-- What to run
local sCmd, sShow, sDir
local hEdit = Application.GetActiveEditor()
local sFile = hEdit and Editor.GetFileName(hEdit) or ""
local sExt = sFile:match("%.([^%.\\/]+)$")
sExt = sExt and sExt:lower() or ""

if sExt == "cmd" or sExt == "bat" then
  sCmd = '"' .. sFile .. '" <nul'
  sShow = NameOf(sFile)
  sDir = DirOf(sFile)
else
  local sInput = Application.InpBox("Command line or CMD file to run:", TITLE)
  if sInput == nil then return end                      -- Cancel
  sInput = sInput:gsub("^%s+", ""):gsub("%s+$", "")
  if sInput == "" then return end
  sCmd = sInput .. " <nul"
  sShow = sInput
  if sFile ~= "" then sDir = DirOf(sFile) end
end

-- Run it behind the busy curtain
local dStartTime = os.time()
Application.BusyStart("Running " .. sShow .. " ...   (Esc = abort)")
local dExit, sOutput, bAborted
if sDir then
  dExit, sOutput, bAborted = Application.RunCommand(sCmd, sDir)
else
  dExit, sOutput, bAborted = Application.RunCommand(sCmd)
end
Application.BusyStop()

-- Show the result (one call: one insert and one repaint of the Output pane)
local dSeconds = os.time() - dStartTime
local tOut = { "# Run " .. ToVars(sShow) .. (sDir and ("   [" .. ToVars(sDir) .. "]") or "") }
sOutput = (sOutput or ""):gsub("\r\n", "\n"):gsub("\r", "\n"):gsub("\n+$", "")
for sLine in (sOutput .. "\n"):gmatch("(.-)\n") do
  tOut[#tOut + 1] = ToVars(sLine)
end
-- Output pane format (content type OUT): "# " title with [folder], "= " result line
if bAborted then
  tOut[#tOut + 1] = string.format("= ABORTED (Esc)   Time: %d s", dSeconds)
elseif dExit == -1 then
  tOut[#tOut + 1] = "= The command could not be started or was stopped."
elseif dExit ~= 0 then
  tOut[#tOut + 1] = string.format("= FAILED   Exit code: %d   Time: %d s", dExit, dSeconds)
else
  tOut[#tOut + 1] = string.format("= Exit code: 0   Time: %d s", dSeconds)
end
Application.OutputClear()
Application.Output(table.concat(tOut, "\r\n") .. "\r\n")
if Application.OutputState then                         -- Frame of the output pane
  Application.OutputState((bAborted or dExit ~= 0) and "error" or "ok")
end

if bAborted then
  Application.MsgBox(sShow .. "\r\nwas aborted (Esc).", "Run command", 48)   -- MB_OK + MB_ICONWARNING
end
