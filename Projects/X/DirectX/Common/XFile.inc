; ==================================================================================================
; Title:      XFile.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm reader of DirectX .x files in text format.
; Notes:      Version C.1.0, December 2026
;               - D3DX is gone, so the demos read their .x files themselves. Only the text format
;                 ("xof 0302txt" / "xof 0303txt") is supported, which is what the demo meshes use.
;               - The file is parsed into a tree of data objects (XNODE). Templates are skipped:
;                 the meaning of the values is known to the reader of the tree (D3D11Mesh, ...).
;               - Each node keeps its data members as a flat list of numbers (REAL8) and a flat
;                 list of strings, in file order. Separators (, and ;) are dropped. Data members
;                 precede the nested objects in the .x format, so the lists of a node end where its
;                 first child starts.
;               - A reference to another object ("{ Name }") becomes a child node with bReference
;                 set and the referenced name in pName. FindNamed resolves it.
;               - All strings are ANSI.
;               - Load reads a file, LoadMem parses text that is already in memory (for example a
;                 .x file embedded as RCDATA resource).
;               - FindMesh finds the first Mesh, GetMaterial resolves a material of a
;                 MeshMaterialList, ColorTriangles turns the first mesh into a flat triangle list
;                 with the diffuse color of each face (XF_COLOR_VERTEX), e.g. for untextured models.
; ==================================================================================================


XNODE struct
  pType       POINTER   ?                               ;-> Template name, e.g. "Mesh"
  pName       POINTER   ?                               ;-> Object name or NULL
  pValues     POINTER   ?                               ;-> REAL8 array
  dValues     DWORD     ?                               ;Number of values
  dFirstValue DWORD     ?                               ;Index into the value list while parsing
  pStrings    POINTER   ?                               ;-> PSTRINGA array
  dStrings    DWORD     ?
  dFirstStr   DWORD     ?
  pChild      POINTER   ?                               ;-> First child
  pLastChild  POINTER   ?                               ;-> Last child
  pNext       POINTER   ?                               ;-> Next sibling
  pParent     POINTER   ?
  bReference  DWORD     ?                               ;TRUE: "{ Name }"
XNODE ends
PXNODE typedef ptr XNODE

XF_COLOR_VERTEX struct                                  ;Output of XFile.ColorTriangles
  Pos         REAL4     3 dup(?)                        ;x, y, z
  Col         REAL4     4 dup(?)                        ;Diffuse r, g, b; material power
XF_COLOR_VERTEX ends

XF_TK_EOF       equ   0
XF_TK_LBRACE    equ   "{"
XF_TK_RBRACE    equ   "}"
XF_TK_SEP       equ   ";"
XF_TK_GUID      equ   "<"
XF_TK_STRING    equ   "s"
XF_TK_NUMBER    equ   "n"
XF_TK_IDENT     equ   "i"

XF_ARENA_BLOCK  equ   10000h                            ;Bytes per arena block

; --------------------------------------------------------------------------------------------------
; Object:     XFile
; Purpose:    Text .x file parser.

Object XFile,, Primer
  RedefineMethod    Done
  VirtualMethod     Alloc,          DWORD
  VirtualMethod     AddString,      POINTER, DWORD
  VirtualMethod     AddValue
  VirtualMethod     ColorTriangles, POINTER, DWORD
  VirtualMethod     CopyText,       POINTER, DWORD
  VirtualMethod     FindMesh,       PXNODE
  VirtualMethod     FindNamed,      PXNODE, POINTER
  VirtualMethod     Fixup,          PXNODE
  VirtualMethod     GetMaterial,    PXNODE, DWORD
  VirtualMethod     Load,           PSTRING
  VirtualMethod     LoadMem,        POINTER, DWORD
  VirtualMethod     NewNode,        PXNODE, POINTER, DWORD
  VirtualMethod     NextToken
  VirtualMethod     Parse,          DWORD
  VirtualMethod     ParseObject,    PXNODE, POINTER, DWORD

  DefineVariable    pRoot,          PXNODE,     NULL    ;Root node (type "root")
  DefineVariable    pText,          POINTER,    NULL    ;File content
  DefineVariable    pPos,           POINTER,    NULL    ;Parser position
  DefineVariable    pTokStart,      POINTER,    NULL    ;Identifier / string token
  DefineVariable    dTokLen,        DWORD,      0
  DefineVariable    r8Number,       REAL8,      0.0     ;Number token
  DefineVariable    pArena,         POINTER,    NULL    ;Current arena block
  DefineVariable    dArenaFree,     DWORD,      0
  DefineVariable    pValueList,     POINTER,    NULL    ;REAL8 array
  DefineVariable    dValueCount,    DWORD,      0
  DefineVariable    dValueCap,      DWORD,      0
  DefineVariable    pStringList,    POINTER,    NULL    ;PSTRINGA array
  DefineVariable    dStringCount,   DWORD,      0
  DefineVariable    dStringCap,     DWORD,      0
