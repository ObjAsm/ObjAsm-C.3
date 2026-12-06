-- DxScriptDemo: fade the background of the Direct3D window from black to white and back.
-- "Application" is the object of the demo:
--   Application.Clear(), Application.Write(text), Application.Color(rgb),
--   Application.Font(face, size, effects), Application.Background (read and write),
--   Application.Sleep(ms). print() writes a line to the output window, RGB(r, g, b) makes a color.

local MaxLoops = 10
local Delay = 5                                         -- ms

Application.Clear()
Application.Color(RGB(0, 0, 160))
print("Fading the background " .. MaxLoops .. " times...")

for Loop = 1, MaxLoops do
  for x = 0, 255 do
    Application.Background = RGB(x, x, x)
    Application.Sleep(Delay)
  end
  for x = 255, 0, -1 do
    Application.Background = RGB(x, x, x)
    Application.Sleep(Delay)
  end
  print("Loop " .. Loop .. " done")
end

Application.Background = RGB(32, 32, 32)
print("Finished.")
