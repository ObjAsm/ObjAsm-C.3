# ==================================================================================================
# Title:      Blocks.psd1
# Purpose:    ADE code under test of the LineMarks group. Read by ..\Common\ExtractAdeCode.ps1,
#             which copies the blocks unchanged, in this order, into ADE_Extract.inc.
# ==================================================================================================

@{
  Blocks = @(
    @{ File = 'ADE_Main.inc';            First = '^LINEMARK_MAX\s'; Last = '^PLINEMARK\s+typedef' },
    @{ File = 'ADE_Helper.inc';          Proc  = 'GetColorFromString' },
    @{ File = 'ADE_Helper.inc';          Proc  = 'StrCCPos' },
    @{ File = 'ADE_EditorResources.inc'; Proc  = 'ChangeColorEntry' },
    @{ File = 'ADE_EditorResources.inc'; Proc  = 'LineMarksFree' },
    @{ File = 'ADE_EditorResources.inc'; Proc  = 'LineMarkParse' },
    @{ File = 'ADE_EditorResources.inc'; Proc  = 'LineMarkAtEnd' },
    @{ File = 'ADE_EditorResources.inc'; Proc  = 'LineMarkFind' }
  )
}