ObjectEnd


.code
; --------------------------------------------------------------------------------------------------
; Procedure:  XF_IsType
; Purpose:    Check the type of a node (case insensitive).
; Arguments:  Arg1: -> XNODE.
;             Arg2: -> ANSI type name.
; Return:     eax = TRUE if it matches.

XF_IsType proc pNode:PXNODE, pType:POINTER
  mov xax, pNode
  invoke lstrcmpiA, [xax].XNODE.pType, pType
  .if eax == 0
    mov eax, TRUE
  .else
    xor eax, eax
  .endif
  ret
XF_IsType endp

; --------------------------------------------------------------------------------------------------
; Procedure:  XF_FindChild
; Purpose:    Find the first child of a given type, starting after a sibling.
; Arguments:  Arg1: -> Parent XNODE.
;             Arg2: -> ANSI type name.
;             Arg3: -> Child to start after or NULL to start with the first child.
; Return:     xax -> XNODE or NULL.

XF_FindChild proc uses xbx pNode:PXNODE, pType:POINTER, pAfter:PXNODE
  .if pAfter != NULL
    mov xax, pAfter
    mov xbx, [xax].XNODE.pNext
  .else
    mov xax, pNode
    mov xbx, [xax].XNODE.pChild
  .endif
  .while xbx != NULL
    invoke XF_IsType, xbx, pType
    .break .if eax != FALSE
    mov xbx, [xbx].XNODE.pNext
  .endw
  mov xax, xbx
  ret
XF_FindChild endp

; --------------------------------------------------------------------------------------------------
; Procedure:  XF_Float
; Purpose:    Read a value of a node as REAL4.
; Arguments:  Arg1: -> XNODE.
;             Arg2: Value index.
; Return:     xmm0 = Value (0 if the index is out of range).

XF_Float proc pNode:PXNODE, dIndex:DWORD
  mov xax, pNode
  mov ecx, dIndex
  xorps xmm0, xmm0
  .if ecx < [xax].XNODE.dValues
    mov xax, [xax].XNODE.pValues
    cvtsd2ss xmm0, REAL8 ptr [xax + 8*xcx]
  .endif
  ret
XF_Float endp

; --------------------------------------------------------------------------------------------------
; Procedure:  XF_Int
; Purpose:    Read a value of a node as integer.
; Arguments:  Arg1: -> XNODE.
;             Arg2: Value index.
; Return:     eax = Value (0 if the index is out of range).

XF_Int proc pNode:PXNODE, dIndex:DWORD
  mov xax, pNode
  mov ecx, dIndex
  .if ecx < [xax].XNODE.dValues
    mov xax, [xax].XNODE.pValues
    cvttsd2si eax, REAL8 ptr [xax + 8*xcx]
  .else
    xor eax, eax
  .endif
  ret
XF_Int endp

; --------------------------------------------------------------------------------------------------
; Procedure:  XF_Floats
; Purpose:    Read consecutive values of a node as REAL4 (e.g. a vector or a matrix).
; Arguments:  Arg1: -> XNODE.
;             Arg2: Index of the first value.
;             Arg3: Number of values.
;             Arg4: -> REAL4 array that receives the values (0 for values out of range).
; Return:     Nothing.

