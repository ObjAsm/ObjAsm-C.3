-- Title: ADE_AsciiTable_Canvas.lua
-- Purpose: Shows the character table 00h..FFh (ASCII + ANSI Windows-1252) in an ADE canvas window.
--          Hover a cell to see Dec/Hex/Oct/Bin/Unicode in the info bar, left click copies the
--          character, right click copies the hex value (e.g. 0A0h). Esc closes the window.
--          Canvas version of ADE_AsciiTable.lua (no PowerShell). The canvas is modal: ADE waits
--          until it is closed.
-- Author: G. Friedrich
-- Version 1.0, November 2026

local TITLE = "ASCII / ANSI 1252   -   Esc to exit"

-- Geometry (96 DPI units, the canvas scales them)
local HW, HH = 44, 44                                   -- Header column width, header row height
local CW, CH = 44, 36                                   -- Cell size
local INFO_H = 44                                       -- Info bar
local GRID_W = HW + 16 * CW + 1
local GRID_H = HH + 16 * CH + 1

-- Colors 0xRRGGBB
local C_CORNER = 0xC8F5C8
local C_HEAD   = 0xC0E8E8
local C_ORANGE = 0xFFC800
local C_GREEN  = 0xC8F5C8
local C_TEXT   = 0x000000
local C_GRAY   = 0x808080
local C_GRID   = 0x000000
local C_HOT    = 0x005AC8
local C_INFOBG = 0xF4F4F4

-- Windows-1252 80h..9Fh => Unicode (0 = not defined)
local CP1252 = {
  0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
  0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178 }

local CTL = { "NUL","SOH","STX","ETX","EOT","ENQ","ACK","BEL","BS","TAB","LF","VT","FF","CR","SO","SI",
              "DLE","DC1","DC2","DC3","DC4","NAK","SYN","ETB","CAN","EM","SUB","ESC","FS","GS","RS","US" }

local function Unicode(n)
  if n >= 0x80 and n <= 0x9F then return CP1252[n - 0x7F] end
  return n
end

local function Undefined(n)
  return n >= 0x80 and n <= 0x9F and CP1252[n - 0x7F] == 0
end

local function Label(n)
  if n < 32 then return CTL[n + 1] end
  if n == 32 then return "SPC" end
  if n == 127 then return "DEL" end
  if n == 160 then return "NBSP" end
  if n == 173 then return "SHY" end
  if Undefined(n) then return "--" end
  return utf8.char(Unicode(n))
end

local function Hex(n)                                   -- MASM notation
  local t = string.format("%02Xh", n)
  if t:match("^[A-F]") then t = "0" .. t end
  return t
end

local function Bin(n)
  local t = ""
  for i = 7, 0, -1 do t = t .. (((n >> i) & 1 == 1) and "1" or "0") end
  return t
end

local function Info(n)
  local t = string.format("Dec %d   Hex %s   Oct %o   Bin %s", n, Hex(n), n, Bin(n))
  if Undefined(n) then return t .. "\nnot defined in Windows-1252" end
  return t .. string.format("\nU+%04X   %s", Unicode(n), Label(n))
end

local function Cell(x, y)
  if x < HW or y < HH then return -1 end
  local c = (x - HW) // CW
  local r = (y - HH) // CH
  if c > 15 or r > 15 then return -1 end
  return r * 16 + c
end

local labels = {}
for n = 0, 255 do labels[n] = Label(n) end

local hot = -1
local status = nil                                      -- Last copy message

local function Draw()
  Canvas.Clear(0xFFFFFF)
  Canvas.FillRect(0, 0, HW, HH, C_CORNER)
  Canvas.Font("Courier New", 26, true)
  for i = 0, 15 do
    local d = string.format("%X", i)
    local x = HW + i * CW
    local y = HH + i * CH
    Canvas.FillRect(x, 0, CW, HH, C_HEAD)
    Canvas.Text(x, 0, CW, HH, d, C_TEXT, "c")
    Canvas.FillRect(0, y, HW, CH, C_HEAD)
    Canvas.Text(0, y, HW, CH, d, C_TEXT, "c")
  end
  for r = 0, 15 do
    for c = 0, 15 do
      local x = HW + c * CW
      local y = HH + r * CH
      Canvas.FillRect(x, y, CW, CH, (c % 2 == 0) and C_ORANGE or C_GREEN)
    end
  end
  -- Two passes: one font change per font
  Canvas.Font("Courier New", 20, true)
  for n = 0, 255 do
    local t = labels[n]
    if utf8.len(t) == 1 then
      Canvas.Text(HW + (n % 16) * CW, HH + (n // 16) * CH, CW, CH, t, C_TEXT, "c")
    end
  end
  Canvas.Font("Courier New", 12, true)
  for n = 0, 255 do
    local t = labels[n]
    if utf8.len(t) > 1 then
      Canvas.Text(HW + (n % 16) * CW, HH + (n // 16) * CH, CW, CH, t, (t == "--") and C_GRAY or C_TEXT, "c")
    end
  end
  for i = 0, 16 do
    local x = HW + i * CW
    local y = HH + i * CH
    Canvas.Line(x, 0, x, GRID_H - 1, C_GRID)
    Canvas.Line(0, y, GRID_W - 1, y, C_GRID)
  end
  Canvas.Line(0, 0, 0, GRID_H - 1, C_GRID)
  Canvas.Line(0, 0, GRID_W - 1, 0, C_GRID)
  if hot >= 0 then
    local x = HW + (hot % 16) * CW
    local y = HH + (hot // 16) * CH
    Canvas.Rect(x + 2, y + 2, CW - 3, CH - 3, C_HOT, 3)
  end
  -- Info bar
  Canvas.FillRect(0, GRID_H, GRID_W, INFO_H, C_INFOBG)
  Canvas.Line(0, GRID_H, GRID_W, GRID_H, 0xC0C0C0)
  Canvas.Font("Consolas", 14)
  local t
  if hot >= 0 then
    t = Info(hot)
  else
    t = "Left click copies the character, right click the hex value.\n" .. (status or "")
  end
  Canvas.Text(8, GRID_H + 4, GRID_W - 16, INFO_H - 8, t, C_TEXT)
  Canvas.Update()
end

Canvas.Open(TITLE, GRID_W, GRID_H + INFO_H)
Draw()

while true do
  local e = Canvas.WaitEvent()
  if e.type == "close" then break end
  if e.type == "keydown" and e.key == 27 then break end
  if e.type == "mousemove" then
    local n = Cell(e.x, e.y)
    if n ~= hot then hot = n; Draw() end
  elseif e.type == "leave" then
    if hot ~= -1 then hot = -1; Draw() end
  elseif e.type == "mousedown" and (e.button == 1 or e.button == 2) then
    local n = Cell(e.x, e.y)
    if n >= 0 then
      local t
      if e.button == 2 or n <= 32 or n == 127 or Undefined(n) then
        t = Hex(n)
      else
        t = labels[n]
      end
      Application.SetClipboard(t)
      status = "Copied: " .. t
      Canvas.SetTitle("Copied: " .. t .. "   -   Esc to exit")
      Draw()
    end
  end
end

Canvas.Close()
