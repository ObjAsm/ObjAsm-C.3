-- Title: RunAll.lua
-- Purpose: Run all ObjMem test programs built before (all groups and configurations), without
--          building them, and show the result of each group in the Output pane.
--          See ObjMemTestLib.lua (same folder) for the details.
-- Author: G. Friedrich
-- Version 1.0, December 2026

require("ObjMemTestLib").Run("run")
