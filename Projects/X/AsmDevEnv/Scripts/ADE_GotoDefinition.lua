-- Title:   ADE_GotoDefinition.lua
-- Purpose: Go to the definition of the selected word or of the word at the caret (like F12 / F2
--          in other IDEs). Bind it to a key in the project file, e.g. "Key":"F2".
-- Author:  G. Friedrich
-- Version: 1.0, November 2026
--
-- Search order:
--   1. Arguments, locals and @@labels of the proc / Method / macro around the caret.
--   2. The current file, the open editors (unsaved text) and the files of the solution.
--   3. The files they include (include, % include &IncPath&..., @Environ(OBJASM_PATH),
--      LoadObjects, MakeObjects), recursively. The Windows headers (Code\Inc\Windows) are skipped
--      unless SEARCH_WINDOWS_INC is true.
-- Recognized definitions:
--   Name proc / macro / struct / struc / union / record / typedef / equ / textequ / = / label,
--   Name: (code label), data (Name DWORD ?, Name RECT <>, ...), CStr/CStrW/... Name,
--   Object Name, Method Object.Name, DefineVariable/...Method/...Event/Embed inside Object,
--   struct members (with a qualifier, e.g. [xbx].RECT.left), proto/externdef (lowest rank).
-- Context: "Object.Name", "xbx::Object.Name" and "$Obj(Object).Name" restrict the search to that
--   object (or struct); "xsi.Name" inside a Method uses the object of that Method.
-- Several definitions: they are shown in a list (Application.ListBox), colored by kind. Older ADE
--   versions without ListBox: listed in the output window and a number is asked.
-- The previous position is pushed to %TEMP%\ADE_GotoDefinition.pos. ADE_GotoBack.lua returns.

local SEARCH_WINDOWS_INC = false      -- true: also search Code\Inc\Windows (slow, many files)
local MAX_FILES          = 3000       -- Upper limit of scanned files
local SCAN_EXT = { asm = true, inc = true, mac = true, ash = true }

local BUSY_DELAY         = 0.3        -- Seconds before the busy curtain is shown (no flash)

local TITLE   = "Go to definition"
local IDCHARS = "[%w_@%$%?]"          -- MASM identifier characters
local IDENT   = "[%a_@%$%?][%w_@%$%?]*"

-- ------------------------------------------------------------------------------------------------
-- Helpers

local function lower(s) return s and string.lower(s) or nil end

