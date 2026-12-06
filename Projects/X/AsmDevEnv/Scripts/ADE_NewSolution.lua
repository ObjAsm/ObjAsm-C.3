-- Title: ADE_NewSolution.lua
-- Purpose: Wizard that creates a new solution with one project, based on the current project of
--          the Solution Manager (the template):
--            - The new project gets all groups of the template. The groups Tools, Scripts and Make
--              keep their entries, all other groups are empty.
--            - Tools and Scripts: entries with a path relative to the template folder (.\...) get
--              an absolute path, the files stay where they are.
--            - Entries that point to the shared ADE scripts (%OBJASM_PATH%\Projects\X\AsmDevEnv\
--              Scripts\...) are copied as they are, in every group (also in Make: not copied).
--            - Make: the referenced files are copied into the new project folder (same relative
--              path), together with the Lua modules they load with require(...), and Make.cmd
--              of the template folder. The entries keep their relative paths.
--            - The new solution (<Name>.adesln) and project (<Project>.adeprj) are written to the
--              chosen folder and opened (changes of the current solution are asked for first).
--          Each step can be left with "< Back" to correct a previous entry, Cancel ends the wizard
--          without creating anything.
-- Author: G. Friedrich
-- Version 1.1, November 2026

local json = require("json")

local TITLE = "New solution"
local KEEP_GROUPS = { tools = true, tool = true, scripts = true, script = true, make = true }
local SHARED_SCRIPTS = "%objasm_path%\\projects\\x\\asmdevenv\\scripts\\"   -- Lower case

-- ---------------------------------------------------------------------------------------------------
-- Helpers

local function Trim(s) return ((s or ""):gsub("^%s+", ""):gsub("%s+$", "")) end
local function DirOf(s) return (s:match("^(.*)\\[^\\]*$")) end
local function NameOf(s) return (s:match("([^\\]*)$")) end
local function StripSlash(s) return (s:gsub("\\+$", "")) end

local function FileExists(sFile)
  local h = io.open(sFile, "rb")
  if h then h:close() return true end
  return false
end

local function DirExists(sDir)
  local dExit = Application.RunCommand('if exist "' .. sDir .. '\\" (exit 0) else (exit 1)')
  return dExit == 0
end

local function MakeDirs(sDir)
  if DirExists(sDir) then return true end
  Application.RunCommand('mkdir "' .. sDir .. '"')
  return DirExists(sDir)
end

local function ReadFile(sFile)
  local h = io.open(sFile, "rb")
  if not h then return nil end
  local s = h:read("a")
  h:close()
  return s
end

local function WriteFile(sFile, s)
  local h = io.open(sFile, "wb")
  if not h then return false end
  h:write(s)
  h:close()
  return true
end

local function CopyFile(sSrc, sDst)
  local s = ReadFile(sSrc)
  if not s then return false end
  MakeDirs(DirOf(sDst))
  return WriteFile(sDst, s)
end

local function ValidName(s)
  return s ~= "" and not s:find('[\\/:%*%?"<>|]')
end

local function IsAbsolute(s)
  return s:match("^%a:\\") ~= nil or s:match("^\\\\") ~= nil
end

-- Split a FileName entry into the path and the rest (arguments): "path args" or "\"path\" args"
local function SplitCommand(s)
  if s:sub(1, 1) == '"' then
    local sPath, sRest = s:match('^"([^"]*)"(.*)$')
    if sPath then return sPath, sRest, true end
  end
  local sPath, sRest = s:match("^(%S+)(.*)$")
  return sPath or s, sRest or "", false
end

local function JoinCommand(sPath, sRest, bQuoted)
  if bQuoted then return '"' .. sPath .. '"' .. sRest end
  return sPath .. sRest
end

-- .\x or ..\x relative to sBase => absolute path
local function Absolute(sPath, sBase)
  if sPath:sub(1, 2) == ".\\" then return sBase .. "\\" .. sPath:sub(3) end
  if sPath:sub(1, 3) == "..\\" then return sBase .. "\\" .. sPath end
  return sPath
