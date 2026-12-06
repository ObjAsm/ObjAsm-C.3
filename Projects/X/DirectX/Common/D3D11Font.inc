; ==================================================================================================
; Title:      D3D11Font.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    ObjAsm Direct3D 11 bitmap font of the DirectX demos.
; Notes:      Version C.1.0, December 2026
;               - Successor of D3D_Font, which used ID3DXFont. D3DX is gone, so the glyphs of a
;                 GDI font (characters 32..126) are drawn once into a texture atlas with
;                 antialiasing. The text is drawn as textured quads with alpha blending.
;               - Coordinates are client pixels, (0, 0) = top left corner. The y position is the
;                 top of the character cell, like ID3DXFont.
;               - Colors are D3DCOLOR values (0AARRGGBBh), the alpha component makes the text
;                 transparent.
;               - Usage: BeginText, any number of DrawAt / Draw, EndText. Between BeginText and
;                 EndText the immediate context belongs to the font. EndText resets the blend,
;                 depth/stencil and rasterizer states to their defaults.
;               - Characters outside 32..126 are drawn as "?". Line feeds start a new line.
;               - Requires Direct3D11.inc.
; ==================================================================================================


D3D11F_FIRST_CHAR   equ   32
D3D11F_LAST_CHAR    equ   126
D3D11F_CHARS        equ   D3D11F_LAST_CHAR - D3D11F_FIRST_CHAR + 1
D3D11F_ATLAS_WIDTH  equ   1024                          ;Texture width in pixels
D3D11F_MAX_CHARS    equ   2048                          ;Characters per vertex buffer batch
D3D11F_PADDING      equ   1                             ;Empty pixels around each glyph

D3D11F_GLYPH struct
  r4U0      REAL4   ?                                   ;Texture coordinates
  r4V0      REAL4   ?
  r4U1      REAL4   ?
  r4V1      REAL4   ?
  sdOffset  SDWORD  ?                                   ;Pen position to the left edge of the quad
  dWidth    DWORD   ?                                   ;Quad width in pixels
  sdAdvance SDWORD  ?                                   ;Pen movement
D3D11F_GLYPH ends

D3D11F_VERTEX struct
  r4X       REAL4   ?                                   ;Client pixels
  r4Y       REAL4   ?
  r4U       REAL4   ?
  r4V       REAL4   ?
  dColor    DWORD   ?                                   ;D3DCOLOR = B8G8R8A8_UNORM
D3D11F_VERTEX ends

.const
D3D11F_Shader \
  CHRA "cbuffer Screen : register(b0) { float4 Scale; };", 13, 10
  CHRA "Texture2D Atlas : register(t0);", 13, 10
  CHRA "SamplerState Smp : register(s0);", 13, 10
  CHRA "struct VS_IN { float2 Pos : POSITION; float2 Tex : TEXCOORD; float4 Col : COLOR; };", 13, 10
  CHRA "struct PS_IN { float4 Pos : SV_POSITION; float2 Tex : TEXCOORD; float4 Col : COLOR; };", 13, 10
  CHRA "PS_IN vs_main(VS_IN In) {", 13, 10
  CHRA "  PS_IN Out;", 13, 10
  CHRA "  Out.Pos = float4(In.Pos * Scale.xy + float2(-1.0, 1.0), 0.0, 1.0);", 13, 10
  CHRA "  Out.Tex = In.Tex; Out.Col = In.Col; return Out; }", 13, 10
  CHRA "float4 ps_main(PS_IN In) : SV_TARGET {", 13, 10
  CHRA "  return float4(In.Col.rgb, In.Col.a * Atlas.Sample(Smp, In.Tex).r); }", 13, 10
D3D11F_SHADER_SIZE equ $ - D3D11F_Shader

D3D11F_szPosition   CHRA  "POSITION", 0
D3D11F_szTexCoord   CHRA  "TEXCOORD", 0
D3D11F_szColor      CHRA  "COLOR", 0
D3D11F_Layout D3D11_INPUT_ELEMENT_DESC \
              {offset D3D11F_szPosition, 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11F_VERTEX.r4X, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11F_szTexCoord, 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D11F_VERTEX.r4U, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}, \
              {offset D3D11F_szColor, 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, D3D11F_VERTEX.dColor, \
               D3D11_INPUT_PER_VERTEX_DATA, 0}


