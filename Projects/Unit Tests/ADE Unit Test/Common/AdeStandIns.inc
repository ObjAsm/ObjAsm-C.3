; ==================================================================================================
; Title:      AdeStandIns.inc
; Author:     G. Friedrich
; Purpose:    Minimal stand-ins of the ADE objects for the ADE unit test groups.
;
; Description:
;   The extracted ADE procedures (ADE_Extract.inc) access object members by name, e.g.
;   [xsi].$Obj(EditorResources).pLineMarks. The real objects (ADE_Main.inc) need the whole
;   application, so the tests declare stand-ins with only the members the extracted code uses.
;   - Member names and types must match the declarations in ADE_Main.inc. A missing member breaks
;     the build of the group that needs it, which is wanted: add it here, never in a group.
;   - All groups share this file, so a stand-in is the union of the members all groups use.
;   - Include it before ADE_Extract.inc.
; ==================================================================================================


ifndef ADE_STANDINS_INCLUDED
ADE_STANDINS_INCLUDED equ 1

; ---- ADE_Main.inc: Object EditorResources ----
Object EditorResources,, Primer
  DefineVariable    pLineMarks,           POINTER,      NULL      ;-> LINEMARK[LINEMARK_MAX]
  DefineVariable    dLineMarkCount,       DWORD,        0
ObjectEnd

; ---- ADE_Main.inc: Object EditorLine ----
Object EditorLine,, Primer
  DefineVariable    pBuffer,              POINTER,      NULL      ;-> Wide chars
  DefineVariable    dLength,              DWORD,        0         ;In characters not including the ZTC
ObjectEnd

endif