end

local function JStr(s)
  local tEsc = { ['"'] = '\\"', ['\\'] = '\\\\', ['\n'] = '\\n', ['\r'] = '\\r', ['\t'] = '\\t' }
  return '"' .. (tostring(s):gsub('[%c"\\]', function(c)
    return tEsc[c] or string.format("\\u%04x", c:byte())
  end)) .. '"'
end

-- ---------------------------------------------------------------------------------------------------
-- Template

if not (Application.GetSolution and Application.WizardBox and Application.OpenSolution) then
  Application.MsgBox("This script needs a newer ADE (Application.GetSolution, WizardBox and " ..
                     "OpenSolution).\r\nIf ADE was just rebuilt, restart it: the running ADE " ..
                     "is still the previous version.", TITLE, 48)
  return
end

local sSlnCur, sTemplate = Application.GetSolution()
if not sTemplate or sTemplate == "" then
  Application.MsgBox("Select a saved project in the Solution Manager first.\r\n" ..
                     "Its groups Tools, Scripts and Make are used for the new project.", TITLE, 48)
  return
end
local bOk, tTemplate = pcall(json.decode, ReadFile(sTemplate) or "")
if not bOk then tTemplate = nil end
if type(tTemplate) ~= "table" or type(tTemplate.Groups) ~= "table" then
  Application.MsgBox("The project file could not be read:\r\n" .. sTemplate, TITLE, 16)
  return
end
local sTplDir = DirOf(sTemplate)

-- ---------------------------------------------------------------------------------------------------
-- Wizard

local tIn = { solution = "", project = "", folder = "", description = "" }
local STEPS = 5

local function Ask(dStep, sPrompt, sDefault, sNext)
  local sText, sAction = Application.WizardBox(sPrompt,
                           string.format("%s - step %d of %d", TITLE, dStep, STEPS),
                           sDefault, dStep > 1, sNext or "Next >")
  if not sText then return nil end
  return Trim(sText), sAction
end

