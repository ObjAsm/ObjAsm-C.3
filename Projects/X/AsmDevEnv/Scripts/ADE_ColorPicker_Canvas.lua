-- Title: ADE_ColorPicker_Canvas.lua
-- Purpose: Color picker in an ADE canvas window. Canvas version of ADE_ColorPicker.lua (no PowerShell).
--          - Saturation/value square and hue bar (drag, mouse wheel on the hue bar)
--          - RGB, HSV and hex input fields (Enter or leaving the field applies the value)
--          - New/old preview (click "Old" to go back), 16 standard and 16 recent colors
--          - Eyedropper: "Pick" button or F2, an 11 x 11 magnifier follows the mouse,
--            click takes the color, Esc cancels
--          - Copy formats: #RRGGBB, RGB(r, g, b), COLORREF and RGBQUAD in MASM notation,
--            ADE.ini (RRR:GGG:BBB), HSL and floats. Double click a format or use its button.
--          - The start color is taken from the editor selection when it is a color, e.g.
--            #1E90FF, 1E90FF, 0FF901Eh (COLORREF), 0x00FF901E, 030:144:255, RGB(30,144,255), 30,144,255
--          Recent colors are kept in %APPDATA%\ADE_ColorPicker.txt (shared with ADE_ColorPicker.lua).
--          The canvas is modal: ADE waits until it is closed.
-- Author: G. Friedrich
-- Version 1.0, November 2026

local TITLE = "Color Picker"
local WND_W, WND_H = 600, 552

-- Layout (96 DPI units)
local SV_X, SV_Y, SV_S = 12, 12, 256                    -- Saturation/value square
local SV_RES = 128                                      -- Pixels computed per side
local HUE_X, HUE_Y, HUE_W, HUE_H = 278, 12, 24, 256
local PRV_X, PRV_Y, PRV_W, PRV_H = 316, 12, 66, 56      -- New, Old at PRV_X + PRV_W
local MAG_X, MAG_Y, MAG_S, MAG_N = 512, 186, 77, 11     -- Magnifier, MAG_N x MAG_N screen pixels
local SW_X, SW_STEP, SW_S = 316, 24, 20                 -- Swatches
local STD_Y, REC_Y = 186, 256
local FMT_Y = 320                                       -- First format row
local FMT_STEP = 26

local C_BACK   = 0xF0F0F0
local C_TEXT   = 0x000000
local C_FRAME  = 0x808080
local C_BTN    = 0xE1E1E1
local C_BTNHOT = 0xE5F1FB
local C_BTNHB  = 0x0078D7
local C_STATUS = 0x006400

local STD = { 0xFFFFFF, 0xC0C0C0, 0x808080, 0x000000, 0xFF0000, 0x800000, 0xFFFF00, 0x808000,
              0x00FF00, 0x008000, 0x00FFFF, 0x008080, 0x0000FF, 0x000080, 0xFF00FF, 0x800080 }

local FMT_NAMES = { "#RRGGBB", "RGB()", "COLORREF (MASM)", "RGBQUAD (MASM)", "ADE.ini", "HSL", "Float" }

-- ---------------------------------------------------------------------------------------------------
-- Color math

local function Clamp(v, lo, hi)
  if v < lo then return lo elseif v > hi then return hi end
  return v
end

local function Round(v) return math.floor(v + 0.5) end

local function HsvToRgb(h, s, v)                        -- h 0..360, s, v 0..1
  local c = v * s
  local hp = (h % 360) / 60
  local x = c * (1 - math.abs(hp % 2 - 1))
  local r, g, b = 0, 0, 0
  if hp < 1 then r, g, b = c, x, 0
  elseif hp < 2 then r, g, b = x, c, 0
  elseif hp < 3 then r, g, b = 0, c, x
  elseif hp < 4 then r, g, b = 0, x, c
  elseif hp < 5 then r, g, b = x, 0, c
  else r, g, b = c, 0, x end
  local m = v - c
  return Round((r + m) * 255), Round((g + m) * 255), Round((b + m) * 255)
end