; --------------------------------------------------------------------------------------------------
; Object:     D3D11Font
; Purpose:    Draw text with Direct3D 11.

Object D3D11Font,, Primer
  RedefineMethod    Done
  RedefineMethod    Init,           POINTER, $ObjPtr(Direct3D11), PSTRING, DWORD, DWORD

  VirtualMethod     BeginText
  VirtualMethod     Draw,           PSTRING, POINTER, DWORD, DWORD
  VirtualMethod     DrawAt,         SDWORD, SDWORD, PSTRING, DWORD
  VirtualMethod     EndText
  VirtualMethod     Flush,          DWORD
  VirtualMethod     GetTextWidth,   PSTRING

  DefineVariable    pD3D,           $ObjPtr(Direct3D11),  NULL
  DefineVariable    pGlyphs,        POINTER,    NULL    ;-> D3D11F_GLYPH array
  DefineVariable    pSRV,           POINTER,    NULL    ;ID3D11ShaderResourceView of the atlas
  DefineVariable    pVS,            POINTER,    NULL
  DefineVariable    pPS,            POINTER,    NULL
  DefineVariable    pLayout,        POINTER,    NULL
  DefineVariable    pVB,            POINTER,    NULL    ;Dynamic vertex buffer
  DefineVariable    pCB,            POINTER,    NULL    ;Scale constants
  DefineVariable    pBlend,         POINTER,    NULL
  DefineVariable    pDepth,         POINTER,    NULL
  DefineVariable    pRaster,        POINTER,    NULL
  DefineVariable    pSampler,       POINTER,    NULL
  DefineVariable    pVertex,        POINTER,    NULL    ;-> Next vertex in the mapped buffer
  DefineVariable    dCount,         DWORD,      0       ;Characters in the batch
  DefineVariable    dLineHeight,    DWORD,      0
ObjectEnd


.code
; ==================================================================================================
;    D3D11Font implementation
; ==================================================================================================

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Font.BeginText
; Purpose:    Set the pipeline state for text and map the vertex buffer.
; Arguments:  None.
; Return:     Nothing.

Method D3D11Font.BeginText, uses xbx xsi
  local pContext:POINTER, r4Scale[4]:REAL4, dStride:DWORD, dOffset:DWORD

  SetObject xsi
  .if [xsi].pVB == NULL || [xsi].pVertex != NULL
    ExitMethod
  .endif
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax

  ;Pixel to clip space: x * 2 / width - 1, 1 - y * 2 / height
  fld $CReal4(2.0)
  fidiv [xbx].$Obj(Direct3D11).dWidth
  fstp r4Scale[0]
  fld $CReal4(-2.0)
  fidiv [xbx].$Obj(Direct3D11).dHeight
  fstp r4Scale[4]
  mov DWORD ptr r4Scale[8], 0
  mov DWORD ptr r4Scale[12], 0
  ICall pContext::ID3D11DeviceContext.UpdateSubresource, [xsi].pCB, 0, NULL, addr r4Scale, 0, 0

  mov dStride, sizeof D3D11F_VERTEX
  mov dOffset, 0
  ICall pContext::ID3D11DeviceContext.IASetInputLayout, [xsi].pLayout
  ICall pContext::ID3D11DeviceContext.IASetPrimitiveTopology, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
  ICall pContext::ID3D11DeviceContext.IASetVertexBuffers, 0, 1, addr [xsi].pVB, addr dStride, \
                                                          addr dOffset
  ICall pContext::ID3D11DeviceContext.VSSetShader, [xsi].pVS, NULL, 0
  ICall pContext::ID3D11DeviceContext.VSSetConstantBuffers, 0, 1, addr [xsi].pCB
  ICall pContext::ID3D11DeviceContext.PSSetShader, [xsi].pPS, NULL, 0
  ICall pContext::ID3D11DeviceContext.PSSetShaderResources, 0, 1, addr [xsi].pSRV
  ICall pContext::ID3D11DeviceContext.PSSetSamplers, 0, 1, addr [xsi].pSampler
  ICall pContext::ID3D11DeviceContext.OMSetBlendState, [xsi].pBlend, NULL, -1
  ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, [xsi].pDepth, 0
  ICall pContext::ID3D11DeviceContext.RSSetState, [xsi].pRaster
  OCall xsi.Flush, TRUE                                 ;Map the buffer
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Font.Done
; Purpose:    Release all resources.
; Arguments:  None.
; Return:     Nothing.

