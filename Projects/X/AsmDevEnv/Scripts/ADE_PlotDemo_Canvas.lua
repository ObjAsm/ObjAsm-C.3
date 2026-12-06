-- Title: ADE_PlotDemo_Canvas.lua
-- Purpose: Demo of the ADE canvas: an X/Y plot of some functions.
--          - Mouse wheel zooms around the mouse position (Shift: X only, Ctrl: Y only)
--          - Drag with the left button moves the view
--          - The cross hair shows the coordinates and the values of the curves
--          - Click a legend entry to show/hide its curve
--          - R or a double click resets the view, the window can be resized, Esc closes it
-- Author: G. Friedrich
-- Version 1.0, November 2026

local TITLE = "X/Y Plot Demo   -   Wheel: zoom, drag: move, R: reset, Esc: exit"

-- Curves
local Series = {
  { name = "sin(x)",                color = 0x0078D7, f = function(x) return math.sin(x) end },
  { name = "cos(x)",                color = 0xE81123, f = function(x) return math.cos(x) end },
  { name = "e^(-x/5) * sin(3x)",    color = 0x107C10, f = function(x) return math.exp(-x / 5) * math.sin(3 * x) end },
  { name = "x^3 / 50 - x / 2",      color = 0xFF8C00, f = function(x) return x * x * x / 50 - x / 2 end },
}
for _, s in ipairs(Series) do s.visible = true end

-- Colors
local C_BACK   = 0xFFFFFF
local C_PLOT   = 0xFCFCFC
local C_GRID   = 0xE6E6E6
local C_AXIS   = 0x404040
local C_FRAME  = 0xA0A0A0
local C_TEXT   = 0x202020
local C_LABEL  = 0x606060
local C_CROSS  = 0x909090
local C_INFOBG = 0xFFFFE1

-- View (world coordinates)
local HOME = { x1 = -2 * math.pi, x2 = 2 * math.pi, y1 = -1.6, y2 = 1.6 }
local View = { x1 = HOME.x1, x2 = HOME.x2, y1 = HOME.y1, y2 = HOME.y2 }

-- Layout
local W, H = 900, 560
local ML, MR, MT, MB = 64, 190, 40, 44                  -- Margins (legend at the right)
local Plot = {}                                         -- Plot area in canvas units

local function Layout()
  Plot.x = ML
  Plot.y = MT
  Plot.w = math.max(50, W - ML - MR)
  Plot.h = math.max(50, H - MT - MB)
end

-- World <=> canvas
local function ToX(wx) return Plot.x + (wx - View.x1) / (View.x2 - View.x1) * Plot.w end
local function ToY(wy) return Plot.y + Plot.h - (wy - View.y1) / (View.y2 - View.y1) * Plot.h end
local function FromX(cx) return View.x1 + (cx - Plot.x) / Plot.w * (View.x2 - View.x1) end
local function FromY(cy) return View.y1 + (Plot.y + Plot.h - cy) / Plot.h * (View.y2 - View.y1) end

local function Round(v) return math.floor(v + 0.5) end

-- "Nice" tick step for a range: 1, 2 or 5 * 10^n
local function NiceStep(range, maxTicks)
  local raw = range / maxTicks
  local mag = 10 ^ math.floor(math.log(raw, 10))
  local n = raw / mag
  if n < 1.5 then n = 1 elseif n < 3 then n = 2 elseif n < 7 then n = 5 else n = 10 end
  return n * mag
end

local function FmtNum(v, step)
  if math.abs(v) < step * 1e-6 then v = 0 end
  local dec = math.max(0, -math.floor(math.log(step, 10) + 1e-9))
  if math.abs(v) >= 1e6 or (v ~= 0 and math.abs(v) < 1e-4) then return string.format("%.2e", v) end
  return string.format("%." .. dec .. "f", v)
end

local function Inside(x, y, rx, ry, rw, rh)
  return x >= rx and y >= ry and x < rx + rw and y < ry + rh
end

-- Clip a line segment to the plot area (Liang-Barsky)
local function ClipLine(x1, y1, x2, y2)
  local xmin, ymin, xmax, ymax = Plot.x, Plot.y, Plot.x + Plot.w, Plot.y + Plot.h
  local dx, dy = x2 - x1, y2 - y1
  local t0, t1 = 0, 1
  local p = { -dx, dx, -dy, dy }
  local q = { x1 - xmin, xmax - x1, y1 - ymin, ymax - y1 }
  for i = 1, 4 do
    if p[i] == 0 then
      if q[i] < 0 then return nil end
    else
      local t = q[i] / p[i]
      if p[i] < 0 then
        if t > t1 then return nil elseif t > t0 then t0 = t end
      else
        if t < t0 then return nil elseif t < t1 then t1 = t end
      end
    end
  end
  return x1 + t0 * dx, y1 + t0 * dy, x1 + t1 * dx, y1 + t1 * dy
