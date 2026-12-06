-- Title: ADE_BuildDebug.lua
-- Purpose: Build the ObjAsm project of the active file and open the executable in the Visual
--          Studio debugger if the build succeeded.
--          See ADE_BuildLib.lua (same folder) for the details of the build steps.
-- Author: G. Friedrich
-- Version 1.0, November 2026

require("ADE_BuildLib").Run("debug")
