-- Title: ADE_BuildDLL.lua
-- Purpose: Choose a build step of the ObjAsm DLL project of the active file from a list
--          (Build all, Assemble, Compile resources, Link) and run it.
--          EXE projects use ADE_BuildEXE.lua.
--          All changes (files, projects, solution) are saved once a step is chosen (not on Cancel).
--          See ADE_BuildLib.lua (same folder) for the details of the build steps.
-- Author: G. Friedrich
-- Version 1.0, December 2026

require("ADE_BuildLib").MenuDLL()
