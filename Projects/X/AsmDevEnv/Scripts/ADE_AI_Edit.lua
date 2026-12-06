-- ================================================================================================
-- ADE_AI_Edit.lua - Let the AI assistant change the selection according to an instruction.
-- The proposal is shown in the output editor first and only replaces the selection if you
-- confirm it. The replacement is a single undo step (Ctrl+Z restores the original).
-- ================================================================================================

local ai = require("ai")

local ctx = ai.context()
if not ctx or not ctx.isSel then
  Application.MsgBox("Please select the code to change first.", "AI assistant", 0x40)
  return
end

local instruction = Application.InpBox("What should be changed?", "AI assistant")
if instruction == nil or instruction == "" then return end

local system = ai.systemPrompt ..
  " Return ONLY the complete replacement for the given code: no explanations and no markdown " ..
  "fences. Keep the indentation and the comment style of the original."
local prompt = string.format("File: %s (%s)\n\nCode:\n%s\n\nInstruction: %s",
                             ctx.file, ctx.kind, ctx.text, instruction)

Application.OutputClear()
Application.OutputLn("# Instruction: " .. instruction)   -- Title line (output pane OUT)
Application.OutputLn("> Proposal:")                    -- Foldable section
Application.OutputLn("")

local answer, err = ai.ask(system, prompt, function(piece) Application.Output(piece) end)
if not answer then
  Application.OutputLn("")
  Application.OutputLn("Error: " .. tostring(err))
  Application.MsgBox(tostring(err), "AI assistant", 0x10)
  return
end

-- Remove markdown fences the model may still have added
answer = answer:gsub("^%s*```[%w_-]*\r?\n", ""):gsub("\r?\n?```%s*$", "")

local IDYES = 6
if Application.MsgBox("Replace the selection with the proposal shown in the output?",
                      "AI assistant", 0x04 + 0x20) == IDYES then
  Editor.BeginUndo(ctx.hEditor)
  Editor.ReplaceSel(ctx.hEditor, answer)
  Editor.EndUndo(ctx.hEditor)
end