Method D3D11Font.Done, uses xsi
  SetObject xsi
  SAFE_RELEASE_AND_NULLIFY [xsi].pSampler
  SAFE_RELEASE_AND_NULLIFY [xsi].pRaster
  SAFE_RELEASE_AND_NULLIFY [xsi].pDepth
  SAFE_RELEASE_AND_NULLIFY [xsi].pBlend
  SAFE_RELEASE_AND_NULLIFY [xsi].pCB
  SAFE_RELEASE_AND_NULLIFY [xsi].pVB
  SAFE_RELEASE_AND_NULLIFY [xsi].pLayout
  SAFE_RELEASE_AND_NULLIFY [xsi].pPS
  SAFE_RELEASE_AND_NULLIFY [xsi].pVS
  SAFE_RELEASE_AND_NULLIFY [xsi].pSRV
  .if [xsi].pGlyphs != NULL
    MemFree [xsi].pGlyphs
    mov [xsi].pGlyphs, NULL
  .endif
  ACall xsi.Done
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Font.Draw
; Purpose:    Draw a line of text aligned in a rectangle.
; Arguments:  Arg1: -> Text.
;             Arg2: -> RECT (client pixels).
;             Arg3: DT_LEFT, DT_CENTER or DT_RIGHT combined with DT_TOP, DT_VCENTER or DT_BOTTOM.
;             Arg4: D3DCOLOR.
; Return:     Nothing.

Method D3D11Font.Draw, uses xbx xsi, pText:PSTRING, pRect:POINTER, dFlags:DWORD, dColor:DWORD
  local sdX:SDWORD, sdY:SDWORD

  SetObject xsi
  mov xbx, pRect
  ;Horizontal
  mov eax, [xbx].RECT.left
  mov sdX, eax
  .if dFlags & (DT_CENTER or DT_RIGHT)
    OCall xsi.GetTextWidth, pText
    mov ecx, [xbx].RECT.right
    sub ecx, [xbx].RECT.left
    sub ecx, eax                                        ;Free space
    .if dFlags & DT_CENTER
      sar ecx, 1
    .endif
    add sdX, ecx
  .endif
  ;Vertical
  mov eax, [xbx].RECT.top
  mov sdY, eax
  .if dFlags & (DT_VCENTER or DT_BOTTOM)
    mov ecx, [xbx].RECT.bottom
    sub ecx, [xbx].RECT.top
    sub ecx, [xsi].dLineHeight
    .if dFlags & DT_VCENTER
      sar ecx, 1
    .endif
    add sdY, ecx
  .endif
  OCall xsi.DrawAt, sdX, sdY, pText, dColor
MethodEnd

;Write a vertex: xcx -> vertex buffer, xbx -> D3D11F_GLYPH, edx = color
FONT_VERTEX macro Index, X, Y, U, V
  mov eax, X
  mov [xcx + Index*sizeof D3D11F_VERTEX].D3D11F_VERTEX.r4X, eax
  mov eax, Y
  mov [xcx + Index*sizeof D3D11F_VERTEX].D3D11F_VERTEX.r4Y, eax
  mov eax, [xbx].D3D11F_GLYPH.U
  mov [xcx + Index*sizeof D3D11F_VERTEX].D3D11F_VERTEX.r4U, eax
  mov eax, [xbx].D3D11F_GLYPH.V
  mov [xcx + Index*sizeof D3D11F_VERTEX].D3D11F_VERTEX.r4V, eax
  mov [xcx + Index*sizeof D3D11F_VERTEX].D3D11F_VERTEX.dColor, edx
endm

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Font.DrawAt
; Purpose:    Draw text at a position.
; Arguments:  Arg1: x of the left edge (client pixels).
;             Arg2: y of the top of the first line.
;             Arg3: -> Text.
;             Arg4: D3DCOLOR.
; Return:     Nothing.