local function RgbToHsv(r, g, b)
  local rf, gf, bf = r / 255, g / 255, b / 255
  local mx = math.max(rf, gf, bf)
  local mn = math.min(rf, gf, bf)
  local d = mx - mn
  local h = 0
  if d > 0 then
    if mx == rf then h = 60 * (((gf - bf) / d) % 6)
    elseif mx == gf then h = 60 * ((bf - rf) / d + 2)
    else h = 60 * ((rf - gf) / d + 4) end
  end
  if h < 0 then h = h + 360 end
  local s = (mx > 0) and (d / mx) or 0
  return h, s, mx
end

local function RgbToHsl(r, g, b)
  local rf, gf, bf = r / 255, g / 255, b / 255
  local mx = math.max(rf, gf, bf)
  local mn = math.min(rf, gf, bf)
  local l = (mx + mn) / 2
  local d = mx - mn
  local s = (d == 0) and 0 or d / (1 - math.abs(2 * l - 1))
  local h = RgbToHsv(r, g, b)
  return h, s, l
end

local function MasmHex(v)                               -- 0FF901Eh: leading digit for MASM
  local t = string.format("%06Xh", v)
  if t:match("^[A-F]") then t = "0" .. t end
  return t
end

local function ParseColor(s)
  s = s:gsub("^%s+", ""):gsub("%s+$", "")
  local function ok(r, g, b)
    r, g, b = tonumber(r), tonumber(g), tonumber(b)
    if r and g and b and r <= 255 and g <= 255 and b <= 255 then return r, g, b end
  end
  local function colorref(v)                            -- 00BBGGRR
    v = tonumber(v, 16)
    if v and v <= 0xFFFFFF then return v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF end
  end
  local a, b, c = s:match("^(%d+)%s*:%s*(%d+)%s*:%s*(%d+)$")                       -- 030:144:255
  if a then return ok(a, b, c) end
  a, b, c = s:match("^[Rr][Gg][Bb]%s*%(%s*(%d+)%s*,%s*(%d+)%s*,%s*(%d+)%s*%)$")      -- RGB(30,144,255)
  if a then return ok(a, b, c) end
  a, b, c = s:match("^(%d+)%s*,%s*(%d+)%s*,%s*(%d+)$")                             -- 30,144,255
  if a then return ok(a, b, c) end
  local x = s:match("^#?(%x%x%x%x%x%x)$")                                           -- #1E90FF
  if x then return tonumber(x:sub(1, 2), 16), tonumber(x:sub(3, 4), 16), tonumber(x:sub(5, 6), 16) end
  x = s:match("^0[xX](%x+)$")                                                       -- 0x00FF901E
  if x then return colorref(x) end
  x = s:match("^(%x+)[hH]$")                                                        -- 0FF901Eh
  if x then return colorref(x) end
end

-- ---------------------------------------------------------------------------------------------------
-- State

local H, S, V = 0, 0, 0
local R, G, B = 0, 0, 0
local OldRgb = 0
local Picking = false
local PrePick = nil                                     -- {h, s, v} before picking
local PickRgb, PickX, PickY = 0, 0, 0
local Drag = nil                                        -- "sv" or "hue"
local HotBtn = nil
local Status = ""
local SvCacheHue = nil
local SvPixels = {}
local HuePixels = {}

local function Rgb() return (R << 16) | (G << 8) | B end
local function HexText() return string.format("%06X", Rgb()) end

-- Recent colors
local RECENT_FILE = (os.getenv("APPDATA") or ".") .. "\\ADE_ColorPicker.txt"
local Recent = {}
do
  local f = io.open(RECENT_FILE, "r")
  if f then
    for sLine in f:lines() do
      local l = sLine:gsub("%s+$", "")
      if l:match("^%x%x%x%x%x%x$") and #Recent < 16 then Recent[#Recent + 1] = tonumber(l, 16) end
    end
    f:close()
  end
end

local function SaveRecent()
  local f = io.open(RECENT_FILE, "w")
  if f then
    for _, c in ipairs(Recent) do f:write(string.format("%06X\n", c)) end
    f:close()
  end
end

local function AddRecent()
  local c = Rgb()
  for i = #Recent, 1, -1 do
    if Recent[i] == c then table.remove(Recent, i) end
  end
  table.insert(Recent, 1, c)
  while #Recent > 16 do table.remove(Recent) end
  SaveRecent()
end

