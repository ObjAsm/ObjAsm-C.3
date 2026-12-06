-- Title: ADE_BuildSolution.lua
-- Purpose: Choose a build step (Build all, Assemble, Compile resources, Link) from a list and run
--          it for all ObjAsm projects of the solution, in their order in the solution file.
--          All changes (files, projects, solution) are saved once a step is chosen (not on Cancel).
--          The results of all projects and a summary go to the output pane; Esc aborts the running
--          step and the remaining projects.
--          See ADE_BuildLib.lua (same folder) for the details of the build steps.
-- Author: G. Friedrich
-- Version 1.0, November 2026

require("ADE_BuildLib").SolutionMenu()