Method D3D11Font.DrawAt, uses xbx xdi xsi, sdX:SDWORD, sdY:SDWORD, pText:PSTRING, dColor:DWORD
  local sdPenX:SDWORD, sdPenY:SDWORD, r4X0:REAL4, r4Y0:REAL4, r4X1:REAL4, r4Y1:REAL4

  SetObject xsi
  .if [xsi].pVertex == NULL
    ExitMethod                                          ;BeginText is missing
  .endif
  m2m sdPenX, sdX, eax
  m2m sdPenY, sdY, eax
  mov xdi, pText
  .while TRUE
    movzx eax, CHR ptr [xdi]
    add xdi, sizeof CHR
    .break .if eax == 0
    .if eax == 10                                       ;Line feed
      m2m sdPenX, sdX, ecx
      mov ecx, [xsi].dLineHeight
      add sdPenY, ecx
      .continue
    .endif
    .continue .if eax == 13
    .if eax < D3D11F_FIRST_CHAR || eax > D3D11F_LAST_CHAR
      mov eax, "?"
    .endif
    sub eax, D3D11F_FIRST_CHAR
    imul eax, sizeof D3D11F_GLYPH
    mov xbx, [xsi].pGlyphs
    add xbx, xax                                        ;xbx -> D3D11F_GLYPH

    .if [xsi].dCount >= D3D11F_MAX_CHARS
      OCall xsi.Flush, TRUE
    .endif

    ;Quad corners
    mov eax, sdPenX
    add eax, [xbx].D3D11F_GLYPH.sdOffset
    cvtsi2ss xmm0, eax
    movss r4X0, xmm0
    add eax, [xbx].D3D11F_GLYPH.dWidth
    cvtsi2ss xmm0, eax
    movss r4X1, xmm0
    mov eax, sdPenY
    cvtsi2ss xmm0, eax
    movss r4Y0, xmm0
    add eax, [xsi].dLineHeight
    cvtsi2ss xmm0, eax
    movss r4Y1, xmm0

    ;Two triangles: (x0,y0) (x1,y0) (x0,y1) and (x1,y0) (x1,y1) (x0,y1)
    mov xcx, [xsi].pVertex
    mov edx, dColor
    FONT_VERTEX 0, r4X0, r4Y0, r4U0, r4V0
    FONT_VERTEX 1, r4X1, r4Y0, r4U1, r4V0
    FONT_VERTEX 2, r4X0, r4Y1, r4U0, r4V1
    FONT_VERTEX 3, r4X1, r4Y0, r4U1, r4V0
    FONT_VERTEX 4, r4X1, r4Y1, r4U1, r4V1
    FONT_VERTEX 5, r4X0, r4Y1, r4U0, r4V1
    add xcx, 6*sizeof D3D11F_VERTEX
    mov [xsi].pVertex, xcx
    inc [xsi].dCount

    mov eax, [xbx].D3D11F_GLYPH.sdAdvance
    add sdPenX, eax
  .endw
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Font.EndText
; Purpose:    Draw the pending characters and reset the states to their defaults.
; Arguments:  None.
; Return:     Nothing.

Method D3D11Font.EndText, uses xbx xsi
  local pContext:POINTER

  SetObject xsi
  .if [xsi].pVertex == NULL
    ExitMethod
  .endif
  OCall xsi.Flush, FALSE
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  ICall pContext::ID3D11DeviceContext.OMSetBlendState, NULL, NULL, -1
  ICall pContext::ID3D11DeviceContext.OMSetDepthStencilState, NULL, 0
  ICall pContext::ID3D11DeviceContext.RSSetState, NULL
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Font.Flush
; Purpose:    Unmap the vertex buffer, draw its characters and optionally map it again.
; Arguments:  Arg1: TRUE to map the buffer again.
; Return:     Nothing.

