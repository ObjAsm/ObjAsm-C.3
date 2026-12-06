-- Title: ADE_TrimEnd.lua
-- Purpose: Trim spaces at the end of each line.
-- Author: G. Friedrich
-- Version 1.0, July 2025

Application.FreezeUI()
hEdit = Application.GetActiveEditor()
if hEdit ~= nil then
  Editor.Show(hEdit)
  for i = 1, Editor.GetLineCount(hEdit), 1
  do
    LineContent = Editor.GetLineText(hEdit, i)
    j = string.len(LineContent)
    k = j
    while (j > 0)
    do
      if string.sub(LineContent, j, j) ~= " " then break end
      j = j - 1
    end
    if k ~= j then Editor.SetLineText(hEdit, i, string.sub(LineContent, 1, j)) end
  end
else
  Application.MsgBox("There is no active window", "Error", 16)
end
Application.UnfreezeUI()
