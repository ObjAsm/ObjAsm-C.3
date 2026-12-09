; ==================================================================================================
; Title:      MStr.inc
; Author:     G. Friedrich
; Version:    C.1.5
; Purpose:    ObjAsm Managed String (MStr) macros.
; Notes:      Version C.1.0, January 2023
;               - Initial release.
;             Version C.1.1, November 2026
;               - $MStrInit: wrong ifnb symbol, empty init, ecx computed after the fill.
;               - $Ofs(C|D|T)MStr(A|W): unique payload label per invocation.
;               - MStrA/MStrW: header fields written using MemBlockHeader offsets.
;               - $MStr: header size no longer counted twice.
;               - MStrNewFromMem: unsigned max, parameters saved before the call.
;               - MStrCat: dSize after realloc, self-concatenation, empty destination.
;               - MStrCatChr: char count, complete local header.
;               - MStrMid: clamping, wide ZTC, empty result, NULL checks.
;               - MStrLength: returns chars for wide strings.
;               - MStrRTrim/MStrLTrim/MStrTrim: no source modification, correct ZTC handling.
;             Version C.1.2, November 2026
;               - MStrCat: growing a dynamic MStr allocates a new MemBlock and frees the old one
;                 instead of a heap realloc (wOffset/alignment safe).
;               - Documentation aligned with MemBlock.inc C.1.1.
;               - MStr(B) aliases documented as NOT COM BSTR compatible.
;               - MStrMid: count is no longer clamped before a negative start is applied
;                 (Mid(-100, MSTR_ALL) returned an empty MStr instead of the whole MStr).
;             Version C.1.3, November 2026
;               - TMStr: .SegTestIsol replaced by .SegTextAlign (read only, not merged by the
;                 linker). Flags = 0 and same arguments as CMStr (no MinFreeSize).
;               - Comments corrected and completed.
;             Version C.1.4, November 2026
;               - MStrNewFromStr and MStrCatStr added: work with regular zero terminated strings
;                 as source (file names, API results, ...).
;             Version C.1.5, November 2026
;               - Renamed from MStrProcs.inc. The procedures moved to ObjMem
;                 (Common\MStr*_X.inc / MStr*_TX.inc), their prototypes to ObjMem.inc.
;                 This file contains only the macros and requires the MemBlock definitions.
; ==================================================================================================


ifndef MSTR_INC                                         ;Include only once
MSTR_INC equ 1


MSTR_ALL equ 7FFFFFFFh

MStrFree_X textequ <MemBlockFree_X>


; --------------------------------------------------------------------------------------------------
; Macro:      MStrAddZTC (internal)
; Purpose:    Append a ZTC to a freshly created MStr and include it in dUsed.
; Arguments:  None. xax -> MemBlock.bPayload or NULL.
; Return:     Nothing. Uses ecx.
; Note:       The payload capacity must be at least dUsed + sizeof(CHR).

