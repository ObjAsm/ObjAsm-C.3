-- Title: ADE_BuildRC.lua
-- Purpose: Compile the resources of the ObjAsm project of the active file (OA_RES.cmd).
--          The files of the previous build are deleted first (OA_PRE.cmd).
--          See ADE_BuildLib.lua (same folder) for the details of the build steps.
-- Author: G. Friedrich
-- Version 2.0, November 2026

require("ADE_BuildLib").Run("rc")