local function Formats()
  local h, s, l = RgbToHsl(R, G, B)
  return {
    "#" .. HexText(),
    string.format("RGB(%d, %d, %d)", R, G, B),
    MasmHex((B << 16) | (G << 8) | R),
    MasmHex((R << 16) | (G << 8) | B),
    string.format("%03d:%03d:%03d", R, G, B),
    string.format("hsl(%d, %d%%, %d%%)", Round(h), Round(s * 100), Round(l * 100)),
    string.format("%.3f, %.3f, %.3f", R / 255, G / 255, B / 255) }
end

-- Setters
local function SetHsv(h, s, v)
  H, S, V = Clamp(h, 0, 359.999), Clamp(s, 0, 1), Clamp(v, 0, 1)
  R, G, B = HsvToRgb(H, S, V)
end

local function SetRgb(r, g, b)
  R, G, B = Clamp(r, 0, 255), Clamp(g, 0, 255), Clamp(b, 0, 255)
  local h, s, v = RgbToHsv(R, G, B)
  if s > 0 then H = h end                               -- Keep the hue for grays
  S, V = s, v
end

local function SetRgbValue(c) SetRgb((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF) end

-- ---------------------------------------------------------------------------------------------------
-- Controls

local Ed = {}                                           -- Edit field IDs
local Buttons = {}                                      -- {id, x, y, w, h, text}

local function AddButton(id, x, y, w, h, text)
  Buttons[#Buttons + 1] = { id = id, x = x, y = y, w = w, h = h, text = text }
end

local function Inside(x, y, rx, ry, rw, rh)
  return x >= rx and y >= ry and x < rx + rw and y < ry + rh
end

local function ButtonAt(x, y)
  for _, b in ipairs(Buttons) do
    if Inside(x, y, b.x, b.y, b.w, b.h) then return b.id end
  end
end

local function UpdateEdits(skip)
  local h = Round(H) % 360
  local vals = { r = R, g = G, b = B, h = h, s = Round(S * 100), v = Round(V * 100), hex = HexText() }
  for k, id in pairs(Ed) do
    if k ~= skip then Canvas.SetText(id, tostring(vals[k])) end
  end
end

-- ---------------------------------------------------------------------------------------------------
-- Drawing

local function BuildHue()
  for i = 0, HUE_H - 1 do
    local r, g, b = HsvToRgb(360 * i / HUE_H, 1, 1)
    HuePixels[i + 1] = (r << 16) | (g << 8) | b
  end
end

local function BuildSv()
  if SvCacheHue == H then return end
  SvCacheHue = H
  local hr, hg, hb = HsvToRgb(H, 1, 1)
  local n = SV_RES - 1
  local k = 1
  for y = 0, n do
    local v = 1 - y / n
    for x = 0, n do
      local s = x / n
      local r = Round(v * (255 - s * (255 - hr)))
      local g = Round(v * (255 - s * (255 - hg)))
      local b = Round(v * (255 - s * (255 - hb)))
      SvPixels[k] = (r << 16) | (g << 8) | b
      k = k + 1
    end
  end
end

local function Contrast(c)                              -- Black or white for text/marks on c
  local r, g, b = (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF
  return (r * 299 + g * 587 + b * 114 > 128000) and 0x000000 or 0xFFFFFF
end

local function DrawButton(b)
  local hot = (HotBtn == b.id)
  local text = b.text
  if b.id == "pick" and Picking then text = "Picking..." end
  Canvas.FillRect(b.x, b.y, b.w, b.h, hot and C_BTNHOT or C_BTN)
  Canvas.Rect(b.x, b.y, b.w, b.h, hot and C_BTNHB or 0xADADAD)
  Canvas.Text(b.x, b.y, b.w, b.h, text, C_TEXT, "c")
end

local function DrawSwatch(x, y, c)
  if c then
    Canvas.FillRect(x, y, SW_S, SW_S, c)
    Canvas.Rect(x, y, SW_S, SW_S, C_FRAME)
  else
    Canvas.Rect(x, y, SW_S, SW_S, 0xD0D0D0)
  end
end

local function DrawMagnifier()
  Canvas.FillRect(MAG_X - 1, MAG_Y - 1, MAG_S + 2, MAG_S + 2, C_FRAME)
  if Picking then
    local half = MAG_N // 2
    Canvas.Screen(PickX - half, PickY - half, MAG_N, MAG_N, MAG_X, MAG_Y, MAG_S, MAG_S)
    local cell = MAG_S / MAG_N
    local cx = MAG_X + Round(half * cell)
    Canvas.Rect(cx, cx - MAG_X + MAG_Y, Round(cell) + 1, Round(cell) + 1, Contrast(PickRgb))
  else
    Canvas.FillRect(MAG_X, MAG_Y, MAG_S, MAG_S, 0xFFFFFF)
    Canvas.Font("Segoe UI", 11)
    Canvas.Text(MAG_X, MAG_Y, MAG_S, MAG_S, "F2", C_FRAME, "c")
  end
end

local function Draw()
  BuildSv()
  Canvas.Clear(C_BACK)

  -- Saturation/value square with marker
  Canvas.Pixels(SV_X, SV_Y, SV_S, SV_S, SvPixels, SV_RES, SV_RES)
  Canvas.Rect(SV_X - 1, SV_Y - 1, SV_S + 2, SV_S + 2, C_FRAME)
  local mx = SV_X + Round(S * (SV_S - 1))
  local my = SV_Y + Round((1 - V) * (SV_S - 1))
  Canvas.Ellipse(mx - 6, my - 6, 13, 13, Contrast(Rgb()), nil, 2)

  -- Hue bar with marker
  Canvas.Pixels(HUE_X, HUE_Y, HUE_W, HUE_H, HuePixels, 1, HUE_H)
  Canvas.Rect(HUE_X - 1, HUE_Y - 1, HUE_W + 2, HUE_H + 2, C_FRAME)
  local hy = HUE_Y + Round(H / 360 * (HUE_H - 1))
  Canvas.FillRect(HUE_X - 4, hy - 1, HUE_W + 8, 3, 0x000000)
  Canvas.FillRect(HUE_X - 3, hy, HUE_W + 6, 1, 0xFFFFFF)

  -- Preview
  Canvas.Font("Segoe UI", 12)
  local cur = Picking and PickRgb or Rgb()
  Canvas.FillRect(PRV_X, PRV_Y, PRV_W, PRV_H, cur)
  Canvas.FillRect(PRV_X + PRV_W, PRV_Y, PRV_W, PRV_H, OldRgb)
  Canvas.Rect(PRV_X, PRV_Y, 2 * PRV_W, PRV_H, C_FRAME)
  Canvas.Text(PRV_X, PRV_Y, PRV_W, PRV_H, "New", Contrast(cur), "c")
  Canvas.Text(PRV_X + PRV_W, PRV_Y, PRV_W, PRV_H, "Old", Contrast(OldRgb), "c")

  -- Field labels
  Canvas.Text(316, 82, 16, 22, "R", C_TEXT)
  Canvas.Text(316, 108, 16, 22, "G", C_TEXT)
  Canvas.Text(316, 134, 16, 22, "B", C_TEXT)
  Canvas.Text(398, 82, 16, 22, "H", C_TEXT)
  Canvas.Text(398, 108, 16, 22, "S", C_TEXT)
  Canvas.Text(398, 134, 16, 22, "V", C_TEXT)
  Canvas.Text(480, 82, 40, 22, "Hex", C_TEXT)
  Canvas.Text(452, 108, 16, 22, "\u{B0}", C_TEXT)
  Canvas.Text(452, 134, 16, 22, "%", C_TEXT)

  -- Swatches
  Canvas.Text(SW_X, STD_Y - 20, 190, 18, "Standard colors", C_TEXT)
  for i = 0, 15 do
    DrawSwatch(SW_X + (i % 8) * SW_STEP, STD_Y + (i // 8) * SW_STEP, STD[i + 1])
  end
  Canvas.Text(SW_X, REC_Y - 20, 190, 18, "Recent colors", C_TEXT)
  for i = 0, 15 do
    DrawSwatch(SW_X + (i % 8) * SW_STEP, REC_Y + (i // 8) * SW_STEP, Recent[i + 1])
  end

  -- Magnifier
  Canvas.Font("Segoe UI", 12)
  Canvas.Text(MAG_X, MAG_Y - 20, 80, 18, "Magnifier", C_TEXT)
  DrawMagnifier()
  Canvas.Font("Segoe UI", 12)
  if Picking then
    Canvas.Text(MAG_X - 4, MAG_Y + MAG_S + 4, 90, 18, string.format("#%06X", PickRgb), C_TEXT, "c")
    Canvas.Text(MAG_X - 4, MAG_Y + MAG_S + 20, 90, 18, string.format("%d, %d", PickX, PickY), C_FRAME, "c")
  end

  -- Formats
  Canvas.Text(12, FMT_Y - 22, 200, 18, "Copy as", C_TEXT)
  local f = Formats()
  for i, name in ipairs(FMT_NAMES) do
    local y = FMT_Y + (i - 1) * FMT_STEP
    Canvas.Text(12, y, 140, 22, name, C_TEXT)
    Canvas.FillRect(156, y, 340, 22, 0xFFFFFF)
    Canvas.Rect(156, y, 340, 22, 0x7A7A7A)
    Canvas.Font("Consolas", 13)
    Canvas.Text(162, y, 330, 22, f[i], C_TEXT)
    Canvas.Font("Segoe UI", 12)
  end

  for _, b in ipairs(Buttons) do DrawButton(b) end
  Canvas.Text(12, FMT_Y + 7 * FMT_STEP + 10, 480, 20, Status, C_STATUS)
  Canvas.Update()
end

-- ---------------------------------------------------------------------------------------------------
-- Actions

local function Changed(skip)
  UpdateEdits(skip)
  Draw()
end

local function Copy(i)
  local t = Formats()[i]
  Application.SetClipboard(t)
  AddRecent()
  Status = "Copied: " .. t
  Draw()
end

local function StartPick()
  Picking = true
  PrePick = { H, S, V }
  PickX, PickY = Canvas.GetCursorPos()
  PickRgb = Canvas.GetScreenPixel(PickX, PickY)
  Canvas.Focus(0)
  Canvas.Capture(true)
  Canvas.Cursor("cross")
  Canvas.SetTimer(50)
  Status = "Click anywhere on the screen to take a color, Esc cancels."
  Draw()
end

local function EndPick(take)
  Picking = false
  Canvas.SetTimer(0)
  Canvas.Capture(false)
  Canvas.Cursor("arrow")
  if take then
    PickX, PickY = Canvas.GetCursorPos()
    SetRgbValue(Canvas.GetScreenPixel(PickX, PickY))
    AddRecent()
    Status = string.format("Picked #%s at %d, %d", HexText(), PickX, PickY)
  else
    SetHsv(PrePick[1], PrePick[2], PrePick[3])
    Status = "Picking canceled"
  end
  Changed()
end

local function SvFromMouse(x, y)
  local s = (x - SV_X) / (SV_S - 1)
  local v = 1 - (y - SV_Y) / (SV_S - 1)
  SetHsv(H, s, v)
end

local function HueFromMouse(y)
  SetHsv(360 * Clamp(y - HUE_Y, 0, HUE_H - 1) / HUE_H, S, V)
end

local function SwatchAt(x, y, top)
  if not Inside(x, y, SW_X, top, 8 * SW_STEP, 2 * SW_STEP) then return nil end
  local c = (x - SW_X) // SW_STEP
  local r = (y - top) // SW_STEP
  if (x - SW_X) % SW_STEP >= SW_S or (y - top) % SW_STEP >= SW_S then return nil end
  return r * 8 + c + 1
end

local function FormatAt(x, y)
  if not Inside(x, y, 156, FMT_Y, 340, 7 * FMT_STEP) then return nil end
  local i = (y - FMT_Y) // FMT_STEP + 1
  if (y - FMT_Y) % FMT_STEP >= 22 then return nil end
  return i
end

local function ApplyEdit(id)
  local key
  for k, v in pairs(Ed) do if v == id then key = k end end
  if not key then return end
  local t = Canvas.GetText(id)
  if key == "hex" then
    local r, g, b = ParseColor(t)
    if r then SetRgb(r, g, b) end
  else
    local n = tonumber(t)
    if n then
      if key == "r" then SetRgb(n, G, B)
      elseif key == "g" then SetRgb(R, n, B)
      elseif key == "b" then SetRgb(R, G, n)
      elseif key == "h" then SetHsv(n % 360, S, V)
      elseif key == "s" then SetHsv(H, n / 100, V)
      elseif key == "v" then SetHsv(H, S, n / 100) end
    end
  end
  Changed()
end

-- ---------------------------------------------------------------------------------------------------
-- Start color: editor selection, else the most recent one, else dodger blue

local start = nil
local hEdit = Application.GetActiveEditor()
if hEdit ~= nil then
  local sSel = Editor.GetSelText(hEdit)
  if sSel ~= nil and #sSel > 0 and #sSel < 64 then
    local r, g, b = ParseColor(sSel)
    if r then start = (r << 16) | (g << 8) | b end
  end
end
start = start or Recent[1] or 0x1E90FF
SetRgbValue(start)
OldRgb = start

BuildHue()
Canvas.Open(TITLE, WND_W, WND_H)

Ed.r   = Canvas.Edit(334, 80, 54, 24)
Ed.g   = Canvas.Edit(334, 106, 54, 24)
Ed.b   = Canvas.Edit(334, 132, 54, 24)
Ed.h   = Canvas.Edit(414, 80, 38, 24)
Ed.s   = Canvas.Edit(414, 106, 38, 24)
Ed.v   = Canvas.Edit(414, 132, 38, 24)
Ed.hex = Canvas.Edit(480, 106, 100, 24)

AddButton("pick", 460, 12, 120, 28, "Pick (F2)")
for i = 1, #FMT_NAMES do
  AddButton(i, 502, FMT_Y + (i - 1) * FMT_STEP - 1, 78, 24, "Copy")
end
AddButton("close", 502, FMT_Y + 7 * FMT_STEP + 8, 78, 26, "Close")

UpdateEdits()
Draw()

while true do
  local e = Canvas.WaitEvent()
  local t = e.type
  if t == "close" then break end

  if Picking then
    if t == "timer" or t == "mousemove" then
      local x, y = Canvas.GetCursorPos()
      local c = Canvas.GetScreenPixel(x, y)
      PickX, PickY, PickRgb = x, y, c
      Draw()
    elseif t == "mousedown" then
      EndPick(e.button == 1)
    elseif t == "keydown" and e.key == 27 then
      EndPick(false)
    end

  elseif t == "keydown" then
    if e.key == 27 then break end
    if e.key == 0x71 then StartPick() end               -- F2

  elseif t == "edit" then
    ApplyEdit(e.id)

  elseif t == "mousedown" and e.button == 1 then
    local x, y = e.x, e.y
    local id = ButtonAt(x, y)
    if id == "close" then break
    elseif id == "pick" then StartPick()
    elseif type(id) == "number" then Copy(id)
    elseif Inside(x, y, SV_X - 4, SV_Y - 4, SV_S + 8, SV_S + 8) then
      Drag = "sv"; Canvas.Capture(true); SvFromMouse(x, y); Changed()
    elseif Inside(x, y, HUE_X - 4, HUE_Y - 4, HUE_W + 8, HUE_H + 8) then
      Drag = "hue"; Canvas.Capture(true); HueFromMouse(y); Changed()
    elseif Inside(x, y, PRV_X + PRV_W, PRV_Y, PRV_W, PRV_H) then
      SetRgbValue(OldRgb); Changed()
    else
      local i = SwatchAt(x, y, STD_Y)
      if i then SetRgbValue(STD[i]); Changed()
      else
        i = SwatchAt(x, y, REC_Y)
        if i and Recent[i] then SetRgbValue(Recent[i]); Changed() end
      end
    end

  elseif t == "mousemove" then
    if Drag == "sv" and (e.buttons & 1) ~= 0 then
      SvFromMouse(e.x, e.y); Changed()
    elseif Drag == "hue" and (e.buttons & 1) ~= 0 then
      HueFromMouse(e.y); Changed()
    else
      local id = ButtonAt(e.x, e.y)
      if id ~= HotBtn then HotBtn = id; Draw() end
    end

  elseif t == "leave" then
    if HotBtn ~= nil then HotBtn = nil; Draw() end

  elseif t == "mouseup" and e.button == 1 then
    if Drag then
      Drag = nil
      Canvas.Capture(false)
      AddRecent()
      Draw()
    end

  elseif t == "dblclick" and e.button == 1 then
    local i = FormatAt(e.x, e.y)
    if i then Copy(i) end

  elseif t == "wheel" then
    if Inside(e.x, e.y, HUE_X - 4, HUE_Y, HUE_W + 8, HUE_H) then
      local step = e.shift and 10 or 1
      local h = H - step * e.delta / 120
      SetHsv(h % 360, S, V)
      Changed()
    end
  end
end

Canvas.Close()
