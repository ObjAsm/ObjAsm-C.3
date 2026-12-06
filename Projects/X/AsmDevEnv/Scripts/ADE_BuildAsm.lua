-- Title: ADE_BuildAsm.lua
-- Purpose: Assemble the ObjAsm project of the active file (OA_ASM.cmd: .asm => .obj).
--          See ADE_BuildLib.lua (same folder) for the details of the build steps.
-- Author: G. Friedrich
-- Version 2.0, November 2026

require("ADE_BuildLib").Run("asm")
