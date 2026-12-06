-- Title: ObjMemTestLib.lua
-- Purpose: Build and run steps of the ObjMem unit test solution for its ADE scripts
--          (BuildAll.lua, RunAll.lua). Loaded with: local T = require("ObjMemTestLib")
--
--          Steps:
--            "buildrun"  MakeAll.cmd LOG RUN       build and run all groups, all configurations
--            "run"       MakeAll.cmd NOBUILD       run the existing test programs, no build
--            "build"     MakeAll.cmd LOG           build all groups, all configurations
--            "asm"       assemble all projects     \
--            "rc"        compile all resources      > ADE_BuildLib.RunSolution: default
--            "link"      link all projects         /  configuration (64 bit WIDE) only
--
--          - The configurations are 32A, 32W, 64A and 64W (see README.md). LOG builds write the test
--            output to OBJMEMTEST_<Group>_<cfg>.dbg instead of the DebugCenter window, so the
--            tests can run unattended. The build output is in <Group>\Make_<cfg>.log.
--          - All changes (files, projects, solution) are saved first.
--          - MakeAll.cmd runs behind the busy curtain, Esc aborts it. The result of each group
--            and a summary go to the Output pane.
--          - EXTRA: configurations and groups for a shorter run, e.g. "64W String BStr".
-- Author: G. Friedrich
-- Version 1.0, December 2026

local M = {}

local EXTRA = ""

M.STEPS = {
  { id = "buildrun", name = "Build and run all",     info = "Build and run all groups in 32A, 32W, 64A and 64W" },
  { id = "run",      name = "Run all",               info = "Run the test programs built before, no build" },
  { id = "build",    name = "Build all",             info = "Build all groups in 32A, 32W, 64A and 64W" },
  { id = "asm",      name = "Assemble all",          info = "Assemble all projects (64 bit WIDE)" },
  { id = "rc",       name = "Compile all resources", info = "Compile the resources of all projects (64 bit WIDE)" },
  { id = "link",     name = "Link all",              info = "Link all projects (64 bit WIDE)" },
}

local MAKEALL_ARGS = { buildrun = "LOG RUN", run = "NOBUILD", build = "LOG" }

local function StepById(sId)
  for _, t in ipairs(M.STEPS) do
    if t.id == sId then return t end
  end
end

-- Folder of the solution (MakeAll.cmd is there) or nil
local function SolutionDir()
  local sSln = Application.GetSolution()
  return sSln and sSln:match("^(.*)[\\/][^\\/]*$")
end

-- Run MakeAll.cmd with the arguments of a step and show its output
local function RunMakeAll(tStep)
  local sDir = SolutionDir()
  if not sDir then
    Application.MsgBox("Open the solution ObjMemTests.adesln first.", tStep.name, 48)
    return
  end
  if Application.SaveAll then Application.SaveAll() end

  local sArgs = MAKEALL_ARGS[tStep.id] .. " NOPAUSE " .. EXTRA
  local dStart = os.time()
  Application.BusyStart(tStep.name .. " ...   (Esc = abort)")
  local dExit, sOutput, bAborted =
    Application.RunCommand('"' .. sDir .. '\\MakeAll.cmd" ' .. sArgs .. ' <nul', sDir)
  Application.BusyStop()
  local dSeconds = os.time() - dStart

  -- Output pane format: "# " title line with [folder], "= " result line
  local tOut = { "# " .. tStep.name .. "   [" .. sDir .. "]" }
  sOutput = (sOutput or ""):gsub("\r\n", "\n"):gsub("\r", "\n"):gsub("\n+$", "")
  for sLine in (sOutput .. "\n"):gmatch("(.-)\n") do
    tOut[#tOut + 1] = sLine
  end
  local sResult
  if bAborted then
    sResult = "= ABORTED (Esc)"
  elseif dExit == 0 then
    sResult = (tStep.id == "build") and "= ALL BUILT" or "= ALL PASSED"
  elseif dExit == -1 then
    sResult = "= MakeAll.cmd could not be started or was stopped."
  else
    sResult = "= FAILED   Failed builds and test programs: " .. tostring(dExit)
  end
  tOut[#tOut + 1] = string.format("%s   Time: %d s", sResult, dSeconds)

  Application.OutputClear()
  Application.Output(table.concat(tOut, "\r\n") .. "\r\n")
  if Application.OutputState then                       -- Frame of the output pane
    Application.OutputState((bAborted or dExit ~= 0) and "error" or "ok")
  end
end

-- Run a step (see M.STEPS)
function M.Run(sId)
  local tStep = StepById(sId)
  if not tStep then error("ObjMemTestLib: unknown step " .. tostring(sId)) end
  if MAKEALL_ARGS[sId] then
    RunMakeAll(tStep)
  else
    require("ADE_BuildLib").RunSolution(sId)            -- Saves all changes first
  end
end

-- Choose a step from a list and run it
function M.Menu()
  local tRows = {}
  for i, t in ipairs(M.STEPS) do tRows[i] = { t.name, t.info } end
  local n = Application.ListBox("Build All - ObjMem unit tests", { "Step", "Description" }, tRows)
  if not n then return end                              -- Cancel: nothing is saved or built
  M.Run(M.STEPS[n].id)
end

return M