end

-- State
local Mouse = nil                                       -- {x, y} inside the plot area
local Drag = nil                                        -- {x, y, view} at the start of a drag
local LegendRects = {}

-- ---------------------------------------------------------------------------------------------------
-- Drawing

local function DrawGrid()
  local sx = NiceStep(View.x2 - View.x1, Plot.w / 80)
  local sy = NiceStep(View.y2 - View.y1, Plot.h / 50)
  Canvas.Font("Segoe UI", 11)

  -- Vertical grid lines and X labels
  local v = math.ceil(View.x1 / sx) * sx
  while v <= View.x2 do
    local x = Round(ToX(v))
    Canvas.Line(x, Plot.y, x, Plot.y + Plot.h, C_GRID)
    Canvas.Text(x - 40, Plot.y + Plot.h + 4, 80, 16, FmtNum(v, sx), C_LABEL, "c")
    v = v + sx
  end
  -- Horizontal grid lines and Y labels
  v = math.ceil(View.y1 / sy) * sy
  while v <= View.y2 do
    local y = Round(ToY(v))
    Canvas.Line(Plot.x, y, Plot.x + Plot.w, y, C_GRID)
    Canvas.Text(Plot.x - 62, y - 8, 56, 16, FmtNum(v, sy), C_LABEL, "r")
    v = v + sy
  end

  -- Axes through 0, if visible
  if View.y1 <= 0 and View.y2 >= 0 then
    local y = Round(ToY(0))
    Canvas.Line(Plot.x, y, Plot.x + Plot.w, y, C_AXIS)
  end
  if View.x1 <= 0 and View.x2 >= 0 then
    local x = Round(ToX(0))
    Canvas.Line(x, Plot.y, x, Plot.y + Plot.h, C_AXIS)
  end
end

