# ==================================================================================================
# Title:      Blocks.psd1
# Purpose:    ADE code under test of the TextColumns group. Read by ..\Common\ExtractAdeCode.ps1,
#             which copies the blocks unchanged, in this order, into ADE_Extract.inc.
# Notes:      The char table (CHR_xxx flags, CharTable) switches to .const, so .code follows it.
# ==================================================================================================

@{
  Blocks = @(
    @{ File = 'ADE_EditorLine.inc'; First = '^CHR_ALPHA\s'; Last = '^CHAR_TABLE_ENTRIES\s' },
    @{ Text = '.code' },
    @{ File = 'ADE_Helper.inc';     First = '^GetCharType\s+macro\b'; Last = '^endm\b' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'TextColCount' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'TextIndex2Col' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'TextCol2Index' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'IsBinNumber' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'IsDecNumber' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'IsHexNumber' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'IsOctNumber' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'StrCCIPos' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'StrRCCPos' },
    @{ File = 'ADE_Helper.inc';     Proc  = 'StrRCCIPos' }
  )
}
