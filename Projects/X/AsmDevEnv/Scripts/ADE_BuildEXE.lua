-- Title: ADE_BuildEXE.lua
-- Purpose: Choose a build step of the ObjAsm EXE project of the active file from a list (Build and
--          run, Build and debug, Build all, Assemble, Compile resources, Link) and run it.
--          DLL projects use ADE_BuildDLL.lua.
--          All changes (files, projects, solution) are saved once a step is chosen (not on Cancel).
--          See ADE_BuildLib.lua (same folder) for the details of the build steps.
-- Author: G. Friedrich
-- Version 2.1, November 2026

require("ADE_BuildLib").Menu()
