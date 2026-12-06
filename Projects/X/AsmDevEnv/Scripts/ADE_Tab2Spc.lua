-- Title: ADE_Tab2Spc.lua
-- Purpose: Replace tabs with spaces (tab stop aware) in the selected lines or the whole file.
-- Author: G. Friedrich
-- Version 1.1, November 2026

local TabWidth = 2                  -- must match TabWidth in ADE.ini

local function Detab(s)
  if not s:find("\t", 1, true) then return s end      -- fast path: no TABs
  local out, col = {}, 0
  for i = 1, #s do
    local ch = s:sub(i, i)
    if ch == "\t" then
      local n = TabWidth - (col % TabWidth)            -- spaces up to the next tab stop
      out[#out + 1] = string.rep(" ", n)
      col = col + n
    else
      out[#out + 1] = ch
      col = col + 1
    end
  end
  return table.concat(out)
end

Application.FreezeUI()
hEdit = Application.GetActiveEditor()
if hEdit ~= nil then
  Editor.Show(hEdit)
  local FirstLine, LastLine = Editor.GetSelLineRange(hEdit)
  if FirstLine == 0 then                                -- No selection => whole file
    FirstLine, LastLine = 1, Editor.GetLineCount(hEdit)
  end
  for i = FirstLine, LastLine, 1
  do
    local OldLine = Editor.GetLineText(hEdit, i)
    local NewLine = Detab(OldLine)
    if NewLine ~= OldLine then Editor.SetLineText(hEdit, i, NewLine) end
  end
else
  Application.MsgBox("There is no active window", "Error", 16)
end
Application.UnfreezeUI()
