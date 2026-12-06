-- ================================================================================================
-- ADE_AI_Ask.lua - Ask the AI assistant about the selection (or the whole file).
-- The answer is streamed into the output editor (ADE_Output.txt).
-- Tip: add this script to the solution group "Scripts" and give it a key in its properties.
-- ================================================================================================

local ai = require("ai")

local ctx = ai.context()
if not ctx then
  Application.MsgBox("Please open a file first.", "AI assistant", 0x40)
  return
end

local question = Application.InpBox("Question about the " ..
  (ctx.isSel and "selection" or "file") .. " (empty = explain it):", "AI assistant")
if question == nil then return end                         -- Cancel
if question == "" then question = "Explain what this code does." end

local prompt = string.format("File: %s (%s)\n\n```\n%s\n```\n\n%s", ctx.file, ctx.kind, ctx.text, question)

Application.OutputClear()
Application.OutputLn("# Q: " .. question)              -- Title line (output pane OUT)
Application.OutputLn("")

local answer, err = ai.ask(ai.systemPrompt, prompt, function(piece) Application.Output(piece) end)
if not answer then
  Application.OutputLn("")
  Application.OutputLn("Error: " .. tostring(err))
  Application.MsgBox(tostring(err), "AI assistant", 0x10)
end