XF_Floats proc uses xbx xdi pNode:PXNODE, dIndex:DWORD, dCount:DWORD, pOut:POINTER
  mov xax, pNode
  mov xdx, [xax].XNODE.pValues
  mov ebx, [xax].XNODE.dValues
  mov ecx, dIndex
  mov xdi, pOut
  mov eax, dCount
  .while eax != 0
    xorps xmm0, xmm0
    .if ecx < ebx
      cvtsd2ss xmm0, REAL8 ptr [xdx + 8*xcx]
    .endif
    movss REAL4 ptr [xdi], xmm0
    add xdi, sizeof REAL4
    inc ecx
    dec eax
  .endw
  ret
XF_Floats endp

; ==================================================================================================
;    XFile implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     XFile.AddString
; Purpose:    Append a string to the string list of the current node.
; Arguments:  Arg1: -> Text (not terminated).
;             Arg2: Length in bytes.
; Return:     Nothing.

Method XFile.AddString, uses xbx xsi, pStr:POINTER, dLength:DWORD
  SetObject xsi
  mov eax, [xsi].dStringCount
  .if eax >= [xsi].dStringCap
    mov ebx, [xsi].dStringCap
    shl ebx, 1
    .if ebx < 64
      mov ebx, 64
    .endif
    mov eax, ebx
    shl eax, $Log2(sizeof POINTER)
    .if [xsi].pStringList == NULL
      MemAlloc eax
    .else
      MemReAlloc [xsi].pStringList, eax
    .endif
    .if xax == NULL
      ExitMethod
    .endif
    mov [xsi].pStringList, xax
    mov [xsi].dStringCap, ebx
  .endif
  OCall xsi.CopyText, pStr, dLength
  mov xcx, [xsi].pStringList
  mov edx, [xsi].dStringCount
  mov [xcx + sizeof(POINTER)*xdx], xax
  inc [xsi].dStringCount
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.AddValue
; Purpose:    Append r8Number to the value list.
; Arguments:  None.
; Return:     eax = TRUE if succeeded.

Method XFile.AddValue, uses xbx xsi
  SetObject xsi
  mov eax, [xsi].dValueCount
  .if eax >= [xsi].dValueCap
    mov ebx, [xsi].dValueCap
    shl ebx, 1
    .if ebx < 1024
      mov ebx, 1024
    .endif
    mov eax, ebx
    shl eax, 3
    .if [xsi].pValueList == NULL
      MemAlloc eax
    .else
      MemReAlloc [xsi].pValueList, eax
    .endif
    .if xax == NULL
      ExitMethod
    .endif
    mov [xsi].pValueList, xax
    mov [xsi].dValueCap, ebx
  .endif
  mov xcx, [xsi].pValueList
  mov edx, [xsi].dValueCount
  movsd xmm0, [xsi].r8Number
  movsd REAL8 ptr [xcx + 8*xdx], xmm0
  inc [xsi].dValueCount
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.Alloc
; Purpose:    Allocate zeroed memory from the arena. It is freed by Done.
; Arguments:  Arg1: Size in bytes (< XF_ARENA_BLOCK).
; Return:     xax -> Memory or NULL.

Method XFile.Alloc, uses xbx xsi, dSize:DWORD
  SetObject xsi
  mov ebx, dSize
  add ebx, sizeof(POINTER) - 1
  and ebx, not (sizeof(POINTER) - 1)
  .if ebx > [xsi].dArenaFree || [xsi].pArena == NULL
    MemAlloc XF_ARENA_BLOCK, MEM_INIT_ZERO
    .if xax == NULL
      ExitMethod
    .endif
    m2m POINTER ptr [xax], [xsi].pArena, xcx            ;Chain of blocks
    mov [xsi].pArena, xax
    mov [xsi].dArenaFree, XF_ARENA_BLOCK - sizeof(POINTER)
  .endif
  mov xax, [xsi].pArena
  mov ecx, XF_ARENA_BLOCK
  sub ecx, [xsi].dArenaFree
  add xax, xcx
  sub [xsi].dArenaFree, ebx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.ColorTriangles
; Purpose:    Turn the first mesh into a triangle list. Faces with more than 3 corners are split
;             into a fan. The color of a vertex is the diffuse color of the face material, its
;             4th component the material power (0.5 grey and 0.3 without a material).
; Arguments:  Arg1: -> XF_COLOR_VERTEX output.
;             Arg2: Room in the output in vertices. The list ends when it is full.
; Return:     eax = Number of vertices written, 0 if there is no mesh or it is not valid.

