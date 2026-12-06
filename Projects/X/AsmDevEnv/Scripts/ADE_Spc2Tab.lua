-- Title: ADE_Spc2Tab.lua
-- Purpose: Replace spaces with tabs (tab stop aware) in the selected lines or the whole file.
-- Author: G. Friedrich
-- Version 1.1, November 2026

local TabWidth = 2                  -- must match TabWidth in ADE.ini

local function Entab(s)
  local out, col, i, n = {}, 0, 1, #s
  while i <= n do
    local ch = s:sub(i, i)
    if ch == " " then
      local j = i
      while j <= n and s:sub(j, j) == " " do j = j + 1 end
      local EndCol = col + (j - i)                      -- column after the spaces
      if j - i >= 2 then                                -- single spaces stay spaces
        local NextStop = col + TabWidth - (col % TabWidth)
        while NextStop <= EndCol do                     -- one TAB per tab stop reached
          out[#out + 1] = "\t"
          col = NextStop
          NextStop = col + TabWidth
        end
      end
      out[#out + 1] = string.rep(" ", EndCol - col)     -- remaining spaces
      col = EndCol
      i = j
    elseif ch == "\t" then
      out[#out + 1] = ch
      col = col + TabWidth - (col % TabWidth)           -- existing TAB: next tab stop
      i = i + 1
    else
      out[#out + 1] = ch
      col = col + 1
      i = i + 1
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
    local NewLine = Entab(OldLine)
    if NewLine ~= OldLine then Editor.SetLineText(hEdit, i, NewLine) end
  end
else
  Application.MsgBox("There is no active window", "Error", 16)
end
Application.UnfreezeUI()
