-- Title: ADE_BuildAll.lua
-- Purpose: Build the ObjAsm project of the active file (Make.cmd: resources, assemble, link).
--          See ADE_BuildLib.lua (same folder) for the details of the build steps.
-- Author: G. Friedrich
-- Version 2.0, November 2026

require("ADE_BuildLib").Run("all")