Method XFile.ColorTriangles, uses xbx xdi xsi, pOut:POINTER, dRoom:DWORD
  local pMesh:PXNODE, pMatList:PXNODE, Mat:XF_COLOR_VERTEX
  local dVerts:DWORD, dFaces:DWORD, dFace:DWORD, dPos:DWORD, dCorners:DWORD, dCorner:DWORD
  local dCount:DWORD, dIdx:DWORD

  SetObject xsi
  mov dCount, 0
  OCall xsi.FindMesh, NULL
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov pMesh, xax
  invoke XF_FindChild, pMesh, $OfsCStrA("MeshMaterialList"), NULL
  mov pMatList, xax
  ;Values of a Mesh: nVertices, 3 * nVertices coordinates, nFaces, faces (n; i0, i1, ...)
  invoke XF_Int, pMesh, 0
  mov dVerts, eax
  lea eax, [eax + 2*eax + 1]
  mov dPos, eax
  invoke XF_Int, pMesh, dPos
  mov dFaces, eax
  inc dPos
  mov xdi, pOut
  mov dFace, 0
  mov eax, dFaces
  .while dFace < eax
    invoke XF_Int, pMesh, dPos
    mov dCorners, eax
    inc dPos
    ;Material of the face: diffuse rgb, power
    mov Mat.Col[0], 3F000000h                           ;0.5 grey, a bit glossy, if none
    mov Mat.Col[4], 3F000000h
    mov Mat.Col[8], 3F000000h
    mov Mat.Col[12], 3E99999Ah                          ;0.3
    .if pMatList != NULL
      mov eax, dFace
      add eax, 2
      invoke XF_Int, pMatList, eax
      OCall xsi.GetMaterial, pMatList, eax
      .if xax != NULL
        mov xbx, xax
        invoke XF_Floats, xbx, 0, 3, addr Mat.Col
        invoke XF_Float, xbx, 4
        movss Mat.Col[12], xmm0
      .endif
    .endif
    ;Fan: corners 0, k, k + 1
    mov dCorner, 1
    mov eax, dCorners
    dec eax
    .while dCorner < eax
      mov eax, dCount
      add eax, 3
      .break .if eax > dRoom
      xor ebx, ebx
      .while ebx < 3
        mov eax, dPos                                   ;Corner 0, k or k + 1
        .if ebx != 0
          add eax, dCorner
          add eax, ebx
          dec eax
        .endif
        invoke XF_Int, pMesh, eax
        .if eax >= dVerts
          xor eax, eax                                  ;Index out of range: not valid
          ExitMethod
        .endif
        lea eax, [eax + 2*eax + 1]
        mov dIdx, eax
        invoke XF_Floats, pMesh, dIdx, 3, xdi
        m2m [xdi].XF_COLOR_VERTEX.Col[0], Mat.Col[0], eax
        m2m [xdi].XF_COLOR_VERTEX.Col[4], Mat.Col[4], eax
        m2m [xdi].XF_COLOR_VERTEX.Col[8], Mat.Col[8], eax
        m2m [xdi].XF_COLOR_VERTEX.Col[12], Mat.Col[12], eax
        add xdi, sizeof XF_COLOR_VERTEX
        inc dCount
        inc ebx
      .endw
      inc dCorner
      mov eax, dCorners
      dec eax
    .endw
    mov eax, dCorners
    add dPos, eax
    inc dFace
    mov eax, dFaces
  .endw
  mov eax, dCount
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.CopyText
; Purpose:    Copy text into the arena as a terminated string.
; Arguments:  Arg1: -> Text.
;             Arg2: Length in bytes.
; Return:     xax -> String or NULL.

Method XFile.CopyText, uses xbx xdi xsi, pStr:POINTER, dLength:DWORD
  SetObject xsi
  mov ebx, dLength
  .if ebx > XF_ARENA_BLOCK/2
    mov ebx, XF_ARENA_BLOCK/2
  .endif
  lea eax, [ebx + 1]
  OCall xsi.Alloc, eax
  .if xax != NULL
    mov xdi, xax
    invoke MemClone, xdi, pStr, ebx
    mov BYTE ptr [xdi + xbx], 0
    mov xax, xdi
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.Done
; Purpose:    Free all memory.
; Arguments:  None.
; Return:     Nothing.