MStrAddZTC macro
  .if xax != NULL
    mov ecx, [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed
    add [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed, sizeof(CHR)
    m2z CHR ptr [xax + xcx]
  .endif
endm

; --------------------------------------------------------------------------------------------------
; Macro:      MStrA / MStrW
; Purpose:    Build a MemBlock structure in the current segment.
; Arguments:  Arg1: (optional) MemBlock flags (MBF_xxx)
;             Arg2: (optional) Minimal free payload size in bytes (also for WIDE strings).
;             Arg3: Symbol name.
;             Arg4: Quoted text that fills the payload.
; Return:     Symbol reference to the payload.
; Notes:      - Quotation marks can be used as usual. See example.
;             - Partial input strings can be separated by commas.
;             - Break input lines with "\".
;             - Empty input strings ("" or '') cause an error.
;             - Numeric inputs in word range are possible.
;             - "!" is the MASM escape character. Use its numeric value instead, e.g. "A", 21h.
;             - sizeof and length of directives work with this macro.
;             - The payload size is rounded up to MEMBLOCK_PAYLOAD_GRANULARITY and leaves at
;               least 1 free byte.
; Example:    MStrA MBF_WRITABLE, 100, MyString, "Hello World", CRLF

MStrA macro Flags:=<0>, MinFreeSize:=<0>, TextReference:req, QuotedText:vararg
  org $ + MEMBLOCK_HEADER_SIZE                          ;;Reserve room for the header
  align MEMBLOCK_PAYLOAD_ALIGNMENT
  ??MemBlockPayloadPosition = $                         ;;Remember this position
  StringA <TextReference>, <QuotedText>                 ;;Set MemBlock.bPayload = ANSI String
  ??Size = ((??StrSize + MinFreeSize + MEMBLOCK_PAYLOAD_GRANULARITY)/ \
            MEMBLOCK_PAYLOAD_GRANULARITY)*MEMBLOCK_PAYLOAD_GRANULARITY
  ;;Write the header fields using the structure offsets (independent of layout and padding)
  org ??MemBlockPayloadPosition - MEMBLOCK_HEADER_SIZE + MemBlockHeader.wOffset
  dw 0                                                  ;;wOffset = 0
  org ??MemBlockPayloadPosition - MEMBLOCK_HEADER_SIZE + MemBlockHeader.wFlags
  dw Flags                                              ;;wFlags
  org ??MemBlockPayloadPosition - MEMBLOCK_HEADER_SIZE + MemBlockHeader.dSize
  dd ??Size                                             ;;dSize
  org ??MemBlockPayloadPosition - MEMBLOCK_HEADER_SIZE + MemBlockHeader.dUsed
  dd ??StrSize                                          ;;dUsed
  org ??MemBlockPayloadPosition + ??Size
endm

MStrW macro Flags:=<0>, MinFreeSize:=<0>, TextReference:req, QuotedText:vararg
  org $ + MEMBLOCK_HEADER_SIZE                          ;;Reserve room for the header
  align MEMBLOCK_PAYLOAD_ALIGNMENT
  ??MemBlockPayloadPosition = $                         ;;Remember this position
  StringW <TextReference>, <QuotedText>                 ;;Set MemBlock.bPayload = WIDE String
  ??Size = ((??StrSize + MinFreeSize + MEMBLOCK_PAYLOAD_GRANULARITY)/ \
            MEMBLOCK_PAYLOAD_GRANULARITY)*MEMBLOCK_PAYLOAD_GRANULARITY
  ;;Write the header fields using the structure offsets (independent of layout and padding)
  org ??MemBlockPayloadPosition - MEMBLOCK_HEADER_SIZE + MemBlockHeader.wOffset
  dw 0                                                  ;;wOffset = 0
  org ??MemBlockPayloadPosition - MEMBLOCK_HEADER_SIZE + MemBlockHeader.wFlags
  dw Flags                                              ;;wFlags
  org ??MemBlockPayloadPosition - MEMBLOCK_HEADER_SIZE + MemBlockHeader.dSize
  dd ??Size                                             ;;dSize
  org ??MemBlockPayloadPosition - MEMBLOCK_HEADER_SIZE + MemBlockHeader.dUsed
  dd ??StrSize                                          ;;dUsed
  org ??MemBlockPayloadPosition + ??Size
endm

; --------------------------------------------------------------------------------------------------
; Macro:      CMStr(A|B|W) / $OfsCMStr(A|B|W)
; Purpose:    Construct a read only MemBlock structure in the constant segment.
; Arguments:  CMStr:      Arg1: Symbol name.
;                         Arg2: Quoted string that fills the payload.
;             $OfsCMStr:  Arg1: Quoted string that fills the payload.
; Return:     Symbol reference to the payload or offset to the payload.
; Notes:      - Quotation marks can be used as usual. See example.
;             - Partial input strings can be separated by commas.
;             - Break input lines with "\".
;             - Empty input strings ("" or '') cause an error.
;             - Numeric inputs in word range are possible.
;             - "!" is the MASM escape character. Use its numeric value instead, e.g. "A", 21h.
;             - sizeof and length of directives work with this macro.
; Example:    mov xax, $OfsCMStrA("Hello World", CRLF)

CMStrA macro TextReference:req, QuotedText:vararg
  public TextReference
  .SegConst
    MStrA 0, 0, <TextReference>, <QuotedText>
  .SegRestore
endm

$OfsCMStrA macro QuotedText:vararg
  local PayloadLabel
  .SegConst
    MStrA 0, 0, <PayloadLabel>, <QuotedText>
  .SegRestore
  exitm <offset PayloadLabel>
endm


CMStrW macro TextReference:req, QuotedText:vararg
  public TextReference
  .SegConst
    MStrW 0, 0, <TextReference>, <QuotedText>
  .SegRestore
endm

$OfsCMStrW macro QuotedText:vararg
  local PayloadLabel
  .SegConst
    MStrW 0, 0, <PayloadLabel>, <QuotedText>
  .SegRestore
  exitm <offset PayloadLabel>
endm


CMStrB textequ <CMStrW>                                ;;Not a COM BSTR (dUsed includes ZTC)
$OfsCMStrB textequ <$OfsCMStrW>

if TARGET_STR_TYPE eq STR_TYPE_ANSI
  CMStr textequ <CMStrA>
  $OfsCMStr textequ <$OfsCMStrA>
else
  CMStr textequ <CMStrW>                                ;;WIDE (and BSTR) targets
  $OfsCMStr textequ <$OfsCMStrW>
endif


; --------------------------------------------------------------------------------------------------
; Macro:      DMStr(A|B|W) / $OfsDMStr(A|B|W)
; Purpose:    Construct a writable MemBlock structure in the data segment.
; Arguments:  DMStr:      Arg1: Minimal free payload size.
;                         Arg2: Symbol name.
;                         Arg3: Quoted string that fills the payload.
;             $OfsDMStr:  Arg1: Minimal free payload size.
;                         Arg2: Quoted string that fills the payload.
; Return:     Symbol reference to the payload or offset to the payload.
; Notes:      - Minimal free payload size in bytes (also for WIDE strings).
;             - Text notes: see CMStr.
; Example:    mov xax, $OfsDMStrA(100, "Hello World", CRLF)

DMStrA macro MinFreeSize:req, TextReference:req, QuotedText:vararg
  public TextReference
  .SegData
    MStrA MBF_WRITABLE, MinFreeSize, <TextReference>, <QuotedText>
  .SegRestore
endm

$OfsDMStrA macro MinFreeSize:req, QuotedText:vararg
  local PayloadLabel
  .SegData
    MStrA MBF_WRITABLE, MinFreeSize, <PayloadLabel>, <QuotedText>
  .SegRestore
  exitm <offset PayloadLabel>
endm


DMStrW macro MinFreeSize:req, TextReference:req, QuotedText:vararg
  public TextReference
  .SegData
    MStrW MBF_WRITABLE, MinFreeSize, <TextReference>, <QuotedText>
  .SegRestore
endm

$OfsDMStrW macro MinFreeSize:req, QuotedText:vararg
  local PayloadLabel
  .SegData
    MStrW MBF_WRITABLE, MinFreeSize, <PayloadLabel>, <QuotedText>
  .SegRestore
  exitm <offset PayloadLabel>
endm


DMStrB textequ <DMStrW>                                ;;Not a COM BSTR (dUsed includes ZTC)
$OfsDMStrB textequ <$OfsDMStrW>

if TARGET_STR_TYPE eq STR_TYPE_ANSI
  DMStr textequ <DMStrA>
  $OfsDMStr textequ <$OfsDMStrA>
else
  DMStr textequ <DMStrW>                                ;;WIDE (and BSTR) targets
  $OfsDMStr textequ <$OfsDMStrW>
endif


; --------------------------------------------------------------------------------------------------
; Macro:      TMStr(A|B|W) / $OfsTMStr(A|B|W)
; Purpose:    Construct a read only MemBlock structure in the aligned text segment (SEG_TEXT_ALIGN).
;             This segment is not merged by the linker, so the payload alignment is preserved.
; Arguments:  TMStr:      Arg1: Symbol name.
;                         Arg2: Quoted string that fills the payload.
;             $OfsTMStr:  Arg1: Quoted string that fills the payload.
; Return:     Symbol reference to the payload or offset to the payload.
; Notes:      - The MStr is read only (wFlags = 0). MStrCat & co. always return a new MStr.
;             - Text notes: see CMStr.
; Example:    mov xax, $OfsTMStrA("Hello World", CRLF)

TMStrA macro TextReference:req, QuotedText:vararg
  public TextReference
  .SegTextAlign
    MStrA 0, 0, <TextReference>, <QuotedText>
  .SegRestore
endm

$OfsTMStrA macro QuotedText:vararg
  local PayloadLabel
  .SegTextAlign
    MStrA 0, 0, <PayloadLabel>, <QuotedText>
  .SegRestore
  exitm <offset PayloadLabel>
endm


TMStrW macro TextReference:req, QuotedText:vararg
  public TextReference
  .SegTextAlign
    MStrW 0, 0, <TextReference>, <QuotedText>
  .SegRestore
endm

$OfsTMStrW macro QuotedText:vararg
  local PayloadLabel
  .SegTextAlign
    MStrW 0, 0, <PayloadLabel>, <QuotedText>
  .SegRestore
  exitm <offset PayloadLabel>
endm


TMStrB textequ <TMStrW>                                ;;Not a COM BSTR (dUsed includes ZTC)
$OfsTMStrB textequ <$OfsTMStrW>

if TARGET_STR_TYPE eq STR_TYPE_ANSI
  TMStr textequ <TMStrA>
  $OfsTMStr textequ <$OfsTMStrA>
else
  TMStr textequ <TMStrW>                                ;;WIDE (and BSTR) targets
  $OfsTMStr textequ <$OfsTMStrW>
endif

; --------------------------------------------------------------------------------------------------
; Macro:      $MStr / $MStrInit
; Purpose:    Allocate an MStr on the stack.
; Arguments:  $MStr:      Arg1: Variable name.
;                         Arg2: MStr capacity in chars.
;             $MStrInit:  Arg1: Variable name.
;                         Arg2: (optional) Quoted initialization text.
; Return:     $MStr:      Declaration to be used with the local keyword.
;             $MStrInit:  xax -> MemBlock.bPayload. xcx is destroyed.
; Example:    local $MStr(MyStr, 100)
;             ...
;             mov xdx, $MStrInit(MyStr, "Hello")

$MStr macro TextReference:req, Chars:req
  ??Size = MEMBLOCK_HEADER_SIZE + MEMBLOCK_PAYLOAD_ALIGNMENT + sizeof(CHR)*(Chars) + \
           MEMBLOCK_PAYLOAD_GRANULARITY
  exitm @CatStr(<TextReference[>, %??Size, <]:BYTE>)        ;;Size as number, not as ??Size
endm

$MStrInit macro TextReference:req, QuotedText:vararg
  lea xax, [TextReference.MemBlock.bPayload + MEMBLOCK_PAYLOAD_ALIGNMENT - 1]
  and xax, -MEMBLOCK_PAYLOAD_ALIGNMENT                  ;;xax -> aligned payload
  ifnb <QuotedText>
    %FillQuotedString [xax], QuotedText
  else
    m2z CHR ptr [xax]                                   ;;Empty string
    ??StrSize = sizeof(CHR)
  endif
  lea xcx, TextReference
  add xcx, sizeof(TextReference)
  sub xcx, xax                                          ;;ecx = payload capacity
  mov [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wOffset, 0   ;;Same as static MStrs
  mov [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.wFlags, MBF_WRITABLE
  mov [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dSize, ecx
  mov [xax - MEMBLOCK_HEADER_SIZE].MemBlockHeader.dUsed, ??StrSize
  exitm <xax>
endm

endif
