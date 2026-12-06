-- ================================================================================================
-- ai.lua - AI assistant support for ADE scripts (Anthropic Messages API).
--   local ai = require("ai")
--   local text = ai.ask(sSystem, sPrompt, fOnText)   -- fOnText(piece) receives the streamed answer
-- The API key is read from the secret "Anthropic" (encrypted in ADE.ini) or from the environment
-- variable ANTHROPIC_API_KEY. If neither exists, the user is asked once and the key is stored.
-- ================================================================================================

local json = require("json")

local ai = {}
ai.url        = "https://api.anthropic.com/v1/messages"
ai.model      = "claude-sonnet-5-5"     -- change here, e.g. "claude-opus-5-5" or "claude-haiku-5-5"
ai.maxTokens  = 4096
ai.timeoutMs  = 180000
ai.secretName = "Anthropic"

-- API key ----------------------------------------------------------------------------------------

function ai.getKey()
  local key = Application.GetSecret(ai.secretName)
  if key and key ~= "" then return key end
  key = os.getenv("ANTHROPIC_API_KEY")
  if key and key ~= "" then return key end
  key = Application.InpBox("Anthropic API key (stored encrypted for your Windows user):", "AI assistant")
  if key == nil or key == "" then return nil end
  Application.SetSecret(ai.secretName, key)
  return key
end

function ai.forgetKey()
  Application.SetSecret(ai.secretName, nil)
end

-- Request ----------------------------------------------------------------------------------------

-- Ask the model. Returns the complete answer, or nil and an error message.
function ai.ask(system, prompt, onText)
  local key = ai.getKey()
  if not key then return nil, "No API key" end

  local body = json.encode({
    model      = ai.model,
    max_tokens = ai.maxTokens,
    system     = system,
    stream     = true,
    messages   = {{role = "user", content = prompt}},
  })
  local headers = "content-type: application/json\r\n" ..
                  "anthropic-version: 2023-06-01\r\n" ..
                  "x-api-key: " .. key

  -- Server-sent events: "data: {...}" lines, the text comes in content_block_delta events
  local pending, answer, apiError = "", {}, nil
  local function onChunk(chunk)
    pending = pending .. chunk
    while true do
      local nl = pending:find("\n", 1, true)
      if not nl then break end
      local line = pending:sub(1, nl - 1):gsub("\r$", "")
      pending = pending:sub(nl + 1)
      local data = line:match("^data:%s*(.*)$")
      if data and data ~= "" then
        local ok, ev = pcall(json.decode, data)
        if ok and type(ev) == "table" then
          if ev.type == "content_block_delta" and type(ev.delta) == "table" and ev.delta.text then
            answer[#answer + 1] = ev.delta.text
            if onText then onText(ev.delta.text) end
          elseif ev.type == "error" and type(ev.error) == "table" then
            apiError = tostring(ev.error.message)
          end
        end
      end
    end
  end

  local status, result = Http.Request("POST", ai.url, headers, body, ai.timeoutMs, onChunk)
  if status == nil then return nil, result end
  if status ~= 200 then
    -- Not streamed: the body is a JSON error object
    local ok, err = pcall(json.decode, result)
    local msg = (ok and type(err) == "table" and type(err.error) == "table" and err.error.message) or result
    if status == 401 then ai.forgetKey() end                -- a wrong key is asked again next time
    return nil, "HTTP " .. status .. ": " .. tostring(msg)
  end
  if apiError then return nil, apiError end
  return table.concat(answer)
end

-- Context ----------------------------------------------------------------------------------------

-- Selection of the active editor, or its whole text if nothing is selected.
function ai.context()
  local h = Application.GetActiveEditor()
  if not h then return nil end
  local text = Editor.GetSelText(h)
  local isSel = text ~= ""
  if not isSel then text = Editor.GetText(h) end
  local name = Editor.GetFileName(h)
  if name == "" then name = "(unsaved file)" end
  return {
    hEditor = h,
    text    = text,
    isSel   = isSel,
    file    = name,
    kind    = Editor.GetContentType(h),     -- "ASM", "RES" or "TXT"
  }
end

ai.systemPrompt =
  "You are an assistant inside ADE, an IDE for MASM/UASM assembler with the ObjAsm object " ..
  "framework (Object, Method, OCall, ACall, SetObject, DefineVariable, invoke, xax/xbx/... " ..
  "registers that are 32 or 64 bit depending on the target). Be precise and concise."

return ai