Method XFile.Done, uses xbx xsi
  SetObject xsi
  mov xbx, [xsi].pArena
  .while xbx != NULL
    mov xax, xbx
    mov xbx, [xbx]
    MemFree xax
  .endw
  .if [xsi].pValueList != NULL
    MemFree [xsi].pValueList
  .endif
  .if [xsi].pStringList != NULL
    MemFree [xsi].pStringList
  .endif
  .if [xsi].pText != NULL
    MemFree [xsi].pText
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.FindMesh
; Purpose:    Find the first Mesh object in a list of nodes and their children.
; Arguments:  Arg1: -> First XNODE of the list or NULL to search the whole file.
; Return:     xax -> Mesh XNODE or NULL.

Method XFile.FindMesh, uses xbx xsi, pNode:PXNODE
  SetObject xsi
  mov xbx, pNode
  .if xbx == NULL
    mov xax, [xsi].pRoot
    .if xax == NULL
      ExitMethod
    .endif
    mov xbx, [xax].XNODE.pChild
  .endif
  .while xbx != NULL
    .if [xbx].XNODE.bReference == FALSE
      invoke XF_IsType, xbx, $OfsCStrA("Mesh")
      .if eax != FALSE
        mov xax, xbx
        ExitMethod
      .endif
      mov xax, [xbx].XNODE.pChild
      .if xax != NULL
        OCall xsi.FindMesh, xax
        .if xax != NULL
          ExitMethod
        .endif
      .endif
    .endif
    mov xbx, [xbx].XNODE.pNext
  .endw
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.FindNamed
; Purpose:    Find a (non reference) object by name in a subtree.
; Arguments:  Arg1: -> XNODE to start with (it and all its descendants are searched) or NULL for
;                   the whole file.
;             Arg2: -> ANSI name.
; Return:     xax -> XNODE or NULL.

Method XFile.FindNamed, uses xbx xsi, pNode:PXNODE, pName:POINTER
  SetObject xsi
  mov xbx, pNode
  .if xbx == NULL
    mov xbx, [xsi].pRoot
  .endif
  .if [xbx].XNODE.bReference == FALSE && [xbx].XNODE.pName != NULL
    invoke lstrcmpA, [xbx].XNODE.pName, pName
    .if eax == 0
      mov xax, xbx
      ExitMethod
    .endif
  .endif
  mov xbx, [xbx].XNODE.pChild
  .while xbx != NULL
    OCall xsi.FindNamed, xbx, pName
    .if xax != NULL
      ExitMethod
    .endif
    mov xbx, [xbx].XNODE.pNext
  .endw
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.Fixup
; Purpose:    Convert the value and string indices of a subtree into pointers.
; Arguments:  Arg1: -> XNODE.
; Return:     Nothing.

Method XFile.Fixup, uses xbx xsi, pNode:PXNODE
  SetObject xsi
  mov xbx, pNode
  mov eax, [xbx].XNODE.dFirstValue
  shl xax, 3
  add xax, [xsi].pValueList
  mov [xbx].XNODE.pValues, xax
  mov eax, [xbx].XNODE.dFirstStr
  shl xax, $Log2(sizeof POINTER)
  add xax, [xsi].pStringList
  mov [xbx].XNODE.pStrings, xax
  mov xbx, [xbx].XNODE.pChild
  .while xbx != NULL
    OCall xsi.Fixup, xbx
    mov xbx, [xbx].XNODE.pNext
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.GetMaterial
; Purpose:    Return material number n of a MeshMaterialList, resolving references.
; Arguments:  Arg1: -> MeshMaterialList XNODE.
;             Arg2: Material index.
; Return:     xax -> Material XNODE or NULL.