local tSteps = {
  -- 1: Solution name
  function(d)
    local s, a = Ask(d, "Name of the new solution.\r\nThe solution file is <Name>.adesln.",
                     tIn.solution ~= "" and tIn.solution or "NewApp")
    if not s then return nil end
    tIn.solution = s
    if a == "next" and not ValidName(s) then
      Application.MsgBox("Enter a name without \\ / : * ? \" < > |", TITLE, 48)
      return "again"
    end
    return a
  end,
  -- 2: Project name
  function(d)
    local s, a = Ask(d, "Name of the project.\r\nThe project file is <Name>.adeprj.",
                     tIn.project ~= "" and tIn.project or tIn.solution)
    if not s then return nil end
    tIn.project = s
    if a == "next" and not ValidName(s) then
      Application.MsgBox("Enter a name without \\ / : * ? \" < > |", TITLE, 48)
      return "again"
    end
    return a
  end,
  -- 3: Folder
  function(d)
    local sDefault = tIn.folder
    if sDefault == "" then sDefault = (DirOf(sTplDir) or sTplDir) .. "\\" .. tIn.solution end
    local s, a = Ask(d, "Folder of the new solution and project.\r\nIt is created if it does not exist.",
                     sDefault)
    if not s then return nil end
    tIn.folder = StripSlash(s)
    if a == "next" then
      if not IsAbsolute(tIn.folder) then
        Application.MsgBox("Enter a complete path, e.g. D:\\Projects\\" .. tIn.solution, TITLE, 48)
        return "again"
      end
      local sSln = tIn.folder .. "\\" .. tIn.solution .. ".adesln"
      local sPrj = tIn.folder .. "\\" .. tIn.project .. ".adeprj"
      if FileExists(sSln) or FileExists(sPrj) then
        local r = Application.MsgBox("The folder already contains\r\n" ..
                    (FileExists(sSln) and (sSln .. "\r\n") or "") ..
                    (FileExists(sPrj) and (sPrj .. "\r\n") or "") ..
                    "\r\nReplace these files?", TITLE, 4 + 48)
        if r ~= 6 then return "again" end
      end
    end
    return a
  end,
  -- 4: Description
  function(d)
    local s, a = Ask(d, "Description of the project (optional).",
                     tIn.description ~= "" and tIn.description or (tIn.project .. " Project"))
    if not s then return nil end
    tIn.description = s
    return a
  end,
  -- 5: Summary
  function(d)
    local tKeep = {}
    for _, g in ipairs(tTemplate.Groups) do
      if KEEP_GROUPS[(g.Name or ""):lower()] then tKeep[#tKeep + 1] = g.Name end
    end
    local r = Application.MsgBox(
      "Create the new solution?\r\n\r\n" ..
      "Solution:\t" .. tIn.folder .. "\\" .. tIn.solution .. ".adesln\r\n" ..
      "Project:\t" .. tIn.folder .. "\\" .. tIn.project .. ".adeprj\r\n" ..
      "Template:\t" .. sTemplate .. "\r\n" ..
      "Copied groups:\t" .. table.concat(tKeep, ", ") .. "\r\n\r\n" ..
      "Yes = Create     No = < Back     Cancel = End", TITLE, 3 + 32)
    if r == 6 then return "next" elseif r == 7 then return "back" end
    return nil
  end,
}

local i = 1
while i <= #tSteps do
  local r = tSteps[i](i)
  if r == nil then return end                           -- Cancel
  if r == "back" then
    i = math.max(1, i - 1)
  elseif r == "next" then
    i = i + 1
  end                                                   -- "again": same step
end

-- ---------------------------------------------------------------------------------------------------
-- Create

local sDir = tIn.folder
if not MakeDirs(sDir) then
  Application.MsgBox("The folder could not be created:\r\n" .. sDir, TITLE, 16)
  return
end

local tProblems = {}
local tCopied = {}

-- Copy a file of the template folder (relative path) and the Lua modules it requires
local function CopyRelative(sRel)
  if tCopied[sRel:lower()] then return end
  tCopied[sRel:lower()] = true
  local sSrc, sDst = sTplDir .. "\\" .. sRel, sDir .. "\\" .. sRel
  if FileExists(sDst) then return end                   -- Keep an existing file
  if not CopyFile(sSrc, sDst) then
    tProblems[#tProblems + 1] = "not copied: " .. sSrc
    return
  end
  if sRel:lower():match("%.lua$") then
    local sText = ReadFile(sSrc) or ""
    local sRelDir = DirOf(sRel)
    for sMod in sText:gmatch("require%s*%(?%s*[\"']([%w_%.]+)[\"']") do
      local sModRel = (sRelDir and (sRelDir .. "\\") or "") .. sMod:gsub("%.", "\\") .. ".lua"
      if FileExists(sTplDir .. "\\" .. sModRel) then CopyRelative(sModRel) end
    end
  end
end

-- Groups (all of them, same order => the group indices of the entries stay valid)
local tGroups, tKind = {}, {}
for n, g in ipairs(tTemplate.Groups) do
  tGroups[n] = { Name = g.Name or ("Group " .. n), Expanded = (g.Expanded == true) }
  tKind[n] = (g.Name or ""):lower()
end

-- Entries of Tools, Scripts and Make
local tFiles = {}
for _, f in ipairs(tTemplate.Files or {}) do
  local sKind = tKind[f.Group or 0]
  if sKind and KEEP_GROUPS[sKind] and f.FileName then
    local sPath, sRest, bQuoted = SplitCommand(f.FileName)
    local sNew = f.FileName
    if sPath:lower():sub(1, #SHARED_SCRIPTS) == SHARED_SCRIPTS then
      -- Shared ADE script: the entry is copied as it is
    elseif sKind == "make" then
      if sPath:sub(1, 2) == ".\\" then
        CopyRelative(sPath:sub(3))                      -- Relative path stays valid
      else
        sNew = JoinCommand(Absolute(sPath, sTplDir), sRest, bQuoted)
      end
    else
      sNew = JoinCommand(Absolute(sPath, sTplDir), sRest, bQuoted)
    end
    tFiles[#tFiles + 1] = { DispName = f.DispName, FileName = sNew, Type = f.Type,
                            Group = f.Group, Key = f.Key }
  end
end
if FileExists(sTplDir .. "\\Make.cmd") then CopyRelative("Make.cmd") end

-- Project file
local tId = tTemplate.Identification or {}
local L = {}
local function Add(s) L[#L + 1] = s end
Add('{')
Add('  "Identification":{')
Add('    "Description":' .. JStr(tId.Description or "Assembler Development Environment - Project file") .. ',')
Add('    "Version":' .. JStr(tId.Version or "1.0"))
Add('  },')
Add('  "Project":{')
Add('    "Name":' .. JStr(tIn.project .. " Project") .. ',')
Add('    "Path":' .. JStr(sDir) .. ',')
Add('    "Description":' .. JStr(tIn.description))
Add('  },')
Add('  "Groups":[')
for n, g in ipairs(tGroups) do
  Add('    {')
  Add('      "Name":' .. JStr(g.Name) .. ',')
  Add('      "Expanded":' .. tostring(g.Expanded))
  Add('    }' .. (n < #tGroups and ',' or ''))
end
Add('  ],')
Add('  "Files":[')
for n, f in ipairs(tFiles) do
  Add('    {')
  Add('      "DispName":' .. JStr(f.DispName or NameOf(f.FileName)) .. ',')
  Add('      "FileName":' .. JStr(f.FileName) .. ',')
  Add('      "Type":' .. tostring(f.Type or 0) .. ',')
  if f.Key then
    Add('      "Group":' .. tostring(f.Group) .. ',')
    Add('      "Key":' .. JStr(f.Key))
  else
    Add('      "Group":' .. tostring(f.Group))
  end
  Add('    }' .. (n < #tFiles and ',' or ''))
end
Add('  ]')
Add('}')
local sPrjFile = sDir .. "\\" .. tIn.project .. ".adeprj"
if not WriteFile(sPrjFile, table.concat(L, "\r\n") .. "\r\n") then
  Application.MsgBox("The project file could not be written:\r\n" .. sPrjFile, TITLE, 16)
  return
end

-- Solution file
L = {}
Add('{')
Add('  "Identification":{')
Add('    "Description":"Assembler Development Environment - Solution file",')
Add('    "Version":"1.0"')
Add('  },')
Add('  "Solution":{')
Add('    "Name":' .. JStr(tIn.solution .. " Solution"))
Add('  },')
Add('  "Groups":[],')
Add('  "Files":[],')
Add('  "Projects":[')
Add('    {')
Add('      "FileName":' .. JStr(".\\" .. tIn.project .. ".adeprj") .. ',')
Add('      "Expanded":true')
Add('    }')
Add('  ]')
Add('}')
local sSlnFile = sDir .. "\\" .. tIn.solution .. ".adesln"
if not WriteFile(sSlnFile, table.concat(L, "\r\n") .. "\r\n") then
  Application.MsgBox("The solution file could not be written:\r\n" .. sSlnFile, TITLE, 16)
  return
end

if #tProblems > 0 then
  Application.MsgBox("The solution was created, but:\r\n\r\n" .. table.concat(tProblems, "\r\n"), TITLE, 48)
end

-- Open the new solution
if not Application.OpenSolution(sSlnFile) then
  Application.MsgBox("The solution was created but not opened:\r\n" .. sSlnFile, TITLE, 64)
end