Method D3D11Font.Flush, uses xbx xsi, bMap:DWORD
  local pContext:POINTER, Mapped:D3D11_MAPPED_SUBRESOURCE

  SetObject xsi
  mov xbx, [xsi].pD3D
  m2m pContext, [xbx].$Obj(Direct3D11).pContext, xax
  .if [xsi].pVertex != NULL
    ICall pContext::ID3D11DeviceContext.Unmap, [xsi].pVB, 0
    mov [xsi].pVertex, NULL
    mov eax, [xsi].dCount
    .if eax != 0
      lea eax, [eax + 2*eax]
      add eax, eax                                      ;6 vertices per character
      ICall pContext::ID3D11DeviceContext.Draw, eax, 0
    .endif
  .endif
  mov [xsi].dCount, 0
  .if bMap != FALSE
    ICall pContext::ID3D11DeviceContext.Map, [xsi].pVB, 0, D3D11_MAP_WRITE_DISCARD, 0, addr Mapped
    .if SUCCEEDED(eax)
      m2m [xsi].pVertex, Mapped.pData, xax
    .endif
  .endif
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Font.GetTextWidth
; Purpose:    Return the width of the first line of a text.
; Arguments:  Arg1: -> Text.
; Return:     eax = Width in pixels.

Method D3D11Font.GetTextWidth, uses xbx, pText:PSTRING
  SetObject xcx
  mov xbx, [xcx].pGlyphs
  mov xcx, pText
  xor edx, edx
  .while TRUE
    movzx eax, CHR ptr [xcx]
    add xcx, sizeof CHR
    .break .if eax == 0 || eax == 10
    .continue .if eax == 13
    .if eax < D3D11F_FIRST_CHAR || eax > D3D11F_LAST_CHAR
      mov eax, "?"
    .endif
    sub eax, D3D11F_FIRST_CHAR
    imul eax, sizeof D3D11F_GLYPH
    add edx, [xbx + xax].D3D11F_GLYPH.sdAdvance
  .endw
  mov eax, edx
MethodEnd

; --------------------------------------------------------------------------------------------------
; Method:     D3D11Font.Init
; Purpose:    Create the glyph atlas of a GDI font and the pipeline objects.
; Arguments:  Arg1: -> Owner.
;             Arg2: -> Direct3D11 object.
;             Arg3: -> Font face name, e.g. "Arial".
;             Arg4: Character cell height in pixels.
;             Arg5: Font weight (FW_NORMAL, FW_BOLD, ...).
; Return:     eax = HRESULT.