local function DrawSeries(s)
  local n = math.max(2, Plot.w // 2)                    -- One sample every 2 units
  local px, py
  for i = 0, n do
    local wx = View.x1 + (View.x2 - View.x1) * i / n
    local ok, wy = pcall(s.f, wx)
    if ok and wy == wy and wy ~= math.huge and wy ~= -math.huge then
      local cx, cy = ToX(wx), ToY(wy)
      if px then
        local a, b, c, d = ClipLine(px, py, cx, cy)
        if a then Canvas.Line(Round(a), Round(b), Round(c), Round(d), s.color, 2) end
      end
      px, py = cx, cy
    else
      px = nil                                          -- Gap
    end
  end
end

local function DrawLegend()
  LegendRects = {}
  local x = Plot.x + Plot.w + 16
  local y = Plot.y
  Canvas.Font("Segoe UI", 12, true)
  Canvas.Text(x, y, MR - 24, 20, "Legend", C_TEXT)
  Canvas.Font("Segoe UI", 12)
  y = y + 26
  for i, s in ipairs(Series) do
    local col = s.visible and s.color or 0xC8C8C8
    Canvas.FillRect(x, y + 8, 22, 3, col)
    Canvas.Text(x + 30, y, MR - 50, 20, s.name, s.visible and C_TEXT or 0xA0A0A0)
    LegendRects[i] = { x = x, y = y, w = MR - 20, h = 20 }
    y = y + 24
  end
  Canvas.Font("Segoe UI", 10)
  Canvas.Text(x, y + 8, MR - 24, 60, "Click an entry to\nshow or hide it.", C_LABEL)
end

local function DrawCrossHair()
  if not Mouse or Drag then return end
  local mx, my = Mouse.x, Mouse.y
  Canvas.Line(mx, Plot.y, mx, Plot.y + Plot.h, C_CROSS)
  Canvas.Line(Plot.x, my, Plot.x + Plot.w, my, C_CROSS)

  local wx, wy = FromX(mx), FromY(my)
  local sx = NiceStep(View.x2 - View.x1, Plot.w / 8)
  local sy = NiceStep(View.y2 - View.y1, Plot.h / 8)
  local lines = { string.format("x = %s   y = %s", FmtNum(wx, sx / 100), FmtNum(wy, sy / 100)) }
  local colors = { C_TEXT }

  -- Values of the visible curves at x, with a dot on each curve
  for _, s in ipairs(Series) do
    if s.visible then
      local ok, v = pcall(s.f, wx)
      if ok and v == v then
        lines[#lines + 1] = string.format("%s = %s", s.name, FmtNum(v, sy / 100))
        colors[#colors + 1] = s.color
        local cy = Round(ToY(v))
        if cy >= Plot.y and cy <= Plot.y + Plot.h then
          Canvas.Ellipse(mx - 4, cy - 4, 9, 9, s.color, 0xFFFFFF, 2)
        end
      end
    end
  end

  -- Info box next to the mouse, inside the plot area
  Canvas.Font("Consolas", 12)
  local bw, lh = 0, 16
  for _, t in ipairs(lines) do
    local tw = Canvas.TextSize(t)
    if tw > bw then bw = tw end
  end
  bw = bw + 16
  local bh = #lines * lh + 8
  local bx, by = mx + 14, my + 14
  if bx + bw > Plot.x + Plot.w then bx = mx - 14 - bw end
  if by + bh > Plot.y + Plot.h then by = my - 14 - bh end
  Canvas.FillRect(bx, by, bw, bh, C_INFOBG)
  Canvas.Rect(bx, by, bw, bh, C_FRAME)
  for i, t in ipairs(lines) do
    Canvas.Text(bx + 8, by + 4 + (i - 1) * lh, bw - 12, lh, t, colors[i])
  end
end

local function Draw()
  Canvas.Clear(C_BACK)
  Canvas.Font("Segoe UI", 15, true)
  Canvas.Text(Plot.x, 8, Plot.w, 24, "Function plot", C_TEXT, "c")

  Canvas.FillRect(Plot.x, Plot.y, Plot.w, Plot.h, C_PLOT)
  DrawGrid()
  for _, s in ipairs(Series) do
    if s.visible then DrawSeries(s) end
  end
  Canvas.Rect(Plot.x, Plot.y, Plot.w + 1, Plot.h + 1, C_FRAME)
  DrawLegend()
  DrawCrossHair()
  Canvas.Update()
end

-- ---------------------------------------------------------------------------------------------------
-- Interaction

local function Zoom(cx, cy, factor, onlyX, onlyY)
  local wx, wy = FromX(cx), FromY(cy)
  if not onlyY then
    View.x1 = wx - (wx - View.x1) * factor
    View.x2 = wx + (View.x2 - wx) * factor
  end
  if not onlyX then
    View.y1 = wy - (wy - View.y1) * factor
    View.y2 = wy + (View.y2 - wy) * factor
  end
end

local function Reset()
  View.x1, View.x2, View.y1, View.y2 = HOME.x1, HOME.x2, HOME.y1, HOME.y2
end

Canvas.Open(TITLE, W, H, true)                          -- Resizable
W, H = Canvas.Size()
Layout()
Draw()

while true do
  local e = Canvas.WaitEvent()
  local t = e.type
  if t == "close" then break end

  if t == "keydown" then
    if e.key == 27 then break end
    if e.key == string.byte("R") then Reset(); Draw() end

  elseif t == "resize" then
    W, H = e.w, e.h
    Layout()
    Draw()

  elseif t == "mousemove" then
    if Drag and (e.buttons & 1) ~= 0 then
      local dx = (e.x - Drag.x) / Plot.w * (Drag.view.x2 - Drag.view.x1)
      local dy = (e.y - Drag.y) / Plot.h * (Drag.view.y2 - Drag.view.y1)
      View.x1, View.x2 = Drag.view.x1 - dx, Drag.view.x2 - dx
      View.y1, View.y2 = Drag.view.y1 + dy, Drag.view.y2 + dy
      Mouse = nil
      Draw()
    elseif Inside(e.x, e.y, Plot.x, Plot.y, Plot.w, Plot.h) then
      Mouse = { x = e.x, y = e.y }
      Canvas.Cursor("cross")
      Draw()
    elseif Mouse then
      Mouse = nil
      Canvas.Cursor("arrow")
      Draw()
    end

  elseif t == "leave" then
    if Mouse then Mouse = nil; Draw() end

  elseif t == "mousedown" and e.button == 1 then
    if Inside(e.x, e.y, Plot.x, Plot.y, Plot.w, Plot.h) then
      Drag = { x = e.x, y = e.y, view = { x1 = View.x1, x2 = View.x2, y1 = View.y1, y2 = View.y2 } }
      Canvas.Capture(true)
      Canvas.Cursor("size")
      Draw()
    else
      for i, r in ipairs(LegendRects) do
        if Inside(e.x, e.y, r.x, r.y, r.w, r.h) then
          Series[i].visible = not Series[i].visible
          Draw()
        end
      end
    end

  elseif t == "mouseup" and e.button == 1 then
    if Drag then
      Drag = nil
      Canvas.Capture(false)
      Canvas.Cursor("cross")
      if Inside(e.x, e.y, Plot.x, Plot.y, Plot.w, Plot.h) then Mouse = { x = e.x, y = e.y } end
      Draw()
    end

  elseif t == "dblclick" and e.button == 1 then
    if Inside(e.x, e.y, Plot.x, Plot.y, Plot.w, Plot.h) then Reset(); Draw() end

  elseif t == "wheel" then
    if Inside(e.x, e.y, Plot.x, Plot.y, Plot.w, Plot.h) then
      local factor = (e.delta > 0) and (1 / 1.2) or 1.2
      Zoom(e.x, e.y, factor, e.shift, e.ctrl)
      Draw()
    end
  end
end

Canvas.Close()