Method XFile.GetMaterial, uses xbx xdi xsi, pMatList:PXNODE, dIndex:DWORD
  local pNode:PXNODE

  SetObject xsi
  mov xbx, pMatList
  mov xbx, [xbx].XNODE.pChild
  xor edi, edi
  .while xbx != NULL
    mov xax, xbx
    .if [xbx].XNODE.bReference != FALSE
      OCall xsi.FindNamed, NULL, [xbx].XNODE.pName
    .endif
    .if xax != NULL
      mov pNode, xax
      invoke XF_IsType, xax, $OfsCStrA("Material")
      .if eax != FALSE
        .if edi == dIndex
          mov xax, pNode
          ExitMethod
        .endif
        inc edi
      .endif
    .endif
    mov xbx, [xbx].XNODE.pNext
  .endw
  xor eax, eax
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.Load
; Purpose:    Read and parse a text .x file.
; Arguments:  Arg1: -> File name.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method XFile.Load, uses xbx xsi, pFileName:PSTRING
  local hFile:HANDLE, dSize:DWORD, dRead:DWORD

  SetObject xsi
  invoke CreateFile, pFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, \
                     FILE_ATTRIBUTE_NORMAL, 0
  .if xax == INVALID_HANDLE_VALUE
    xor eax, eax
    ExitMethod
  .endif
  mov hFile, xax
  invoke GetFileSize, hFile, NULL
  mov dSize, eax
  add eax, 1
  mov [xsi].pText, $MemAlloc(eax)
  .if xax != NULL
    invoke ReadFile, hFile, [xsi].pText, dSize, addr dRead, NULL
  .endif
  invoke CloseHandle, hFile
  mov xbx, [xsi].pText
  .if xbx == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov eax, dRead
  mov BYTE ptr [xbx + xax], 0
  OCall xsi.Parse, dRead
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.LoadMem
; Purpose:    Parse a text .x file that is in memory, e.g. an RCDATA resource. The data is copied,
;             it does not need a terminating zero.
; Arguments:  Arg1: -> Data.
;             Arg2: Size of the data in bytes.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method XFile.LoadMem, uses xbx xsi, pData:POINTER, dSize:DWORD
  SetObject xsi
  mov eax, dSize
  add eax, 1
  mov [xsi].pText, $MemAlloc(xax)
  .if xax == NULL
    xor eax, eax
    ExitMethod
  .endif
  mov xbx, xax
  invoke MemClone, xbx, pData, dSize
  mov eax, dSize
  mov BYTE ptr [xbx + xax], 0
  OCall xsi.Parse, dSize
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.Parse
; Purpose:    Parse the zero terminated text in pText into the node tree.
; Arguments:  Arg1: Text size in bytes.
; Return:     eax = TRUE if succeeded, otherwise FALSE.

Method XFile.Parse, uses xbx xsi, dSize:DWORD
  SetObject xsi
  mov xbx, [xsi].pText

  ;Header: "xof 0302txt 0032"
  .if dSize < 16 || DWORD ptr [xbx] != " fox" || DWORD ptr [xbx + 8] != " txt"
    xor eax, eax
    ExitMethod
  .endif
  add xbx, 16
  mov [xsi].pPos, xbx

  OCall xsi.NewNode, NULL, $OfsCStrA("root"), 4
  mov [xsi].pRoot, xax
  .while TRUE
    OCall xsi.NextToken
    .break .if eax == XF_TK_EOF
    .if eax == XF_TK_IDENT
      invoke StrCCompA, [xsi].pTokStart, $OfsCStrA("template"), 8
      .if eax == 0 && [xsi].dTokLen == 8
        ;Skip the template definition
        xor ebx, ebx
        .repeat
          OCall xsi.NextToken
          .break .if eax == XF_TK_EOF
          .if eax == XF_TK_LBRACE
            inc ebx
          .elseif eax == XF_TK_RBRACE
            dec ebx
          .endif
        .until ebx == 0 && eax == XF_TK_RBRACE
      .else
        OCall xsi.ParseObject, [xsi].pRoot, [xsi].pTokStart, [xsi].dTokLen
        .if eax == FALSE
          ExitMethod
        .endif
      .endif
    .endif
  .endw
  OCall xsi.Fixup, [xsi].pRoot
  MemFree [xsi].pText
  mov [xsi].pText, NULL
  mov eax, TRUE
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.NewNode
; Purpose:    Create a node and append it to the children of a parent.
; Arguments:  Arg1: -> Parent XNODE or NULL.
;             Arg2: -> Type text.
;             Arg3: Type length.
; Return:     xax -> XNODE or NULL.

