-- Title:   ADE_GotoBack.lua
-- Purpose: Return to the position before the last "Go to definition" (ADE_GotoDefinition.lua).
--          Bind it to a key in the project file, e.g. "Key":"Shift+F2".
-- Author:  G. Friedrich
-- Version: 1.0, November 2026
--
-- The positions are kept in %TEMP%\ADE_GotoDefinition.pos (one "file|line|char" per line, the
-- last one is the most recent). Each call removes and opens the last one.

local TITLE   = "Go back"
local posFile = (os.getenv("TEMP") or ".") .. "\\ADE_GotoDefinition.pos"

local stack = {}
local f = io.open(posFile, "rb")
if f then
  for raw in f:lines() do
    local l = raw:gsub("\r$", "")
    if l ~= "" then stack[#stack + 1] = l end
  end
  f:close()
end

if #stack == 0 then
  Application.MsgBox("There is no previous position.", TITLE, 64)
  return
end

local entry = table.remove(stack)
f = io.open(posFile, "wb")
if f then
  if #stack > 0 then f:write(table.concat(stack, "\r\n"), "\r\n") end
  f:close()
end

local file, line, char = entry:match("^(.*)|(%d+)|(%d+)$")
if not file then return end
line, char = tonumber(line), tonumber(char)

-- The file may be open in the active editor already
local h = Application.GetActiveEditor()
if h ~= nil and string.lower(Editor.GetFileName(h) or "") == string.lower(file) then
  Editor.GotoLine(h, line, char)
else
  h = Application.OpenFile(file, line, char)
  if h == nil then
    Application.MsgBox("The file\n" .. file .. "\ncan not be opened.", TITLE, 16)
  end
end
