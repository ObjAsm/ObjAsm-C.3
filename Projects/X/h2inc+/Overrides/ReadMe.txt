Overrides - hand-written replacements for h2inc+
================================================

A file <Name>.inc in this folder replaces the translation of the symbol <Name>:
  - struct/union (top level)
  - #define
  - function prototype
  - typedef

h2inc+ writes the file content instead of its own translation, preceded by the comment
";<Name>: Overrides\<Name>.inc". The C definition is skipped. The folder is searched in the
current directory (see Run.cmd). Use it for the manual patches that were documented in
WinAsm.inc, so that a regeneration doesn't need hand edits afterwards.