local function splitLines(text)
  local t = {}
  text = text:gsub("\r\n", "\n"):gsub("\r", "\n")
  for line in (text .. "\n"):gmatch("(.-)\n") do t[#t + 1] = line end
  return t
end

-- Remove the comment (";" outside of quotes)
local function stripComment(s)
  local q = nil
  for i = 1, #s do
    local c = s:sub(i, i)
    if q then
      if c == q then q = nil end
    elseif c == '"' or c == "'" then
      q = c
    elseif c == ";" then
      return s:sub(1, i - 1)
    end
  end
  return s
end

-- Byte position (1 based) => editor char index (0 based, UTF-16 code units)
local function byteToChar(s, pos, isUtf8)
  if not isUtf8 then return pos - 1 end               -- ANSI file: one byte = one char
  local ok, n = pcall(utf8.len, s, 1, pos - 1)
  if ok and n then return n end
  return pos - 1
end

-- Editor char index (0 based) => byte position (1 based)
local function charToByte(s, c)
  local ok, p = pcall(utf8.offset, s, c + 1)
  if ok and p then return p end
  return c + 1
end

local function fileDir(path) return path:match("^(.*)[\\/][^\\/]*$") or "" end

local function fileExists(path)
  local f = io.open(path, "rb")
  if f then f:close() return true end
  return false
end

local function normPath(p)
  p = p:gsub("/", "\\")
  -- Remove "\.\" and resolve "\..\"
  local parts, out = {}, {}
  for part in p:gmatch("[^\\]+") do parts[#parts + 1] = part end
  for _, part in ipairs(parts) do
    if part == ".." then
      if #out > 1 then table.remove(out) end
    elseif part ~= "." then
      out[#out + 1] = part
    end
  end
  local r = table.concat(out, "\\")
  if p:sub(1, 2) == "\\\\" then r = "\\\\" .. r end
  return r
end

local function findWordInLine(line, name)
  -- First occurrence of name as a whole word (case insensitive)
  local l, n = lower(line), lower(name)
  local start = 1
  while true do
    local s, e = l:find(n, start, true)
    if not s then return nil end
    local before = s > 1 and l:sub(s - 1, s - 1) or ""
    local after = l:sub(e + 1, e + 1)
    if not before:match(IDCHARS) and not after:match(IDCHARS) then return s end
    start = s + 1
  end
end

-- Busy curtain (Application.BusyStart/BusyStop), only for searches that take a while
local busy = false
local tStart = os.clock()
local function busyUpdate(text)
  if not Application.BusyStart then return end      -- Older ADE without the curtain
  if busy or os.clock() - tStart >= BUSY_DELAY then
    busy = true
    Application.BusyStart(text)
  end
end
local function busyStop()
  if busy then Application.BusyStop() busy = false end
end

-- ------------------------------------------------------------------------------------------------
-- ObjAsm paths

local OA = os.getenv("OBJASM_PATH") or ""
OA = OA:gsub("[\\/]$", "")
local PATHVARS = {
  oa_path    = OA .. "\\",
  incpath    = OA .. "\\Code\\Inc\\",
  libpath    = OA .. "\\Code\\Lib\\",
  objpath    = OA .. "\\Code\\Objects\\",
  macpath    = OA .. "\\Code\\Macros\\",
  compath    = OA .. "\\Code\\Inc\\COM\\",
  radpath    = OA .. "\\Code\\RadASM\\",
  objmempath = OA .. "\\Code\\ObjMem\\",
  respath    = OA .. "\\Resources\\",
}

local function resolveInclude(arg, baseDir)
  arg = arg:gsub("^%s+", ""):gsub("%s+$", "")
  arg = arg:gsub("^<(.*)>$", "%1"):gsub('^"(.*)"$', "%1")
  arg = arg:gsub("@Environ%(%s*([%w_]+)%s*%)", function(v) return os.getenv(v) or "" end)
  local unknown = false
  arg = arg:gsub("&([%w_$]+)&", function(v)
    local r = PATHVARS[lower(v)]
    if not r then unknown = true return "" end
    return r
  end)
  if unknown or arg == "" then return nil end
  arg = arg:gsub("\\\\", "\\")
  local ext = lower(arg:match("%.([%w]+)$") or "")
  if not SCAN_EXT[ext] then return nil end
  local cands = {}
  if arg:match("^%a:") or arg:match("^\\\\") then
    cands[1] = arg
  else
    cands[1] = baseDir .. "\\" .. arg
    if OA ~= "" then cands[2] = OA .. "\\Code\\Inc\\" .. arg end
  end
  for _, c in ipairs(cands) do
    c = normPath(c)
    if fileExists(c) then return c end
  end
  return nil
end

local function isWindowsInc(path)
  return lower(path):find("\\code\\inc\\windows\\", 1, true) ~= nil
end

-- ------------------------------------------------------------------------------------------------
-- Word at the caret and its qualifier

local REGS = { xsi = true, xdi = true, xbx = true, esi = true, edi = true, ebx = true,
               rsi = true, rdi = true, rbx = true, pself = true }

local hEdit = Application.GetActiveEditor()
if hEdit == nil then
  Application.MsgBox("There is no active editor.", TITLE, 16)
  return
end

local curFile = Editor.GetFileName(hEdit) or ""
local caretChar, caretLine = Editor.GetCaretPos(hEdit)
local curLines = splitLines(Editor.GetText(hEdit) or "")

local word, qualifier
local sel = Editor.GetSelText(hEdit) or ""
sel = sel:gsub("^%s+", ""):gsub("%s+$", "")
if sel ~= "" and not sel:find("[\r\n]") then
  -- "Object.Name" in the selection
  local q, n = sel:match("^(" .. IDENT .. ")%.(" .. IDENT .. ")$")
  if q then qualifier, word = q, n else word = sel:match("^(" .. IDENT .. ")$") end
end

local lineText = curLines[caretLine] or ""
if not word then
  local p = charToByte(lineText, caretChar)
  local s, e = p, p - 1
  while s > 1 and lineText:sub(s - 1, s - 1):match(IDCHARS) do s = s - 1 end
  while e < #lineText and lineText:sub(e + 1, e + 1):match(IDCHARS) do e = e + 1 end
  if e >= s then
    word = lineText:sub(s, e)
    -- Qualifier: identifier or $Obj(X) directly before a "."
    if s > 2 and lineText:sub(s - 1, s - 1) == "." then
      local prefix = lineText:sub(1, s - 2)
      qualifier = prefix:match("%$Obj%a*%(%s*(" .. IDENT .. ")%s*%)$")
                  or prefix:match("(" .. IDENT .. ")$")
    end
  end
end

if not word or word == "" then
  Application.MsgBox("Select a word or place the caret on it.", TITLE, 48)
  return
end
local wordL = lower(word)

-- ------------------------------------------------------------------------------------------------
-- 1. Context of the caret: proc / Method / macro around it

local hdrLine, hdrKind, ownerObj
for i = caretLine, 1, -1 do
  local s = stripComment(curLines[i] or "")
  if i < caretLine and (s:match("^%s*" .. IDENT .. "%s+[eE][nN][dD][pP]%f[^%w]")
                       or s:match("^%s*[mM]ethod[eE]nd%f[^%w]")
                       or s:match("^%s*[eE][nN][dD][mM]%f[^%w]")) then
    break                                            -- Caret is outside of a block
  end
  local obj = s:match("^%s*[mM]ethod%s+(" .. IDENT .. ")%." .. IDENT)
  if obj then hdrLine, hdrKind, ownerObj = i, "method", obj break end
  if s:match("^%s*" .. IDENT .. "%s+[pP][rR][oO][cC]%f[^%w]") then hdrLine, hdrKind = i, "proc" break end
  if s:match("^%s*" .. IDENT .. "%s+[mM][aA][cC][rR][oO]%f[^%w]") then hdrLine, hdrKind = i, "macro" break end
end

-- "xsi.Name", "pSelf.Name" inside a Method => the Method's object
if qualifier and REGS[lower(qualifier)] then qualifier = ownerObj end
local qualL = lower(qualifier)

local results = {}
local seen = {}
local varTypes = {}                                  -- Arguments/locals: name => type

-- Type of an argument or local ("x:DWORD", "p:ptr RECT", "o:$Obj(Editor)", "a[8]:CHR")
local function noteType(item)
  local name, typ = item:match("^%s*(" .. IDENT .. ")[^:]*:%s*(.-)%s*$")
  if not name then return end
  local t = typ:match("^%$Obj%a*%(%s*(" .. IDENT .. ")%s*%)")
  if not t then
    local a, b = typ:match("^(" .. IDENT .. ")%s+(" .. IDENT .. ")")
    if a and lower(a) == "ptr" then t = b else t = typ:match("^(" .. IDENT .. ")") end
  end
  if t then varTypes[lower(name)] = lower(t) end
end

local function addResult(file, line, col, text, score, isUtf8, lineStr, kind, owner)
  local key = lower(file) .. "|" .. line
  if seen[key] then
    if seen[key].score < score then seen[key].score = score end
    return
  end
  local r = { file = file, line = line, text = text, score = score, kind = kind or "",
              owner = owner or "",
              char = byteToChar(lineStr, col, isUtf8),
              len = isUtf8 and (utf8.len(word) or #word) or #word }
  seen[key] = r
  results[#results + 1] = r
end

local function localResult(lineNo, kind)
  local l = curLines[lineNo]
  local col = findWordInLine(stripComment(l), word)
  if col then
    addResult(curFile, lineNo, col, l, 1000, true, l, kind)
    return true
  end
  return false
end

if hdrLine then
  -- Header (with continuation lines) => arguments
  local hdr, last = "", hdrLine
  repeat
    local s = stripComment(curLines[last] or "")
    local cont = s:match("\\%s*$")
    hdr = hdr .. s:gsub("\\%s*$", " ")
    if cont then last = last + 1 end
  until not cont or last > #curLines
  local params = hdr
  if hdrKind == "method" then
    params = hdr:gsub("^%s*[mM]ethod%s+" .. IDENT .. "%." .. IDENT .. "%s*,?", "")
    params = params:gsub("^%s*[uU][sS][eE][sS]%s+[^,]*,?", "")
  elseif hdrKind == "proc" then
    params = hdr:gsub("^%s*" .. IDENT .. "%s+[pP][rR][oO][cC]", "")
    params = params:gsub("^%s*[uU][sS][eE][sS]%s+[%w%s]-%f[%w](" .. IDENT .. "%s*:)", "%1")
  else
    params = hdr:gsub("^%s*" .. IDENT .. "%s+[mM][aA][cC][rR][oO]", "")
  end
  local found = false
  local canLocal = (qualifier == nil)                -- "X.Name" is never an argument or local
  for item in (params .. ","):gmatch("([^,]*),") do
    noteType(item)
    local name = item:match("^%s*(" .. IDENT .. ")%s*:") or
                 (hdrKind == "macro" and item:match("^%s*(" .. IDENT .. ")%s*$"))
    if canLocal and not found and name and lower(name) == wordL then
      for i = hdrLine, last do if localResult(i, "Argument") then found = true break end end
    end
  end

  -- Locals: the "local" lines after the header (always read for their types)
  local i = last + 1
  while i <= #curLines do
    local s = stripComment(curLines[i])
    if s:match("^%s*$") or s:match("^%s*ANNOTATION") then
      i = i + 1
    elseif s:match("^%s*[lL][oO][cC][aA][lL]%s") then
      local j = i
      local txt = s
      while txt:match("\\%s*$") and j < #curLines do
        j = j + 1
        txt = txt:gsub("\\%s*$", " ") .. stripComment(curLines[j])
      end
      txt = txt:gsub("^%s*[lL][oO][cC][aA][lL]%s+", "")
      for item in (txt .. ","):gmatch("([^,]*),") do
        noteType(item)
        local name = item:match("^%s*(" .. IDENT .. ")")
        if canLocal and not found and name and lower(name) == wordL then
          for k = i, j do if localResult(k, "Local") then found = true break end end
        end
      end
      i = j + 1
    else
      break                                          -- First code line
    end
  end

  -- @@labels inside the block
  if not found and not qualifier and word:sub(1, 2) == "@@" then
    local i = hdrLine
    while i <= #curLines do
      local s = stripComment(curLines[i])
      if i > hdrLine and (s:match("%f[%w][eE][nN][dD][pP]%f[^%w]") or s:match("^%s*[mM]ethod[eE]nd")
                          or s:match("^%s*[eE][nN][dD][mM]%f[^%w]")) then break end
      local lbl = s:match("^%s*(" .. IDENT .. ")%s*:")
      if lbl and lower(lbl) == wordL then localResult(i, "Label") found = true break end
      i = i + 1
    end
  end
end

-- "Item.hItem" with "local Item:TVITEM" => qualifier TVITEM
if qualL and varTypes[qualL] then qualL = varTypes[qualL] end

-- ------------------------------------------------------------------------------------------------
-- 2./3. Scan files

local DATATYPES = { db=1, dw=1, dd=1, df=1, dq=1, dt=1, byte=1, sbyte=1, word=1, sword=1,
  dword=1, sdword=1, fword=1, qword=1, sqword=1, tbyte=1, oword=1, real4=1, real8=1, real10=1,
  xmmword=1, ymmword=1, zmmword=1 }
local DIRECTIVES = { proc=60, macro=60, struct=60, struc=60, union=60, record=60, typedef=60,
  equ=60, textequ=60, label=60, catstr=60, substr=60, sizestr=60, instr=60, segment=40,
  proto=20, externdef=20 }
local DIRKIND = { proc="Procedure", macro="Macro", struct="Struct", struc="Struct", union="Union",
  record="Record", typedef="Type", equ="Equate", textequ="Equate", catstr="Equate", substr="Equate",
  sizestr="Equate", instr="Equate", label="Label", segment="Segment", proto="Prototype",
  externdef="External" }
-- Text colors of the kinds in the list (0xRRGGBB)
local KINDCOLOR = { Method=0x0050B0, ["Method decl."]=0x3070C0, Event=0x3070C0, Object=0x0070C0,
  Procedure=0x007000, Macro=0x8000A0, Struct=0x905000, Union=0x905000, Record=0x905000,
  Type=0x905000, Member=0xA06020, Equate=0xC05000, Data=0x404040, Variable=0x404040,
  Embedded=0x404040, String=0x806000, Label=0x606060, Argument=0x008080, Local=0x008080,
  Prototype=0x909090, External=0x909090, Segment=0x909090 }
local OBJDECL = { definevariable=1, staticmethod=1, virtualmethod=1, dynamicmethod=1,
  interfacemethod=1, redefinemethod=1, virtualabstract=1, dynamicabstract=1, staticevent=1,
  virtualevent=1, dynamicevent=1, embed=1, privatemethod=1 }

local scanned, queue, fileCount = {}, {}, 0

local function enqueue(path, text, isUtf8)
  local key = lower(path)
  if scanned[key] then return end
  if not text and isWindowsInc(path) and not SEARCH_WINDOWS_INC then return end
  scanned[key] = true
  queue[#queue + 1] = { path = path, text = text, utf8 = isUtf8 }
end

local function scanFile(entry)
  local text = entry.text
  if not text then
    local f = io.open(entry.path, "rb")
    if not f then return end
    text = f:read("a")
    f:close()
  end
  fileCount = fileCount + 1
  local lines = splitLines(text)
  local dir = fileDir(entry.path)
  local curObj, curStruct, curObjName, curStructName
  for i, raw in ipairs(lines) do
    local s = stripComment(raw)
    local t1, t2, rest = s:match("^%s*(" .. IDENT .. ")%s*([^%s,]*)%s*(.*)$")
    if t1 then
      local t1L, t2L = lower(t1), lower(t2)

      -- Object / struct context
      if t1L == "object" then
        curObjName = t2:match("^(" .. IDENT .. ")") or ""
        curObj = lower(curObjName)
      elseif t1L == "objectend" then curObj = nil
      elseif t2L == "struct" or t2L == "struc" or t2L == "union" then
        if not curStruct then curStruct, curStructName = t1L, t1 end
      elseif t2L == "ends" and curStruct == t1L then curStruct = nil
      end

      -- Definitions
      if t1L == wordL then
        local score, kind, owner
        local col = findWordInLine(s, word)
        if DIRECTIVES[t2L] then
          score = DIRECTIVES[t2L]
          kind = DIRKIND[t2L] or t2
          if curStruct and curStruct ~= t1L and t2L ~= "struct" and t2L ~= "struc" then score = nil end
        elseif t2:sub(1, 1) == "=" and t2:sub(2, 2) ~= "=" then
          score, kind = 60, "Equate"
        elseif t2 == ":" or t2 == "::" then
          score, kind = 55, "Label"                    -- Code label
          if word:sub(1, 2) == "@@" then score = 5 end   -- Other proc's @@label
        elseif DATATYPES[t2L] then
          score, kind = 50, "Data"
        elseif t2 ~= "" and t2:match("^" .. IDENT .. "$") and
               (rest:match("^[%?{<\"'%d%-]") or lower(rest):find("dup", 1, true)) then
          score, kind = 50, "Data"                     -- Name TYPE value
        end
        if score and curStruct and curStruct ~= t1L then
          -- Member of a struct
          score = (qualL == curStruct) and 75 or 25
          kind, owner = "Member", curStructName
        elseif score and qualL and curObj == nil then
          score = score - 20                           -- A qualifier was given, plain symbol
        end
        if score and col then addResult(entry.path, i, col, raw, score, entry.utf8, raw, kind, owner) end

      elseif OBJDECL[t1L] then
        local n = t2:match("^(" .. IDENT .. ")")
        if n and lower(n) == wordL and curObj then
          local score = (qualL == nil) and 50 or ((qualL == curObj) and 80 or 10)
          local col = findWordInLine(s, word)
          local kind = (t1L == "definevariable" and "Variable") or (t1L == "embed" and "Embedded")
                       or (t1L:find("event", 1, true) and "Event") or "Method decl."
          if col then addResult(entry.path, i, col, raw, score, entry.utf8, raw, kind, curObjName) end
        end

      elseif t1L == "method" then
        local o, n = t2:match("^(" .. IDENT .. ")%.(" .. IDENT .. ")")
        if n and lower(n) == wordL then
          local score = (qualL == nil) and 70 or ((qualL == lower(o)) and 90 or 15)
          local col = s:find("." .. n, 1, true)
          if col then addResult(entry.path, i, col + 1, raw, score, entry.utf8, raw, "Method", o) end
        end

      elseif t1L == "object" then
        local n = t2:match("^(" .. IDENT .. ")")
        if n and lower(n) == wordL then
          local col = findWordInLine(s, word)
          if col then addResult(entry.path, i, col, raw, qualL and 30 or 65, entry.utf8, raw, "Object") end
        end

      elseif t1L:match("^%a*str%a*$") and t1L:find("str", 1, true) then
        -- CStr / CStrA / CStrW / TStr ... Name, "text"
        local n = t2:match("^(" .. IDENT .. ")")
        if n and lower(n) == wordL then
          local col = findWordInLine(s, word)
          if col then addResult(entry.path, i, col, raw, 50, entry.utf8, raw, "String") end
        end

      elseif t1L == "externdef" or t1L == "extern" or t1L == "extrn" then
        local n = t2:match("^(" .. IDENT .. ")")
        if n and lower(n) == wordL then
          local col = findWordInLine(s, word)
          if col then addResult(entry.path, i, col, raw, 20, entry.utf8, raw, "External") end
        end
      end
    end

    -- Includes
    local inc = s:match("^%s*%%?%s*[iI][nN][cC][lL][uU][dD][eE]%s+(.-)%s*$")
    if inc then
      local p = resolveInclude(inc, dir)
      if p then enqueue(p, nil, false) end
    end
    local objs = s:match("^%s*[lL][oO][aA][dD][oO][bB][jJ][eE][cC][tT][sS]%s+(.-)%s*$")
              or s:match("^%s*[mM][aA][kK][eE][oO][bB][jJ][eE][cC][tT][sS]%s+(.-)%s*$")
    if objs and OA ~= "" then
      for o in objs:gmatch("[^,%s]+") do
        local p = normPath(PATHVARS.objpath .. o .. ".inc")
        if fileExists(p) then enqueue(p, nil, false) end
      end
    end
  end
end

local function localFound()
  for _, r in ipairs(results) do if r.score >= 1000 then return true end end
  return false
end

if not localFound() then
  -- Current file and open editors: their text in the editor (may be unsaved)
  if curFile ~= "" then enqueue(curFile, table.concat(curLines, "\n"), true) end
  for _, h in ipairs(Application.GetEditors() or {}) do
    local fn = Editor.GetFileName(h) or ""
    if fn ~= "" and h ~= hEdit then
      local ext = lower(fn:match("%.([%w]+)$") or "")
      if SCAN_EXT[ext] then enqueue(fn, Editor.GetText(h) or "", true) end
    end
  end
  -- Files of the solution
  for _, fn in ipairs(Application.GetSolutionFiles() or {}) do
    local ext = lower(fn:match("%.([%w]+)$") or "")
    if SCAN_EXT[ext] and fileExists(fn) then enqueue(fn, nil, false) end
  end
  -- Scan the queue (includes are appended while scanning)
  local qi = 1
  local what = qualifier and (qualifier .. "." .. word) or word
  while qi <= #queue and fileCount < MAX_FILES do
    if qi % 25 == 1 then
      busyUpdate("Searching '" .. what .. "'... " .. fileCount .. " files")
    end
    scanFile(queue[qi])
    qi = qi + 1
  end
end
busyStop()                                           -- Before any message, list or jump

-- ------------------------------------------------------------------------------------------------
-- Result

if #results == 0 then
  local what = qualifier and (qualifier .. "." .. word) or word
  Application.MsgBox("No definition of '" .. what .. "' found.\n\n(" .. fileCount ..
                     " files searched)", TITLE, 64)
  return
end

-- Same file first among equal scores
for _, r in ipairs(results) do
  if lower(r.file) == lower(curFile) then r.score = r.score + 1 end
end
table.sort(results, function(a, b)
  if a.score ~= b.score then return a.score > b.score end
  if a.file ~= b.file then return lower(a.file) < lower(b.file) end
  return a.line < b.line
end)

local target = results[1]
if #results > 1 and results[2].score == results[1].score then
  -- Several equal candidates: list them and ask
  local list = {}
  for i, r in ipairs(results) do
    if i > 50 then break end
    list[#list + 1] = r
  end
  local what = (qualifier and (qualifier .. ".") or "") .. word
  local function oneLine(txt)
    txt = stripComment(txt):gsub("%s+", " "):gsub("^ ", ""):gsub(" $", "")
    return (txt:gsub(" ,", ","))
  end
  if Application.ListBox then
    -- Dialog: one row per definition, colored by kind
    local rows, colors = {}, {}
    for i, r in ipairs(list) do
      rows[i] = { i, r.kind, r.owner, r.file:match("([^\\]+)$") or r.file, r.line,
                  oneLine(r.text), fileDir(r.file) }
      colors[i] = KINDCOLOR[r.kind] or 0x000000
    end
    local n = Application.ListBox(TITLE .. ": " .. what,
                { "#", "Kind", "Object", "File", "Line", "Definition", "Folder" }, rows, colors)
    if n == nil then return end
    target = list[n]
  else
    -- Older ADE: aligned columns in the output window and a number to type
    local rows, w, tw = {}, 0, 0
    for i, r in ipairs(list) do
      local name = (r.file:match("([^\\]+)$") or r.file) .. "(" .. r.line .. ")"
      rows[i] = { name = name, txt = oneLine(r.text), dir = fileDir(r.file) }
      if #name > w then w = #name end
      if #rows[i].txt > tw then tw = #rows[i].txt end
    end
    if tw > 60 then tw = 60 end
    Application.OutputClear()
    Application.OutputLn("Definitions of '" .. what .. "':")
    Application.OutputLn("")
    for i, r in ipairs(rows) do
      local txt = #r.txt > tw and (r.txt:sub(1, tw - 3) .. "...") or r.txt
      Application.OutputLn(string.format("%2d  %-" .. w .. "s  %-" .. tw .. "s  %s", i, r.name, txt, r.dir))
    end
    local ans = Application.InpBox(#list .. " definitions found (see the output window).\n" ..
                                   "Number to go to (1-" .. #list .. "):", TITLE)
    if ans == nil then return end
    local n = tonumber(ans)
    if not n or n < 1 or n > #list then return end
    target = list[math.floor(n)]
  end
end

-- Push the current position for ADE_GotoBack.lua
local posFile = (os.getenv("TEMP") or ".") .. "\\ADE_GotoDefinition.pos"
if curFile ~= "" then
  local stack = {}
  local f = io.open(posFile, "rb")
  if f then
    for l in f:lines() do if l ~= "" then stack[#stack + 1] = l end end
    f:close()
  end
  stack[#stack + 1] = curFile .. "|" .. caretLine .. "|" .. caretChar
  while #stack > 30 do table.remove(stack, 1) end
  f = io.open(posFile, "wb")
  if f then f:write(table.concat(stack, "\r\n"), "\r\n") f:close() end
end

-- Go there and select the name
local h
if target.file == "" or lower(target.file) == lower(curFile) then
  h = hEdit                                          -- Same file (also an unsaved new one)
  Editor.GotoLine(h, target.line, target.char)
else
  h = Application.OpenFile(target.file, target.line, target.char)
end
if h ~= nil then
  Editor.SelSet(h, target.char, target.line, target.char + target.len, target.line)
else
  Application.MsgBox("The file\n" .. target.file .. "\ncan not be opened.", TITLE, 16)
end