Method XFile.NewNode, uses xbx xdi xsi, pParent:PXNODE, pType:POINTER, dLength:DWORD
  SetObject xsi
  OCall xsi.Alloc, sizeof XNODE
  .if xax == NULL
    ExitMethod
  .endif
  mov xbx, xax
  OCall xsi.CopyText, pType, dLength
  mov [xbx].XNODE.pType, xax
  m2m [xbx].XNODE.dFirstValue, [xsi].dValueCount, eax
  m2m [xbx].XNODE.dFirstStr, [xsi].dStringCount, eax
  mov xdi, pParent
  mov [xbx].XNODE.pParent, xdi
  .if xdi != NULL
    mov xax, [xdi].XNODE.pLastChild
    .if xax == NULL
      mov [xdi].XNODE.pChild, xbx
    .else
      mov [xax].XNODE.pNext, xbx
    .endif
    mov [xdi].XNODE.pLastChild, xbx
  .endif
  mov xax, xbx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.NextToken
; Purpose:    Read the next token.
; Arguments:  None.
; Return:     eax = XF_TK_xxx. Identifiers and strings: pTokStart, dTokLen. Numbers: r8Number.

Method XFile.NextToken, uses xbx xdi xsi
  local dDigit:DWORD, dFrac:DWORD, dExp:DWORD, bNeg:DWORD, bExpNeg:DWORD, r8Ten:REAL8

  SetObject xsi
  mov xbx, [xsi].pPos
  ;Skip white space and comments
  .while TRUE
    movzx eax, BYTE ptr [xbx]
    .if eax == 0
      mov [xsi].pPos, xbx
      xor eax, eax                                      ;XF_TK_EOF
      ExitMethod
    .endif
    .if eax <= " "
      inc xbx
      .continue
    .endif
    .if eax == "#" || (eax == "/" && BYTE ptr [xbx + 1] == "/")
      .repeat
        inc xbx
        movzx eax, BYTE ptr [xbx]
      .until eax == 0 || eax == 10
      .continue
    .endif
    .break
  .endw

  .if eax == "," || eax == ";"
    inc xbx
    mov [xsi].pPos, xbx
    mov eax, XF_TK_SEP
  .elseif eax == "{" || eax == "}"
    inc xbx
    mov [xsi].pPos, xbx
  .elseif eax == "<"
    .repeat
      inc xbx
      movzx eax, BYTE ptr [xbx]
    .until eax == 0 || eax == ">"
    .if eax != 0
      inc xbx
    .endif
    mov [xsi].pPos, xbx
    mov eax, XF_TK_GUID
  .elseif eax == '"'
    inc xbx
    mov [xsi].pTokStart, xbx
    .while BYTE ptr [xbx] != 0 && BYTE ptr [xbx] != '"'
      inc xbx
    .endw
    mov xax, xbx
    sub xax, [xsi].pTokStart
    mov [xsi].dTokLen, eax
    .if BYTE ptr [xbx] != 0
      inc xbx
    .endif
    mov [xsi].pPos, xbx
    mov eax, XF_TK_STRING
  .elseif (eax >= "0" && eax <= "9") || eax == "-" || eax == "+" || eax == "."
    ;Number: [+-]digits[.digits][(e|E)[+-]digits]
    mov bNeg, FALSE
    .if eax == "-"
      mov bNeg, TRUE
      inc xbx
    .elseif eax == "+"
      inc xbx
    .endif
    mov dFrac, 0
    mov dExp, 0
    mov bExpNeg, FALSE
    mov DWORD ptr r8Ten, 0
    mov DWORD ptr r8Ten[4], 40240000h                   ;10.0
    fldz
    .while TRUE
      movzx eax, BYTE ptr [xbx]
      .break .if eax < "0" || eax > "9"
      sub eax, "0"
      mov dDigit, eax
      fmul r8Ten
      fiadd dDigit
      inc xbx
    .endw
    .if BYTE ptr [xbx] == "."
      inc xbx
      .while TRUE
        movzx eax, BYTE ptr [xbx]
        .break .if eax < "0" || eax > "9"
        sub eax, "0"
        mov dDigit, eax
        fmul r8Ten
        fiadd dDigit
        inc dFrac
        inc xbx
      .endw
    .endif
    movzx eax, BYTE ptr [xbx]
    .if eax == "e" || eax == "E"
      inc xbx
      movzx eax, BYTE ptr [xbx]
      .if eax == "-"
        mov bExpNeg, TRUE
        inc xbx
      .elseif eax == "+"
        inc xbx
      .endif
      .while TRUE
        movzx eax, BYTE ptr [xbx]
        .break .if eax < "0" || eax > "9"
        sub eax, "0"
        imul ecx, dExp, 10
        add eax, ecx
        mov dExp, eax
        inc xbx
      .endw
    .endif
    ;Scale = 10^(exp - frac)
    mov eax, dExp
    .if bExpNeg != FALSE
      neg eax
    .endif
    sub eax, dFrac
    .if SDWORD ptr eax > 0
      .repeat
        fmul r8Ten
        dec eax
      .until ZERO?
    .elseif SDWORD ptr eax < 0
      neg eax
      .repeat
        fdiv r8Ten
        dec eax
      .until ZERO?
    .endif
    .if bNeg != FALSE
      fchs
    .endif
    fstp [xsi].r8Number
    mov [xsi].pPos, xbx
    mov eax, XF_TK_NUMBER
  .else
    ;Identifier: up to a delimiter
    mov [xsi].pTokStart, xbx
    .while TRUE
      movzx eax, BYTE ptr [xbx]
      .break .if eax <= " " || eax == "{" || eax == "}" || eax == ";" || eax == "," || \
                 eax == "<" || eax == '"'
      inc xbx
    .endw
    mov xax, xbx
    sub xax, [xsi].pTokStart
    mov [xsi].dTokLen, eax
    mov [xsi].pPos, xbx
    mov eax, XF_TK_IDENT
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     XFile.ParseObject
; Purpose:    Parse a data object after its type identifier.
; Arguments:  Arg1: -> Parent XNODE.
;             Arg2: -> Type text.
;             Arg3: Type length.
; Return:     eax = TRUE if succeeded.