Method D3D11Font.Init, uses xbx xdi xsi, pOwner:POINTER, pD3D:$ObjPtr(Direct3D11), \
                                         pFaceName:PSTRING, dHeight:DWORD, dWeight:DWORD
  local hDC:HDC, hFont:HFONT, hPrevFont:HFONT, hBmp:HBITMAP, hPrevBmp:HBITMAP, pBits:POINTER
  local TM:TEXTMETRIC, ABCs[D3D11F_CHARS]:ABC, dChar:DWORD, sdCellX:SDWORD, sdCellY:SDWORD
  local dTexHeight:DWORD, BMI:BITMAPINFO, pTexels:POINTER, pDevice:POINTER, hResult:DWORD
  local TD:D3D11_TEXTURE2D_DESC, SD:D3D11_SUBRESOURCE_DATA, pTexture:POINTER
  local pBlob:POINTER, pCode:POINTER, xCodeSize:XWORD, BD:D3D11_BLEND_DESC
  local DSD:D3D11_DEPTH_STENCIL_DESC, RD:D3D11_RASTERIZER_DESC, SmpD:D3D11_SAMPLER_DESC
  local wChar:WORD

  SetObject xsi
  ACall xsi.Init, pOwner
  m2m [xsi].pD3D, pD3D, xax
  mov xax, pD3D
  m2m pDevice, [xax].$Obj(Direct3D11).pDevice, xcx
  mov hResult, E_FAIL

  mov [xsi].pGlyphs, $MemAlloc(D3D11F_CHARS*sizeof D3D11F_GLYPH, MEM_INIT_ZERO)
  .if xax == NULL
    mov eax, E_OUTOFMEMORY
    ExitMethod
  .endif

  ;Font metrics
  mov hDC, $invoke(CreateCompatibleDC, 0)
  invoke CreateFont, dHeight, 0, 0, 0, dWeight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, \
                     OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, \
                     DEFAULT_PITCH or FF_DONTCARE, pFaceName
  mov hFont, xax
  mov hPrevFont, $invoke(SelectObject, hDC, hFont)
  invoke GetTextMetrics, hDC, addr TM
  m2m [xsi].dLineHeight, TM.tmHeight, eax
  invoke GetCharABCWidths, hDC, D3D11F_FIRST_CHAR, D3D11F_LAST_CHAR, addr ABCs
  .if eax == FALSE                                      ;Not a TrueType font
    xor ebx, ebx
    .while ebx < D3D11F_CHARS
      imul edi, ebx, sizeof ABC
      lea ecx, [ebx + D3D11F_FIRST_CHAR]
      mov dChar, ecx
      invoke GetCharWidth32, hDC, dChar, dChar, addr ABCs[xdi].abcB
      mov ABCs[xdi].abcA, 0
      mov ABCs[xdi].abcC, 0
      inc ebx
    .endw
  .endif

  ;Atlas layout: rows of D3D11F_ATLAS_WIDTH pixels
  mov sdCellX, 0
  mov sdCellY, 0
  xor ebx, ebx
  .while ebx < D3D11F_CHARS
    imul edi, ebx, sizeof ABC
    imul eax, ebx, sizeof D3D11F_GLYPH
    mov xcx, [xsi].pGlyphs
    add xcx, xax                                        ;xcx -> D3D11F_GLYPH
    mov eax, ABCs[xdi].abcB
    .if eax == 0
      inc eax
    .endif
    add eax, 2*D3D11F_PADDING
    mov [xcx].D3D11F_GLYPH.dWidth, eax
    mov edx, sdCellX
    add edx, eax
    .if edx > D3D11F_ATLAS_WIDTH                        ;Next row
      mov sdCellX, 0
      mov edx, [xsi].dLineHeight
      add edx, 2*D3D11F_PADDING
      add sdCellY, edx
    .endif
    mov eax, ABCs[xdi].abcA
    sub eax, D3D11F_PADDING
    mov [xcx].D3D11F_GLYPH.sdOffset, eax
    mov eax, ABCs[xdi].abcA
    add eax, ABCs[xdi].abcB
    add eax, ABCs[xdi].abcC
    mov [xcx].D3D11F_GLYPH.sdAdvance, eax
    ;Keep the cell position in the texture coordinates for now (integers)
    m2m [xcx].D3D11F_GLYPH.r4U0, sdCellX, eax
    m2m [xcx].D3D11F_GLYPH.r4V0, sdCellY, eax
    mov eax, [xcx].D3D11F_GLYPH.dWidth
    add sdCellX, eax
    inc ebx
  .endw
  mov eax, sdCellY
  add eax, [xsi].dLineHeight
  add eax, 2*D3D11F_PADDING
  mov dTexHeight, eax

  ;Draw the glyphs white on black into a top-down 32 bit DIB
  invoke MemZero, addr BMI, sizeof BMI
  mov BMI.bmiHeader.biSize, sizeof BITMAPINFOHEADER
  mov BMI.bmiHeader.biWidth, D3D11F_ATLAS_WIDTH
  mov eax, dTexHeight
  neg eax
  mov BMI.bmiHeader.biHeight, eax
  mov BMI.bmiHeader.biPlanes, 1
  mov BMI.bmiHeader.biBitCount, 32
  mov BMI.bmiHeader.biCompression, BI_RGB
  invoke CreateDIBSection, hDC, addr BMI, DIB_RGB_COLORS, addr pBits, 0, 0
  mov hBmp, xax
  .if xax == 0
    jmp @@Cleanup
  .endif
  mov hPrevBmp, $invoke(SelectObject, hDC, hBmp)
  invoke SetBkMode, hDC, TRANSPARENT
  invoke SetTextColor, hDC, 00FFFFFFh
  xor ebx, ebx
  .while ebx < D3D11F_CHARS
    imul edi, ebx, sizeof ABC
    imul eax, ebx, sizeof D3D11F_GLYPH
    mov xcx, [xsi].pGlyphs
    add xcx, xax
    mov eax, [xcx].D3D11F_GLYPH.r4U0                    ;Cell x
    add eax, D3D11F_PADDING
    sub eax, ABCs[xdi].abcA
    mov sdCellX, eax
    mov eax, [xcx].D3D11F_GLYPH.r4V0                    ;Cell y
    add eax, D3D11F_PADDING
    mov sdCellY, eax
    lea eax, [ebx + D3D11F_FIRST_CHAR]
    mov wChar, ax
    invoke TextOutW, hDC, sdCellX, sdCellY, addr wChar, 1
    inc ebx
  .endw
  invoke GdiFlush

  ;Texture coordinates
  xor ebx, ebx
  mov xcx, [xsi].pGlyphs
  .while ebx < D3D11F_CHARS
    fild DWORD ptr [xcx].D3D11F_GLYPH.r4U0
    fld st(0)
    fiadd [xcx].D3D11F_GLYPH.dWidth
    fdiv $CReal4(1024.0)
    fstp [xcx].D3D11F_GLYPH.r4U1
    fdiv $CReal4(1024.0)
    fstp [xcx].D3D11F_GLYPH.r4U0
    fild DWORD ptr [xcx].D3D11F_GLYPH.r4V0
    fld st(0)
    fiadd [xsi].dLineHeight
    fidiv dTexHeight
    fstp [xcx].D3D11F_GLYPH.r4V1
    fidiv dTexHeight
    fstp [xcx].D3D11F_GLYPH.r4V0
    add xcx, sizeof D3D11F_GLYPH
    inc ebx
  .endw

  ;One byte per texel: the coverage (green channel)
  mov eax, dTexHeight
  shl eax, 10                                           ;* D3D11F_ATLAS_WIDTH
  mov pTexels, $MemAlloc(eax)
  .if xax != NULL
    mov xdi, xax
    mov xcx, pBits
    mov eax, dTexHeight
    shl eax, 10
    mov edx, eax
    .while edx != 0
      mov al, [xcx + 1]
      mov [xdi], al
      add xcx, 4
      inc xdi
      dec edx
    .endw
  .endif
  invoke SelectObject, hDC, hPrevBmp
  invoke DeleteObject, hBmp
  .if pTexels == NULL
    jmp @@Cleanup
  .endif

  ;Atlas texture and its view
  invoke MemZero, addr TD, sizeof TD
  mov TD.Width_, D3D11F_ATLAS_WIDTH
  m2m TD.Height, dTexHeight, eax
  mov TD.MipLevels, 1
  mov TD.ArraySize, 1
  mov TD.Format, DXGI_FORMAT_R8_UNORM
  mov TD.SampleDesc.Count, 1
  mov TD.Usage, D3D11_USAGE_IMMUTABLE
  mov TD.BindFlags, D3D11_BIND_SHADER_RESOURCE
  m2m SD.pSysMem, pTexels, xax
  mov SD.SysMemPitch, D3D11F_ATLAS_WIDTH
  mov SD.SysMemSlicePitch, 0
  ICall pDevice::ID3D11Device.CreateTexture2D, addr TD, addr SD, addr pTexture
  mov hResult, eax
  MemFree pTexels
  .if SDWORD ptr hResult < 0
    jmp @@Cleanup
  .endif
  ICall pDevice::ID3D11Device.CreateShaderResourceView, pTexture, NULL, addr [xsi].pSRV
  mov hResult, eax
  ICall pTexture::ID3D11Texture2D.Release
  .if SDWORD ptr hResult < 0
    mov [xsi].pSRV, NULL
    jmp @@Cleanup
  .endif

  ;Shaders and input layout
  mov xbx, [xsi].pD3D
  OCall xbx::Direct3D11.CompileShader, offset D3D11F_Shader, D3D11F_SHADER_SIZE, \
                                       $OfsCStrA("vs_main"), $OfsCStrA("vs_4_0"), addr pBlob
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Cleanup
  .endif
  mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
  mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
  ICall pDevice::ID3D11Device.CreateVertexShader, pCode, xCodeSize, NULL, addr [xsi].pVS
  mov hResult, eax
  .if SUCCEEDED(eax)
    ICall pDevice::ID3D11Device.CreateInputLayout, offset D3D11F_Layout, lengthof D3D11F_Layout, \
                                                   pCode, xCodeSize, addr [xsi].pLayout
    mov hResult, eax
  .endif
  ICall pBlob::ID3D10Blob.Release
  .if SDWORD ptr hResult < 0
    jmp @@Cleanup
  .endif
  OCall xbx::Direct3D11.CompileShader, offset D3D11F_Shader, D3D11F_SHADER_SIZE, \
                                       $OfsCStrA("ps_main"), $OfsCStrA("ps_4_0"), addr pBlob
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Cleanup
  .endif
  mov pCode, $ICall(pBlob::ID3D10Blob.GetBufferPointer)
  mov xCodeSize, $ICall(pBlob::ID3D10Blob.GetBufferSize)
  ICall pDevice::ID3D11Device.CreatePixelShader, pCode, xCodeSize, NULL, addr [xsi].pPS
  mov hResult, eax
  ICall pBlob::ID3D10Blob.Release
  .if SDWORD ptr hResult < 0
    jmp @@Cleanup
  .endif

  ;Buffers
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_VERTEX_BUFFER, \
                                      D3D11F_MAX_CHARS*6*sizeof D3D11F_VERTEX, NULL, \
                                      D3D11_USAGE_DYNAMIC, addr [xsi].pVB
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Cleanup
  .endif
  OCall xbx::Direct3D11.CreateBuffer, D3D11_BIND_CONSTANT_BUFFER, 4*sizeof REAL4, NULL, \
                                      D3D11_USAGE_DEFAULT, addr [xsi].pCB
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Cleanup
  .endif

  ;States: alpha blending, no depth test, no culling, point sampling (texels map 1:1)
  invoke MemZero, addr BD, sizeof BD
  mov BD.RenderTarget[0].BlendEnable, TRUE
  mov BD.RenderTarget[0].SrcBlend, D3D11_BLEND_SRC_ALPHA
  mov BD.RenderTarget[0].DestBlend, D3D11_BLEND_INV_SRC_ALPHA
  mov BD.RenderTarget[0].BlendOp, D3D11_BLEND_OP_ADD
  mov BD.RenderTarget[0].SrcBlendAlpha, D3D11_BLEND_ONE
  mov BD.RenderTarget[0].DestBlendAlpha, D3D11_BLEND_INV_SRC_ALPHA
  mov BD.RenderTarget[0].BlendOpAlpha, D3D11_BLEND_OP_ADD
  mov BD.RenderTarget[0].RenderTargetWriteMask, D3D11_COLOR_WRITE_ENABLE_ALL
  ICall pDevice::ID3D11Device.CreateBlendState, addr BD, addr [xsi].pBlend
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Cleanup
  .endif

  invoke MemZero, addr DSD, sizeof DSD
  mov DSD.DepthEnable, FALSE
  mov DSD.DepthWriteMask, D3D11_DEPTH_WRITE_MASK_ZERO
  mov DSD.DepthFunc, D3D11_COMPARISON_ALWAYS
  mov DSD.StencilReadMask, 0FFh
  mov DSD.StencilWriteMask, 0FFh
  mov DSD.FrontFace.StencilFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilDepthFailOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilPassOp, D3D11_STENCIL_OP_KEEP
  mov DSD.FrontFace.StencilFunc, D3D11_COMPARISON_ALWAYS
  invoke MemClone, addr DSD.BackFace, addr DSD.FrontFace, sizeof D3D11_DEPTH_STENCILOP_DESC
  ICall pDevice::ID3D11Device.CreateDepthStencilState, addr DSD, addr [xsi].pDepth
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Cleanup
  .endif

  invoke MemZero, addr RD, sizeof RD
  mov RD.FillMode, D3D11_FILL_SOLID
  mov RD.CullMode, D3D11_CULL_NONE
  mov RD.DepthClipEnable, TRUE
  ICall pDevice::ID3D11Device.CreateRasterizerState, addr RD, addr [xsi].pRaster
  mov hResult, eax
  .if FAILED(eax)
    jmp @@Cleanup
  .endif

  invoke MemZero, addr SmpD, sizeof SmpD
  mov SmpD.Filter, D3D11_FILTER_MIN_MAG_MIP_POINT
  mov SmpD.AddressU, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SmpD.AddressV, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SmpD.AddressW, D3D11_TEXTURE_ADDRESS_CLAMP
  mov SmpD.ComparisonFunc, D3D11_COMPARISON_NEVER
  mov SmpD.MaxLOD, 7F7FFFFFh                           ;D3D11_FLOAT32_MAX
  ICall pDevice::ID3D11Device.CreateSamplerState, addr SmpD, addr [xsi].pSampler
  mov hResult, eax

@@Cleanup:
  invoke SelectObject, hDC, hPrevFont
  invoke DeleteObject, hFont
  invoke DeleteDC, hDC
  mov eax, hResult
MethodEnd
