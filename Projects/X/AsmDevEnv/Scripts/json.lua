-- ================================================================================================
-- json.lua - Minimal JSON encoder and decoder for ADE scripts.
--   local json = require("json")
--   local s = json.encode({a = 1, b = {true, "x"}})
--   local t = json.decode(s)
-- Tables with consecutive integer keys 1..n are encoded as arrays, others as objects.
-- json.null stands for a JSON null where a value must be kept (e.g. inside arrays).
-- ================================================================================================

local json = {}
json.null = setmetatable({}, {__tostring = function() return "null" end})

-- Encoder ----------------------------------------------------------------------------------------

local escapes = {['"'] = '\\"', ['\\'] = '\\\\', ['\b'] = '\\b', ['\f'] = '\\f',
                 ['\n'] = '\\n', ['\r'] = '\\r', ['\t'] = '\\t'}

local function encodeString(s)
  return '"' .. s:gsub('[%c"\\]', function(c)
    return escapes[c] or string.format("\\u%04x", c:byte())
  end) .. '"'
end

local function isArray(t)
  local n = 0
  for k in pairs(t) do
    if type(k) ~= "number" or k <= 0 or k % 1 ~= 0 then return false end
    n = n + 1
  end
  for i = 1, n do
    if t[i] == nil then return false end
  end
  return true, n
end

local encodeValue

local function encodeTable(t, stack)
  if stack[t] then error("json.encode: circular reference") end
  stack[t] = true
  local parts = {}
  local array, n = isArray(t)
  if array and n > 0 then
    for i = 1, n do parts[#parts + 1] = encodeValue(t[i], stack) end
    stack[t] = nil
    return "[" .. table.concat(parts, ",") .. "]"
  end
  if array then                                      -- empty table
    stack[t] = nil
    return "{}"
  end
  local keys = {}
  for k in pairs(t) do keys[#keys + 1] = tostring(k) end
  table.sort(keys)                                   -- stable output
  for _, k in ipairs(keys) do
    local v = t[k]
    if v == nil then v = t[tonumber(k)] end
    parts[#parts + 1] = encodeString(k) .. ":" .. encodeValue(v, stack)
  end
  stack[t] = nil
  return "{" .. table.concat(parts, ",") .. "}"
end

encodeValue = function(v, stack)
  local tv = type(v)
  if v == nil or v == json.null then return "null"
  elseif tv == "boolean" then return v and "true" or "false"
  elseif tv == "number" then
    if v ~= v or v == math.huge or v == -math.huge then error("json.encode: invalid number") end
    if math.type(v) == "integer" then return tostring(v) end
    return string.format("%.17g", v)
  elseif tv == "string" then return encodeString(v)
  elseif tv == "table" then return encodeTable(v, stack)
  end
  error("json.encode: unsupported type " .. tv)
end

function json.encode(v)
  return encodeValue(v, {})
end

-- Decoder ----------------------------------------------------------------------------------------

local function decodeError(s, i, msg)
  error(string.format("json.decode: %s at position %d", msg, i))
end

local function skip(s, i)
  local _, e = s:find("^[ \n\r\t]*", i)
  return e + 1
end

local function utf8char(cp)
  return utf8.char(cp)
end

local decodeValue

local function decodeString(s, i)
  local out, j = {}, i + 1
  while true do
    local c = s:sub(j, j)
    if c == "" then decodeError(s, j, "unterminated string") end
    if c == '"' then return table.concat(out), j + 1 end
    if c == "\\" then
      local e = s:sub(j + 1, j + 1)
      local map = {b = "\b", f = "\f", n = "\n", r = "\r", t = "\t", ['"'] = '"', ["\\"] = "\\", ["/"] = "/"}
      if map[e] then
        out[#out + 1] = map[e]
        j = j + 2
      elseif e == "u" then
        local cp = tonumber(s:sub(j + 2, j + 5), 16)
        if not cp then decodeError(s, j, "invalid \\u escape") end
        j = j + 6
        if cp >= 0xD800 and cp <= 0xDBFF and s:sub(j, j + 1) == "\\u" then   -- surrogate pair
          local lo = tonumber(s:sub(j + 2, j + 5), 16)
          if lo and lo >= 0xDC00 and lo <= 0xDFFF then
            cp = 0x10000 + (cp - 0xD800) * 0x400 + (lo - 0xDC00)
            j = j + 6
          end
        end
        out[#out + 1] = utf8char(cp)
      else
        decodeError(s, j, "invalid escape")
      end
    else
      local k = s:find('["\\]', j)
      if not k then decodeError(s, j, "unterminated string") end
      out[#out + 1] = s:sub(j, k - 1)
      j = k
    end
  end
end

local function decodeArray(s, i)
  local t, n = {}, 0
  i = skip(s, i + 1)
  if s:sub(i, i) == "]" then return t, i + 1 end
  while true do
    local v
    v, i = decodeValue(s, i)
    n = n + 1
    t[n] = v
    i = skip(s, i)
    local c = s:sub(i, i)
    if c == "]" then return t, i + 1 end
    if c ~= "," then decodeError(s, i, "',' or ']' expected") end
    i = skip(s, i + 1)
  end
end

local function decodeObject(s, i)
  local t = {}
  i = skip(s, i + 1)
  if s:sub(i, i) == "}" then return t, i + 1 end
  while true do
    if s:sub(i, i) ~= '"' then decodeError(s, i, "key expected") end
    local k
    k, i = decodeString(s, i)
    i = skip(s, i)
    if s:sub(i, i) ~= ":" then decodeError(s, i, "':' expected") end
    i = skip(s, i + 1)
    local v
    v, i = decodeValue(s, i)
    t[k] = v
    i = skip(s, i)
    local c = s:sub(i, i)
    if c == "}" then return t, i + 1 end
    if c ~= "," then decodeError(s, i, "',' or '}' expected") end
    i = skip(s, i + 1)
  end
end

decodeValue = function(s, i)
  i = skip(s, i)
  local c = s:sub(i, i)
  if c == "{" then return decodeObject(s, i)
  elseif c == "[" then return decodeArray(s, i)
  elseif c == '"' then return decodeString(s, i)
  elseif s:sub(i, i + 3) == "true" then return true, i + 4
  elseif s:sub(i, i + 4) == "false" then return false, i + 5
  elseif s:sub(i, i + 3) == "null" then return json.null, i + 4
  end
  local num = s:match("^-?%d+%.?%d*[eE]?[-+]?%d*", i)
  if num and #num > 0 then
    local v = tonumber(num)
    if v == nil then decodeError(s, i, "invalid number") end
    return v, i + #num
  end
  decodeError(s, i, "unexpected character '" .. c .. "'")
end

function json.decode(s)
  local v, i = decodeValue(s, 1)
  i = skip(s, i)
  if i <= #s then decodeError(s, i, "trailing characters") end
  return v
end

return json