Method XFile.ParseObject, uses xbx xdi xsi, pParent:PXNODE, pType:POINTER, dLength:DWORD
  local pName:POINTER, dNameLen:DWORD

  SetObject xsi
  mov pName, NULL
  OCall xsi.NextToken
  .if eax == XF_TK_IDENT
    m2m pName, [xsi].pTokStart, xax
    m2m dNameLen, [xsi].dTokLen, eax
    OCall xsi.NextToken
  .endif
  .if eax != XF_TK_LBRACE
    xor eax, eax
    ExitMethod
  .endif
  OCall xsi.NewNode, pParent, pType, dLength
  .if xax == NULL
    ExitMethod
  .endif
  mov xbx, xax
  .if pName != NULL
    OCall xsi.CopyText, pName, dNameLen
    mov [xbx].XNODE.pName, xax
  .endif

  .while TRUE
    OCall xsi.NextToken
    .if eax == XF_TK_EOF
      xor eax, eax
      ExitMethod
    .elseif eax == XF_TK_RBRACE
      .break
    .elseif eax == XF_TK_NUMBER
      .if [xbx].XNODE.pChild == NULL
        OCall xsi.AddValue
        inc [xbx].XNODE.dValues
      .endif
    .elseif eax == XF_TK_STRING
      .if [xbx].XNODE.pChild == NULL
        OCall xsi.AddString, [xsi].pTokStart, [xsi].dTokLen
        inc [xbx].XNODE.dStrings
      .endif
    .elseif eax == XF_TK_IDENT
      OCall xsi.ParseObject, xbx, [xsi].pTokStart, [xsi].dTokLen
      .if eax == FALSE
        ExitMethod
      .endif
    .elseif eax == XF_TK_LBRACE
      ;Reference: { Name } or { <GUID> } or { Name <GUID> }
      OCall xsi.NewNode, xbx, $OfsCStrA("Reference"), 9
      mov xdi, xax
      mov [xdi].XNODE.bReference, TRUE
      .repeat
        OCall xsi.NextToken
        .if eax == XF_TK_IDENT && [xdi].XNODE.pName == NULL
          OCall xsi.CopyText, [xsi].pTokStart, [xsi].dTokLen
          mov [xdi].XNODE.pName, xax
          mov eax, XF_TK_IDENT
        .endif
      .until eax == XF_TK_RBRACE || eax == XF_TK_EOF
    .endif
  .endw
  mov eax, TRUE
MethodEnd
