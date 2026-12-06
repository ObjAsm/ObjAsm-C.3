; ==================================================================================================
; Title:      PCRE2_1049.inc
; Author:     G. Friedrich
; Version:    C.1.0.0
; Purpose:    ObjAsm translation of pcre2.h, PCRE2 10.49 (Perl-Compatible Regular Expressions).
; Notes:      Version C.1.0.0, December 2026
;               - First release, generated from pcre2.h 10.49.
;             Libraries (Code\Lib\32|64\PCRE2):
;               PCRE2_1049SA.lib  static, 8 bit code units   PCRE2_1049A.dll/.lib  DLL, 8 bit
;               PCRE2_1049SW.lib  static, 16 bit code units  PCRE2_1049W.dll/.lib  DLL, 16 bit
;             The 32 bit libraries use stdcall, like all ObjAsm protos; callbacks written in
;             ObjAsm (memory management, callouts, ...) must use the default calling convention.
;             The static libraries need MSVCRT.lib and UUID.lib.
;             In 64 bit they need the __chkstk of ObjMem64.lib from 2026-12-05 or newer.
;             16 bit strings (patterns, subjects) must be 2 byte aligned, otherwise the JIT misses matches.
;             Functions and types carry a width suffix (pcre2_compile_8, pcre2_compile_16).
;             The names without suffix (pcre2_compile, PCRE2_SPTR, ...) select the width given
;             by PCRE2_CODE_UNIT_WIDTH (8 or 16). If it is not defined before this file is
;             included, ANSI_STRING targets use 8 and WIDE_STRING targets use 16.
;
; Original copyright notice of pcre2.h:
;           Copyright (c) 2016-2024 University of Cambridge
;   Redistribution and use in source and binary forms, with or without modification, are
;   permitted provided that the conditions in LICENCE.md of the PCRE2 distribution are met.
; ==================================================================================================

;Version information and constants
PCRE2_MAJOR                              equ 10
PCRE2_MINOR                              equ 49
PCRE2_PRERELEASE                         textequ <>
PCRE2_DATE                               textequ <2026-09-28>
PCRE2_ANCHORED                           equ 80000000h
PCRE2_NO_UTF_CHECK                       equ 40000000h
PCRE2_ENDANCHORED                        equ 20000000h
PCRE2_ALLOW_EMPTY_CLASS                  equ 1h                 ;C
PCRE2_ALT_BSUX                           equ 2h                 ;C
PCRE2_AUTO_CALLOUT                       equ 4h                 ;C
PCRE2_CASELESS                           equ 8h                 ;C
PCRE2_DOLLAR_ENDONLY                     equ 10h                ;J M D
PCRE2_DOTALL                             equ 20h                ;C
PCRE2_DUPNAMES                           equ 40h                ;C
PCRE2_EXTENDED                           equ 80h                ;C
PCRE2_FIRSTLINE                          equ 100h               ;J M D
PCRE2_MATCH_UNSET_BACKREF                equ 200h               ;C J M
PCRE2_MULTILINE                          equ 400h               ;C
PCRE2_NEVER_UCP                          equ 800h               ;C
PCRE2_NEVER_UTF                          equ 1000h              ;C
PCRE2_NO_AUTO_CAPTURE                    equ 2000h              ;C
PCRE2_NO_AUTO_POSSESS                    equ 4000h              ;C
PCRE2_NO_DOTSTAR_ANCHOR                  equ 8000h              ;C
PCRE2_NO_START_OPTIMIZE                  equ 10000h             ;J M D
PCRE2_UCP                                equ 20000h             ;C J M D
PCRE2_UNGREEDY                           equ 40000h             ;C
PCRE2_UTF                                equ 80000h             ;C J M D
PCRE2_NEVER_BACKSLASH_C                  equ 100000h            ;C
PCRE2_ALT_CIRCUMFLEX                     equ 200000h            ;J M D
PCRE2_ALT_VERBNAMES                      equ 400000h            ;C
PCRE2_USE_OFFSET_LIMIT                   equ 800000h            ;J M D
PCRE2_EXTENDED_MORE                      equ 1000000h           ;C
PCRE2_LITERAL                            equ 2000000h           ;C
PCRE2_MATCH_INVALID_UTF                  equ 4000000h           ;J M D
PCRE2_ALT_EXTENDED_CLASS                 equ 8000000h           ;C
PCRE2_EXTRA_ALLOW_SURROGATE_ESCAPES      equ 1h                 ;C
PCRE2_EXTRA_BAD_ESCAPE_IS_LITERAL        equ 2h                 ;C
PCRE2_EXTRA_MATCH_WORD                   equ 4h                 ;C
PCRE2_EXTRA_MATCH_LINE                   equ 8h                 ;C
PCRE2_EXTRA_ESCAPED_CR_IS_LF             equ 10h                ;C
PCRE2_EXTRA_ALT_BSUX                     equ 20h                ;C
PCRE2_EXTRA_ALLOW_LOOKAROUND_BSK         equ 40h                ;C
PCRE2_EXTRA_CASELESS_RESTRICT            equ 80h                ;C
PCRE2_EXTRA_ASCII_BSD                    equ 100h               ;C
PCRE2_EXTRA_ASCII_BSS                    equ 200h               ;C
PCRE2_EXTRA_ASCII_BSW                    equ 400h               ;C
PCRE2_EXTRA_ASCII_POSIX                  equ 800h               ;C
PCRE2_EXTRA_ASCII_DIGIT                  equ 1000h              ;C
PCRE2_EXTRA_PYTHON_OCTAL                 equ 2000h              ;C
PCRE2_EXTRA_NO_BS0                       equ 4000h              ;C
PCRE2_EXTRA_NEVER_CALLOUT                equ 8000h              ;C
PCRE2_EXTRA_TURKISH_CASING               equ 10000h             ;C
PCRE2_JIT_COMPLETE                       equ 1h                 ;For full matching
PCRE2_JIT_PARTIAL_SOFT                   equ 2h
PCRE2_JIT_PARTIAL_HARD                   equ 4h
PCRE2_JIT_INVALID_UTF                    equ 100h
PCRE2_JIT_TEST_ALLOC                     equ 200h
PCRE2_NOTBOL                             equ 1h
PCRE2_NOTEOL                             equ 2h
PCRE2_NOTEMPTY                           equ 4h                 ;) These two must be kept
PCRE2_NOTEMPTY_ATSTART                   equ 8h                 ;) adjacent to each other.
PCRE2_PARTIAL_SOFT                       equ 10h
PCRE2_PARTIAL_HARD                       equ 20h
PCRE2_DFA_RESTART                        equ 40h                ;pcre2_dfa_match() only
PCRE2_DFA_SHORTEST                       equ 80h                ;pcre2_dfa_match() only
PCRE2_SUBSTITUTE_GLOBAL                  equ 100h               ;pcre2_substitute() only
PCRE2_SUBSTITUTE_EXTENDED                equ 200h               ;pcre2_substitute() only
PCRE2_SUBSTITUTE_UNSET_EMPTY             equ 400h               ;pcre2_substitute() only
PCRE2_SUBSTITUTE_UNKNOWN_UNSET           equ 800h               ;pcre2_substitute() only
PCRE2_SUBSTITUTE_OVERFLOW_LENGTH         equ 1000h              ;pcre2_substitute() only
PCRE2_NO_JIT                             equ 2000h              ;not for pcre2_dfa_match()
PCRE2_COPY_MATCHED_SUBJECT               equ 4000h
PCRE2_SUBSTITUTE_LITERAL                 equ 8000h              ;pcre2_substitute() only
PCRE2_SUBSTITUTE_MATCHED                 equ 10000h             ;pcre2_substitute() only
PCRE2_SUBSTITUTE_REPLACEMENT_ONLY        equ 20000h             ;pcre2_substitute() only
PCRE2_DISABLE_RECURSELOOP_CHECK          equ 40000h             ;not for pcre2_dfa_match() or pcre2_jit_match()
PCRE2_CONVERT_UTF                        equ 1h
PCRE2_CONVERT_NO_UTF_CHECK               equ 2h
PCRE2_CONVERT_POSIX_BASIC                equ 4h
PCRE2_CONVERT_POSIX_EXTENDED             equ 8h
PCRE2_CONVERT_GLOB                       equ 10h
PCRE2_CONVERT_GLOB_NO_WILD_SEPARATOR     equ 30h
PCRE2_CONVERT_GLOB_NO_STARSTAR           equ 50h
PCRE2_NEWLINE_CR                         equ 1
PCRE2_NEWLINE_LF                         equ 2
PCRE2_NEWLINE_CRLF                       equ 3
PCRE2_NEWLINE_ANY                        equ 4
PCRE2_NEWLINE_ANYCRLF                    equ 5
PCRE2_NEWLINE_NUL                        equ 6
PCRE2_BSR_UNICODE                        equ 1
PCRE2_BSR_ANYCRLF                        equ 2
PCRE2_ERROR_END_BACKSLASH                equ 101
PCRE2_ERROR_END_BACKSLASH_C              equ 102
PCRE2_ERROR_UNKNOWN_ESCAPE               equ 103
PCRE2_ERROR_QUANTIFIER_OUT_OF_ORDER      equ 104
PCRE2_ERROR_QUANTIFIER_TOO_BIG           equ 105
PCRE2_ERROR_MISSING_SQUARE_BRACKET       equ 106
PCRE2_ERROR_ESCAPE_INVALID_IN_CLASS      equ 107
PCRE2_ERROR_CLASS_RANGE_ORDER            equ 108
PCRE2_ERROR_QUANTIFIER_INVALID           equ 109
PCRE2_ERROR_INTERNAL_UNEXPECTED_REPEAT   equ 110
PCRE2_ERROR_INVALID_AFTER_PARENS_QUERY   equ 111
PCRE2_ERROR_POSIX_CLASS_NOT_IN_CLASS     equ 112
PCRE2_ERROR_POSIX_NO_SUPPORT_COLLATING   equ 113
PCRE2_ERROR_MISSING_CLOSING_PARENTHESIS  equ 114
PCRE2_ERROR_BAD_SUBPATTERN_REFERENCE     equ 115
PCRE2_ERROR_NULL_PATTERN                 equ 116
PCRE2_ERROR_BAD_OPTIONS                  equ 117
PCRE2_ERROR_MISSING_COMMENT_CLOSING      equ 118
PCRE2_ERROR_PARENTHESES_NEST_TOO_DEEP    equ 119
PCRE2_ERROR_PATTERN_TOO_LARGE            equ 120
PCRE2_ERROR_HEAP_FAILED                  equ 121
PCRE2_ERROR_UNMATCHED_CLOSING_PARENTHESIS equ 122
PCRE2_ERROR_INTERNAL_CODE_OVERFLOW       equ 123
PCRE2_ERROR_MISSING_CONDITION_CLOSING    equ 124
PCRE2_ERROR_LOOKBEHIND_NOT_FIXED_LENGTH  equ 125
PCRE2_ERROR_ZERO_RELATIVE_REFERENCE      equ 126
PCRE2_ERROR_TOO_MANY_CONDITION_BRANCHES  equ 127
PCRE2_ERROR_CONDITION_ASSERTION_EXPECTED equ 128
PCRE2_ERROR_BAD_RELATIVE_REFERENCE       equ 129
PCRE2_ERROR_UNKNOWN_POSIX_CLASS          equ 130
PCRE2_ERROR_INTERNAL_STUDY_ERROR         equ 131
PCRE2_ERROR_UNICODE_NOT_SUPPORTED        equ 132
PCRE2_ERROR_PARENTHESES_STACK_CHECK      equ 133
PCRE2_ERROR_CODE_POINT_TOO_BIG           equ 134
PCRE2_ERROR_LOOKBEHIND_TOO_COMPLICATED   equ 135
PCRE2_ERROR_LOOKBEHIND_INVALID_BACKSLASH_C equ 136
PCRE2_ERROR_UNSUPPORTED_ESCAPE_SEQUENCE  equ 137
PCRE2_ERROR_CALLOUT_NUMBER_TOO_BIG       equ 138
PCRE2_ERROR_MISSING_CALLOUT_CLOSING      equ 139
PCRE2_ERROR_ESCAPE_INVALID_IN_VERB       equ 140
PCRE2_ERROR_UNRECOGNIZED_AFTER_QUERY_P   equ 141
PCRE2_ERROR_MISSING_NAME_TERMINATOR      equ 142
PCRE2_ERROR_DUPLICATE_SUBPATTERN_NAME    equ 143
PCRE2_ERROR_INVALID_SUBPATTERN_NAME      equ 144
PCRE2_ERROR_UNICODE_PROPERTIES_UNAVAILABLE equ 145
PCRE2_ERROR_MALFORMED_UNICODE_PROPERTY   equ 146
PCRE2_ERROR_UNKNOWN_UNICODE_PROPERTY     equ 147
PCRE2_ERROR_SUBPATTERN_NAME_TOO_LONG     equ 148
PCRE2_ERROR_TOO_MANY_NAMED_SUBPATTERNS   equ 149
PCRE2_ERROR_CLASS_INVALID_RANGE          equ 150
PCRE2_ERROR_OCTAL_BYTE_TOO_BIG           equ 151
PCRE2_ERROR_INTERNAL_OVERRAN_WORKSPACE   equ 152
PCRE2_ERROR_INTERNAL_MISSING_SUBPATTERN  equ 153
PCRE2_ERROR_DEFINE_TOO_MANY_BRANCHES     equ 154
PCRE2_ERROR_BACKSLASH_O_MISSING_BRACE    equ 155
PCRE2_ERROR_INTERNAL_UNKNOWN_NEWLINE     equ 156
PCRE2_ERROR_BACKSLASH_G_SYNTAX           equ 157
PCRE2_ERROR_PARENS_QUERY_R_MISSING_CLOSING equ 158
PCRE2_ERROR_VERB_ARGUMENT_NOT_ALLOWED    equ 159
PCRE2_ERROR_VERB_UNKNOWN                 equ 160
PCRE2_ERROR_SUBPATTERN_NUMBER_TOO_BIG    equ 161
PCRE2_ERROR_SUBPATTERN_NAME_EXPECTED     equ 162
PCRE2_ERROR_INTERNAL_PARSED_OVERFLOW     equ 163
PCRE2_ERROR_INVALID_OCTAL                equ 164
PCRE2_ERROR_SUBPATTERN_NAMES_MISMATCH    equ 165
PCRE2_ERROR_MARK_MISSING_ARGUMENT        equ 166
PCRE2_ERROR_INVALID_HEXADECIMAL          equ 167
PCRE2_ERROR_BACKSLASH_C_SYNTAX           equ 168
PCRE2_ERROR_BACKSLASH_K_SYNTAX           equ 169
PCRE2_ERROR_INTERNAL_BAD_CODE_LOOKBEHINDS equ 170
PCRE2_ERROR_BACKSLASH_N_IN_CLASS         equ 171
PCRE2_ERROR_CALLOUT_STRING_TOO_LONG      equ 172
PCRE2_ERROR_UNICODE_DISALLOWED_CODE_POINT equ 173
PCRE2_ERROR_UTF_IS_DISABLED              equ 174
PCRE2_ERROR_UCP_IS_DISABLED              equ 175
PCRE2_ERROR_VERB_NAME_TOO_LONG           equ 176
PCRE2_ERROR_BACKSLASH_U_CODE_POINT_TOO_BIG equ 177
PCRE2_ERROR_MISSING_OCTAL_OR_HEX_DIGITS  equ 178
PCRE2_ERROR_VERSION_CONDITION_SYNTAX     equ 179
PCRE2_ERROR_INTERNAL_BAD_CODE_AUTO_POSSESS equ 180
PCRE2_ERROR_CALLOUT_NO_STRING_DELIMITER  equ 181
PCRE2_ERROR_CALLOUT_BAD_STRING_DELIMITER equ 182
PCRE2_ERROR_BACKSLASH_C_CALLER_DISABLED  equ 183
PCRE2_ERROR_QUERY_BARJX_NEST_TOO_DEEP    equ 184
PCRE2_ERROR_BACKSLASH_C_LIBRARY_DISABLED equ 185
PCRE2_ERROR_PATTERN_TOO_COMPLICATED      equ 186
PCRE2_ERROR_LOOKBEHIND_TOO_LONG          equ 187
PCRE2_ERROR_PATTERN_STRING_TOO_LONG      equ 188
PCRE2_ERROR_INTERNAL_BAD_CODE            equ 189
PCRE2_ERROR_INTERNAL_BAD_CODE_IN_SKIP    equ 190
PCRE2_ERROR_NO_SURROGATES_IN_UTF16       equ 191
PCRE2_ERROR_BAD_LITERAL_OPTIONS          equ 192
PCRE2_ERROR_SUPPORTED_ONLY_IN_UNICODE    equ 193
PCRE2_ERROR_INVALID_HYPHEN_IN_OPTIONS    equ 194
PCRE2_ERROR_ALPHA_ASSERTION_UNKNOWN      equ 195
PCRE2_ERROR_SCRIPT_RUN_NOT_AVAILABLE     equ 196
PCRE2_ERROR_TOO_MANY_CAPTURES            equ 197
PCRE2_ERROR_MISSING_OCTAL_DIGIT          equ 198
PCRE2_ERROR_BACKSLASH_K_IN_LOOKAROUND    equ 199
PCRE2_ERROR_MAX_VAR_LOOKBEHIND_EXCEEDED  equ 200
PCRE2_ERROR_PATTERN_COMPILED_SIZE_TOO_BIG equ 201
PCRE2_ERROR_OVERSIZE_PYTHON_OCTAL        equ 202
PCRE2_ERROR_CALLOUT_CALLER_DISABLED      equ 203
PCRE2_ERROR_EXTRA_CASING_REQUIRES_UNICODE equ 204
PCRE2_ERROR_TURKISH_CASING_REQUIRES_UTF  equ 205
PCRE2_ERROR_EXTRA_CASING_INCOMPATIBLE    equ 206
PCRE2_ERROR_ECLASS_NEST_TOO_DEEP         equ 207
PCRE2_ERROR_ECLASS_INVALID_OPERATOR      equ 208
PCRE2_ERROR_ECLASS_UNEXPECTED_OPERATOR   equ 209
PCRE2_ERROR_ECLASS_EXPECTED_OPERAND      equ 210
PCRE2_ERROR_ECLASS_MIXED_OPERATORS       equ 211
PCRE2_ERROR_ECLASS_HINT_SQUARE_BRACKET   equ 212
PCRE2_ERROR_PERL_ECLASS_UNEXPECTED_EXPR  equ 213
PCRE2_ERROR_PERL_ECLASS_EMPTY_EXPR       equ 214
PCRE2_ERROR_PERL_ECLASS_MISSING_CLOSE    equ 215
PCRE2_ERROR_PERL_ECLASS_UNEXPECTED_CHAR  equ 216
PCRE2_ERROR_EXPECTED_CAPTURE_GROUP       equ 217
PCRE2_ERROR_MISSING_OPENING_PARENTHESIS  equ 218
PCRE2_ERROR_MISSING_NUMBER_TERMINATOR    equ 219
PCRE2_ERROR_NULL_ERROROFFSET             equ 220
PCRE2_ERROR_NOMATCH                      equ -1
PCRE2_ERROR_PARTIAL                      equ -2
PCRE2_ERROR_UTF8_ERR1                    equ -3
PCRE2_ERROR_UTF8_ERR2                    equ -4
PCRE2_ERROR_UTF8_ERR3                    equ -5
PCRE2_ERROR_UTF8_ERR4                    equ -6
PCRE2_ERROR_UTF8_ERR5                    equ -7
PCRE2_ERROR_UTF8_ERR6                    equ -8
PCRE2_ERROR_UTF8_ERR7                    equ -9
PCRE2_ERROR_UTF8_ERR8                    equ -10
PCRE2_ERROR_UTF8_ERR9                    equ -11
PCRE2_ERROR_UTF8_ERR10                   equ -12
PCRE2_ERROR_UTF8_ERR11                   equ -13
PCRE2_ERROR_UTF8_ERR12                   equ -14
PCRE2_ERROR_UTF8_ERR13                   equ -15
PCRE2_ERROR_UTF8_ERR14                   equ -16
PCRE2_ERROR_UTF8_ERR15                   equ -17
PCRE2_ERROR_UTF8_ERR16                   equ -18
PCRE2_ERROR_UTF8_ERR17                   equ -19
PCRE2_ERROR_UTF8_ERR18                   equ -20
PCRE2_ERROR_UTF8_ERR19                   equ -21
PCRE2_ERROR_UTF8_ERR20                   equ -22
PCRE2_ERROR_UTF8_ERR21                   equ -23
PCRE2_ERROR_UTF16_ERR1                   equ -24
PCRE2_ERROR_UTF16_ERR2                   equ -25
PCRE2_ERROR_UTF16_ERR3                   equ -26
PCRE2_ERROR_UTF32_ERR1                   equ -27
PCRE2_ERROR_UTF32_ERR2                   equ -28
PCRE2_ERROR_BADDATA                      equ -29
PCRE2_ERROR_MIXEDTABLES                  equ -30                ;Name was changed
PCRE2_ERROR_BADMAGIC                     equ -31
PCRE2_ERROR_BADMODE                      equ -32
PCRE2_ERROR_BADOFFSET                    equ -33
PCRE2_ERROR_BADOPTION                    equ -34
PCRE2_ERROR_BADREPLACEMENT               equ -35
PCRE2_ERROR_BADUTFOFFSET                 equ -36
PCRE2_ERROR_CALLOUT                      equ -37                ;Never used by PCRE2 itself
PCRE2_ERROR_DFA_BADRESTART               equ -38
PCRE2_ERROR_DFA_RECURSE                  equ -39
PCRE2_ERROR_DFA_UCOND                    equ -40
PCRE2_ERROR_DFA_UFUNC                    equ -41
PCRE2_ERROR_DFA_UITEM                    equ -42
PCRE2_ERROR_DFA_WSSIZE                   equ -43
PCRE2_ERROR_INTERNAL                     equ -44
PCRE2_ERROR_JIT_BADOPTION                equ -45
PCRE2_ERROR_JIT_STACKLIMIT               equ -46
PCRE2_ERROR_MATCHLIMIT                   equ -47
PCRE2_ERROR_NOMEMORY                     equ -48
PCRE2_ERROR_NOSUBSTRING                  equ -49
PCRE2_ERROR_NOUNIQUESUBSTRING            equ -50
PCRE2_ERROR_NULL                         equ -51
PCRE2_ERROR_RECURSELOOP                  equ -52
PCRE2_ERROR_DEPTHLIMIT                   equ -53
PCRE2_ERROR_RECURSIONLIMIT               equ -53                ;Obsolete synonym
PCRE2_ERROR_UNAVAILABLE                  equ -54
PCRE2_ERROR_UNSET                        equ -55
PCRE2_ERROR_BADOFFSETLIMIT               equ -56
PCRE2_ERROR_BADREPESCAPE                 equ -57
PCRE2_ERROR_REPMISSINGBRACE              equ -58
PCRE2_ERROR_BADSUBSTITUTION              equ -59
PCRE2_ERROR_BADSUBSPATTERN               equ -60
PCRE2_ERROR_TOOMANYREPLACE               equ -61
PCRE2_ERROR_BADSERIALIZEDDATA            equ -62
PCRE2_ERROR_HEAPLIMIT                    equ -63
PCRE2_ERROR_CONVERT_SYNTAX               equ -64
PCRE2_ERROR_INTERNAL_DUPMATCH            equ -65
PCRE2_ERROR_DFA_UINVALID_UTF             equ -66
PCRE2_ERROR_INVALIDOFFSET                equ -67
PCRE2_ERROR_JIT_UNSUPPORTED              equ -68
PCRE2_ERROR_REPLACECASE                  equ -69
PCRE2_ERROR_TOOLARGEREPLACE              equ -70
PCRE2_ERROR_DIFFSUBSPATTERN              equ -71
PCRE2_ERROR_DIFFSUBSSUBJECT              equ -72
PCRE2_ERROR_DIFFSUBSOFFSET               equ -73
PCRE2_ERROR_DIFFSUBSOPTIONS              equ -74
PCRE2_ERROR_BAD_BACKSLASH_K              equ -75
PCRE2_ERROR_PARTIALSUBS                  equ -76
PCRE2_INFO_ALLOPTIONS                    equ 0
PCRE2_INFO_ARGOPTIONS                    equ 1
PCRE2_INFO_BACKREFMAX                    equ 2
PCRE2_INFO_BSR                           equ 3
PCRE2_INFO_CAPTURECOUNT                  equ 4
PCRE2_INFO_FIRSTCODEUNIT                 equ 5
PCRE2_INFO_FIRSTCODETYPE                 equ 6
PCRE2_INFO_FIRSTBITMAP                   equ 7
PCRE2_INFO_HASCRORLF                     equ 8
PCRE2_INFO_JCHANGED                      equ 9
PCRE2_INFO_JITSIZE                       equ 10
PCRE2_INFO_LASTCODEUNIT                  equ 11
PCRE2_INFO_LASTCODETYPE                  equ 12
PCRE2_INFO_MATCHEMPTY                    equ 13
PCRE2_INFO_MATCHLIMIT                    equ 14
PCRE2_INFO_MAXLOOKBEHIND                 equ 15
PCRE2_INFO_MINLENGTH                     equ 16
PCRE2_INFO_NAMECOUNT                     equ 17
PCRE2_INFO_NAMEENTRYSIZE                 equ 18
PCRE2_INFO_NAMETABLE                     equ 19
PCRE2_INFO_NEWLINE                       equ 20
PCRE2_INFO_DEPTHLIMIT                    equ 21
PCRE2_INFO_RECURSIONLIMIT                equ 21                 ;Obsolete synonym
PCRE2_INFO_SIZE                          equ 22
PCRE2_INFO_HASBACKSLASHC                 equ 23
PCRE2_INFO_FRAMESIZE                     equ 24
PCRE2_INFO_HEAPLIMIT                     equ 25
PCRE2_INFO_EXTRAOPTIONS                  equ 26
PCRE2_CONFIG_BSR                         equ 0
PCRE2_CONFIG_JIT                         equ 1
PCRE2_CONFIG_JITTARGET                   equ 2
PCRE2_CONFIG_LINKSIZE                    equ 3
PCRE2_CONFIG_MATCHLIMIT                  equ 4
PCRE2_CONFIG_NEWLINE                     equ 5
PCRE2_CONFIG_PARENSLIMIT                 equ 6
PCRE2_CONFIG_DEPTHLIMIT                  equ 7
PCRE2_CONFIG_RECURSIONLIMIT              equ 7                  ;Obsolete synonym
PCRE2_CONFIG_STACKRECURSE                equ 8                  ;Obsolete
PCRE2_CONFIG_UNICODE                     equ 9
PCRE2_CONFIG_UNICODE_VERSION             equ 10
PCRE2_CONFIG_VERSION                     equ 11
PCRE2_CONFIG_HEAPLIMIT                   equ 12
PCRE2_CONFIG_NEVER_BACKSLASH_C           equ 13
PCRE2_CONFIG_COMPILED_WIDTHS             equ 14
PCRE2_CONFIG_TABLES_LENGTH               equ 15
PCRE2_CONFIG_EFFECTIVE_LINKSIZE          equ 16
PCRE2_OPTIMIZATION_NONE                  equ 0
PCRE2_OPTIMIZATION_FULL                  equ 1
PCRE2_AUTO_POSSESS                       equ 64
PCRE2_AUTO_POSSESS_OFF                   equ 65
PCRE2_DOTSTAR_ANCHOR                     equ 66
PCRE2_DOTSTAR_ANCHOR_OFF                 equ 67
PCRE2_START_OPTIMIZE                     equ 68
PCRE2_START_OPTIMIZE_OFF                 equ 69
PCRE2_SUBSTITUTE_CASE_LOWER              equ 1
PCRE2_SUBSTITUTE_CASE_UPPER              equ 2
PCRE2_SUBSTITUTE_CASE_TITLE_FIRST        equ 3
PCRE2_CALLOUT_STARTMATCH                 equ 1h                 ;Set for each bumpalong
PCRE2_CALLOUT_BACKTRACK                  equ 2h                 ;Set after a backtrack

;Values for PCRE2_SIZE (size_t)
PCRE2_SIZE_MAX                           equ -1
PCRE2_ZERO_TERMINATED                    equ -1
PCRE2_UNSET                              equ -1
PCRE2_SIZE                               typedef XWORD

; ------------------------------------------------------------------------------------------------
;8 bit code units

PCRE2_UCHAR8                                  typedef BYTE
PCRE2_SPTR8                                   typedef ptr PCRE2_UCHAR8

pcre2_general_context_8                       typedef BYTE   ;Opaque
pcre2_compile_context_8                       typedef BYTE   ;Opaque
pcre2_match_context_8                         typedef BYTE   ;Opaque
pcre2_convert_context_8                       typedef BYTE   ;Opaque
pcre2_code_8                                  typedef BYTE   ;Opaque
pcre2_match_data_8                            typedef BYTE   ;Opaque
pcre2_jit_stack_8                             typedef BYTE   ;Opaque

pcre2_jit_callback_8_proto typedef proto :POINTER
pcre2_jit_callback_8 typedef ptr pcre2_jit_callback_8_proto

pcre2_callout_block_8 struct @WordSize
  version                      DWORD      ?
  callout_number               DWORD      ?
  capture_top                  DWORD      ?
  capture_last                 DWORD      ?
  offset_vector                POINTER    ?
  mark                         PCRE2_SPTR8 ?
  subject                      PCRE2_SPTR8 ?
  subject_length               XWORD      ?
  start_match                  XWORD      ?
  current_position             XWORD      ?
  pattern_position             XWORD      ?
  next_item_length             XWORD      ?
  callout_string_offset        XWORD      ?
  callout_string_length        XWORD      ?
  callout_string               PCRE2_SPTR8 ?
  callout_flags                DWORD      ?
pcre2_callout_block_8 ends

pcre2_callout_enumerate_block_8 struct @WordSize
  version                      DWORD      ?
  pattern_position             XWORD      ?
  next_item_length             XWORD      ?
  callout_number               DWORD      ?
  callout_string_offset        XWORD      ?
  callout_string_length        XWORD      ?
  callout_string               PCRE2_SPTR8 ?
pcre2_callout_enumerate_block_8 ends

pcre2_substitute_callout_block_8 struct @WordSize
  version                      DWORD      ?
  input                        PCRE2_SPTR8 ?
  output                       PCRE2_SPTR8 ?
  output_offsets               XWORD      2 dup (?)
  ovector                      POINTER    ?
  oveccount                    DWORD      ?
  subscount                    DWORD      ?
pcre2_substitute_callout_block_8 ends

pcre2_config_8 proto :DWORD, :POINTER
pcre2_general_context_copy_8 proto :ptr pcre2_general_context_8
pcre2_general_context_create_8 proto :POINTER, :POINTER, :POINTER
pcre2_general_context_free_8 proto :ptr pcre2_general_context_8
pcre2_compile_context_copy_8 proto :ptr pcre2_compile_context_8
pcre2_compile_context_create_8 proto :ptr pcre2_general_context_8
pcre2_compile_context_free_8 proto :ptr pcre2_compile_context_8
pcre2_set_bsr_8 proto :ptr pcre2_compile_context_8, :DWORD
pcre2_set_character_tables_8 proto :ptr pcre2_compile_context_8, :ptr BYTE
pcre2_set_compile_extra_options_8 proto :ptr pcre2_compile_context_8, :DWORD
pcre2_set_max_pattern_length_8 proto :ptr pcre2_compile_context_8, :XWORD
pcre2_set_max_pattern_compiled_length_8 proto :ptr pcre2_compile_context_8, :XWORD
pcre2_set_max_varlookbehind_8 proto :ptr pcre2_compile_context_8, :DWORD
pcre2_set_newline_8 proto :ptr pcre2_compile_context_8, :DWORD
pcre2_set_parens_nest_limit_8 proto :ptr pcre2_compile_context_8, :DWORD
pcre2_set_compile_recursion_guard_8 proto :ptr pcre2_compile_context_8, :POINTER, :POINTER
pcre2_set_optimize_8 proto :ptr pcre2_compile_context_8, :DWORD
pcre2_convert_context_copy_8 proto :ptr pcre2_convert_context_8
pcre2_convert_context_create_8 proto :ptr pcre2_general_context_8
pcre2_convert_context_free_8 proto :ptr pcre2_convert_context_8
pcre2_set_glob_escape_8 proto :ptr pcre2_convert_context_8, :DWORD
pcre2_set_glob_separator_8 proto :ptr pcre2_convert_context_8, :DWORD
pcre2_pattern_convert_8 proto :PCRE2_SPTR8, :XWORD, :DWORD, :ptr POINTER, :ptr XWORD, :ptr pcre2_convert_context_8
pcre2_converted_pattern_free_8 proto :ptr PCRE2_UCHAR8
pcre2_match_context_copy_8 proto :ptr pcre2_match_context_8
pcre2_match_context_create_8 proto :ptr pcre2_general_context_8
pcre2_match_context_free_8 proto :ptr pcre2_match_context_8
pcre2_set_callout_8 proto :ptr pcre2_match_context_8, :POINTER, :POINTER
pcre2_set_substitute_callout_8 proto :ptr pcre2_match_context_8, :POINTER, :POINTER
pcre2_set_substitute_case_callout_8 proto :ptr pcre2_match_context_8, :POINTER, :POINTER
pcre2_set_depth_limit_8 proto :ptr pcre2_match_context_8, :DWORD
pcre2_set_heap_limit_8 proto :ptr pcre2_match_context_8, :DWORD
pcre2_set_match_limit_8 proto :ptr pcre2_match_context_8, :DWORD
pcre2_set_offset_limit_8 proto :ptr pcre2_match_context_8, :XWORD
pcre2_set_recursion_limit_8 proto :ptr pcre2_match_context_8, :DWORD
pcre2_set_recursion_memory_management_8 proto :ptr pcre2_match_context_8, :POINTER, :POINTER, :POINTER
pcre2_compile_8 proto :PCRE2_SPTR8, :XWORD, :DWORD, :ptr SDWORD, :ptr XWORD, :ptr pcre2_compile_context_8
pcre2_code_free_8 proto :ptr pcre2_code_8
pcre2_code_copy_8 proto :ptr pcre2_code_8
pcre2_code_copy_with_tables_8 proto :ptr pcre2_code_8
pcre2_pattern_info_8 proto :ptr pcre2_code_8, :DWORD, :POINTER
pcre2_callout_enumerate_8 proto :ptr pcre2_code_8, :POINTER, :POINTER
pcre2_match_data_create_8 proto :DWORD, :ptr pcre2_general_context_8
pcre2_match_data_create_from_pattern_8 proto :ptr pcre2_code_8, :ptr pcre2_general_context_8
pcre2_match_data_free_8 proto :ptr pcre2_match_data_8
pcre2_dfa_match_8 proto :ptr pcre2_code_8, :PCRE2_SPTR8, :XWORD, :XWORD, :DWORD, :ptr pcre2_match_data_8, :ptr pcre2_match_context_8, :ptr SDWORD, :XWORD
pcre2_match_8 proto :ptr pcre2_code_8, :PCRE2_SPTR8, :XWORD, :XWORD, :DWORD, :ptr pcre2_match_data_8, :ptr pcre2_match_context_8
pcre2_get_mark_8 proto :ptr pcre2_match_data_8
pcre2_get_match_data_size_8 proto :ptr pcre2_match_data_8
pcre2_get_match_data_heapframes_size_8 proto :ptr pcre2_match_data_8
pcre2_get_ovector_count_8 proto :ptr pcre2_match_data_8
pcre2_get_ovector_pointer_8 proto :ptr pcre2_match_data_8
pcre2_get_startchar_8 proto :ptr pcre2_match_data_8
pcre2_next_match_8 proto :ptr pcre2_match_data_8, :ptr XWORD, :ptr DWORD
pcre2_substring_copy_byname_8 proto :ptr pcre2_match_data_8, :PCRE2_SPTR8, :ptr PCRE2_UCHAR8, :ptr XWORD
pcre2_substring_copy_bynumber_8 proto :ptr pcre2_match_data_8, :DWORD, :ptr PCRE2_UCHAR8, :ptr XWORD
pcre2_substring_free_8 proto :ptr PCRE2_UCHAR8
pcre2_substring_get_byname_8 proto :ptr pcre2_match_data_8, :PCRE2_SPTR8, :ptr POINTER, :ptr XWORD
pcre2_substring_get_bynumber_8 proto :ptr pcre2_match_data_8, :DWORD, :ptr POINTER, :ptr XWORD
pcre2_substring_length_byname_8 proto :ptr pcre2_match_data_8, :PCRE2_SPTR8, :ptr XWORD
pcre2_substring_length_bynumber_8 proto :ptr pcre2_match_data_8, :DWORD, :ptr XWORD
pcre2_substring_nametable_scan_8 proto :ptr pcre2_code_8, :PCRE2_SPTR8, :ptr PCRE2_SPTR8, :ptr PCRE2_SPTR8
pcre2_substring_number_from_name_8 proto :ptr pcre2_code_8, :PCRE2_SPTR8
pcre2_substring_list_free_8 proto :ptr POINTER
pcre2_substring_list_get_8 proto :ptr pcre2_match_data_8, :ptr ptr POINTER, :ptr POINTER
pcre2_serialize_encode_8 proto :ptr POINTER, :SDWORD, :ptr POINTER, :ptr XWORD, :ptr pcre2_general_context_8
pcre2_serialize_decode_8 proto :ptr POINTER, :SDWORD, :ptr BYTE, :ptr pcre2_general_context_8
pcre2_serialize_get_number_of_codes_8 proto :ptr BYTE
pcre2_serialize_free_8 proto :ptr BYTE
pcre2_substitute_8 proto :ptr pcre2_code_8, :PCRE2_SPTR8, :XWORD, :XWORD, :DWORD, :ptr pcre2_match_data_8, :ptr pcre2_match_context_8, :PCRE2_SPTR8, :XWORD, :ptr PCRE2_UCHAR8, :ptr XWORD
pcre2_jit_compile_8 proto :ptr pcre2_code_8, :DWORD
pcre2_jit_match_8 proto :ptr pcre2_code_8, :PCRE2_SPTR8, :XWORD, :XWORD, :DWORD, :ptr pcre2_match_data_8, :ptr pcre2_match_context_8
pcre2_jit_free_unused_memory_8 proto :ptr pcre2_general_context_8
pcre2_jit_stack_create_8 proto :XWORD, :XWORD, :ptr pcre2_general_context_8
pcre2_jit_stack_assign_8 proto :ptr pcre2_match_context_8, :pcre2_jit_callback_8, :POINTER
pcre2_jit_stack_free_8 proto :ptr pcre2_jit_stack_8
pcre2_get_error_message_8 proto :SDWORD, :ptr PCRE2_UCHAR8, :XWORD
pcre2_maketables_8 proto :ptr pcre2_general_context_8
pcre2_maketables_free_8 proto :ptr pcre2_general_context_8, :ptr BYTE

; ------------------------------------------------------------------------------------------------
;16 bit code units

PCRE2_UCHAR16                                 typedef WORD
PCRE2_SPTR16                                  typedef ptr PCRE2_UCHAR16

pcre2_general_context_16                      typedef BYTE   ;Opaque
pcre2_compile_context_16                      typedef BYTE   ;Opaque
pcre2_match_context_16                        typedef BYTE   ;Opaque
pcre2_convert_context_16                      typedef BYTE   ;Opaque
pcre2_code_16                                 typedef BYTE   ;Opaque
pcre2_match_data_16                           typedef BYTE   ;Opaque
pcre2_jit_stack_16                            typedef BYTE   ;Opaque

pcre2_jit_callback_16_proto typedef proto :POINTER
pcre2_jit_callback_16 typedef ptr pcre2_jit_callback_16_proto

pcre2_callout_block_16 struct @WordSize
  version                      DWORD      ?
  callout_number               DWORD      ?
  capture_top                  DWORD      ?
  capture_last                 DWORD      ?
  offset_vector                POINTER    ?
  mark                         PCRE2_SPTR16 ?
  subject                      PCRE2_SPTR16 ?
  subject_length               XWORD      ?
  start_match                  XWORD      ?
  current_position             XWORD      ?
  pattern_position             XWORD      ?
  next_item_length             XWORD      ?
  callout_string_offset        XWORD      ?
  callout_string_length        XWORD      ?
  callout_string               PCRE2_SPTR16 ?
  callout_flags                DWORD      ?
pcre2_callout_block_16 ends

pcre2_callout_enumerate_block_16 struct @WordSize
  version                      DWORD      ?
  pattern_position             XWORD      ?
  next_item_length             XWORD      ?
  callout_number               DWORD      ?
  callout_string_offset        XWORD      ?
  callout_string_length        XWORD      ?
  callout_string               PCRE2_SPTR16 ?
pcre2_callout_enumerate_block_16 ends

pcre2_substitute_callout_block_16 struct @WordSize
  version                      DWORD      ?
  input                        PCRE2_SPTR16 ?
  output                       PCRE2_SPTR16 ?
  output_offsets               XWORD      2 dup (?)
  ovector                      POINTER    ?
  oveccount                    DWORD      ?
  subscount                    DWORD      ?
pcre2_substitute_callout_block_16 ends

pcre2_config_16 proto :DWORD, :POINTER
pcre2_general_context_copy_16 proto :ptr pcre2_general_context_16
pcre2_general_context_create_16 proto :POINTER, :POINTER, :POINTER
pcre2_general_context_free_16 proto :ptr pcre2_general_context_16
pcre2_compile_context_copy_16 proto :ptr pcre2_compile_context_16
pcre2_compile_context_create_16 proto :ptr pcre2_general_context_16
pcre2_compile_context_free_16 proto :ptr pcre2_compile_context_16
pcre2_set_bsr_16 proto :ptr pcre2_compile_context_16, :DWORD
pcre2_set_character_tables_16 proto :ptr pcre2_compile_context_16, :ptr BYTE
pcre2_set_compile_extra_options_16 proto :ptr pcre2_compile_context_16, :DWORD
pcre2_set_max_pattern_length_16 proto :ptr pcre2_compile_context_16, :XWORD
pcre2_set_max_pattern_compiled_length_16 proto :ptr pcre2_compile_context_16, :XWORD
pcre2_set_max_varlookbehind_16 proto :ptr pcre2_compile_context_16, :DWORD
pcre2_set_newline_16 proto :ptr pcre2_compile_context_16, :DWORD
pcre2_set_parens_nest_limit_16 proto :ptr pcre2_compile_context_16, :DWORD
pcre2_set_compile_recursion_guard_16 proto :ptr pcre2_compile_context_16, :POINTER, :POINTER
pcre2_set_optimize_16 proto :ptr pcre2_compile_context_16, :DWORD
pcre2_convert_context_copy_16 proto :ptr pcre2_convert_context_16
pcre2_convert_context_create_16 proto :ptr pcre2_general_context_16
pcre2_convert_context_free_16 proto :ptr pcre2_convert_context_16
pcre2_set_glob_escape_16 proto :ptr pcre2_convert_context_16, :DWORD
pcre2_set_glob_separator_16 proto :ptr pcre2_convert_context_16, :DWORD
pcre2_pattern_convert_16 proto :PCRE2_SPTR16, :XWORD, :DWORD, :ptr POINTER, :ptr XWORD, :ptr pcre2_convert_context_16
pcre2_converted_pattern_free_16 proto :ptr PCRE2_UCHAR16
pcre2_match_context_copy_16 proto :ptr pcre2_match_context_16
pcre2_match_context_create_16 proto :ptr pcre2_general_context_16
pcre2_match_context_free_16 proto :ptr pcre2_match_context_16
pcre2_set_callout_16 proto :ptr pcre2_match_context_16, :POINTER, :POINTER
pcre2_set_substitute_callout_16 proto :ptr pcre2_match_context_16, :POINTER, :POINTER
pcre2_set_substitute_case_callout_16 proto :ptr pcre2_match_context_16, :POINTER, :POINTER
pcre2_set_depth_limit_16 proto :ptr pcre2_match_context_16, :DWORD
pcre2_set_heap_limit_16 proto :ptr pcre2_match_context_16, :DWORD
pcre2_set_match_limit_16 proto :ptr pcre2_match_context_16, :DWORD
pcre2_set_offset_limit_16 proto :ptr pcre2_match_context_16, :XWORD
pcre2_set_recursion_limit_16 proto :ptr pcre2_match_context_16, :DWORD
pcre2_set_recursion_memory_management_16 proto :ptr pcre2_match_context_16, :POINTER, :POINTER, :POINTER
pcre2_compile_16 proto :PCRE2_SPTR16, :XWORD, :DWORD, :ptr SDWORD, :ptr XWORD, :ptr pcre2_compile_context_16
pcre2_code_free_16 proto :ptr pcre2_code_16
pcre2_code_copy_16 proto :ptr pcre2_code_16
pcre2_code_copy_with_tables_16 proto :ptr pcre2_code_16
pcre2_pattern_info_16 proto :ptr pcre2_code_16, :DWORD, :POINTER
pcre2_callout_enumerate_16 proto :ptr pcre2_code_16, :POINTER, :POINTER
pcre2_match_data_create_16 proto :DWORD, :ptr pcre2_general_context_16
pcre2_match_data_create_from_pattern_16 proto :ptr pcre2_code_16, :ptr pcre2_general_context_16
pcre2_match_data_free_16 proto :ptr pcre2_match_data_16
pcre2_dfa_match_16 proto :ptr pcre2_code_16, :PCRE2_SPTR16, :XWORD, :XWORD, :DWORD, :ptr pcre2_match_data_16, :ptr pcre2_match_context_16, :ptr SDWORD, :XWORD
pcre2_match_16 proto :ptr pcre2_code_16, :PCRE2_SPTR16, :XWORD, :XWORD, :DWORD, :ptr pcre2_match_data_16, :ptr pcre2_match_context_16
pcre2_get_mark_16 proto :ptr pcre2_match_data_16
pcre2_get_match_data_size_16 proto :ptr pcre2_match_data_16
pcre2_get_match_data_heapframes_size_16 proto :ptr pcre2_match_data_16
pcre2_get_ovector_count_16 proto :ptr pcre2_match_data_16
pcre2_get_ovector_pointer_16 proto :ptr pcre2_match_data_16
pcre2_get_startchar_16 proto :ptr pcre2_match_data_16
pcre2_next_match_16 proto :ptr pcre2_match_data_16, :ptr XWORD, :ptr DWORD
pcre2_substring_copy_byname_16 proto :ptr pcre2_match_data_16, :PCRE2_SPTR16, :ptr PCRE2_UCHAR16, :ptr XWORD
pcre2_substring_copy_bynumber_16 proto :ptr pcre2_match_data_16, :DWORD, :ptr PCRE2_UCHAR16, :ptr XWORD
pcre2_substring_free_16 proto :ptr PCRE2_UCHAR16
pcre2_substring_get_byname_16 proto :ptr pcre2_match_data_16, :PCRE2_SPTR16, :ptr POINTER, :ptr XWORD
pcre2_substring_get_bynumber_16 proto :ptr pcre2_match_data_16, :DWORD, :ptr POINTER, :ptr XWORD
pcre2_substring_length_byname_16 proto :ptr pcre2_match_data_16, :PCRE2_SPTR16, :ptr XWORD
pcre2_substring_length_bynumber_16 proto :ptr pcre2_match_data_16, :DWORD, :ptr XWORD
pcre2_substring_nametable_scan_16 proto :ptr pcre2_code_16, :PCRE2_SPTR16, :ptr PCRE2_SPTR16, :ptr PCRE2_SPTR16
pcre2_substring_number_from_name_16 proto :ptr pcre2_code_16, :PCRE2_SPTR16
pcre2_substring_list_free_16 proto :ptr POINTER
pcre2_substring_list_get_16 proto :ptr pcre2_match_data_16, :ptr ptr POINTER, :ptr POINTER
pcre2_serialize_encode_16 proto :ptr POINTER, :SDWORD, :ptr POINTER, :ptr XWORD, :ptr pcre2_general_context_16
pcre2_serialize_decode_16 proto :ptr POINTER, :SDWORD, :ptr BYTE, :ptr pcre2_general_context_16
pcre2_serialize_get_number_of_codes_16 proto :ptr BYTE
pcre2_serialize_free_16 proto :ptr BYTE
pcre2_substitute_16 proto :ptr pcre2_code_16, :PCRE2_SPTR16, :XWORD, :XWORD, :DWORD, :ptr pcre2_match_data_16, :ptr pcre2_match_context_16, :PCRE2_SPTR16, :XWORD, :ptr PCRE2_UCHAR16, :ptr XWORD
pcre2_jit_compile_16 proto :ptr pcre2_code_16, :DWORD
pcre2_jit_match_16 proto :ptr pcre2_code_16, :PCRE2_SPTR16, :XWORD, :XWORD, :DWORD, :ptr pcre2_match_data_16, :ptr pcre2_match_context_16
pcre2_jit_free_unused_memory_16 proto :ptr pcre2_general_context_16
pcre2_jit_stack_create_16 proto :XWORD, :XWORD, :ptr pcre2_general_context_16
pcre2_jit_stack_assign_16 proto :ptr pcre2_match_context_16, :pcre2_jit_callback_16, :POINTER
pcre2_jit_stack_free_16 proto :ptr pcre2_jit_stack_16
pcre2_get_error_message_16 proto :SDWORD, :ptr PCRE2_UCHAR16, :XWORD
pcre2_maketables_16 proto :ptr pcre2_general_context_16
pcre2_maketables_free_16 proto :ptr pcre2_general_context_16, :ptr BYTE

; ------------------------------------------------------------------------------------------------
;Generic names without width suffix

ifndef PCRE2_CODE_UNIT_WIDTH
  if TARGET_STR_TYPE eq STR_TYPE_WIDE
    PCRE2_CODE_UNIT_WIDTH equ 16
  else
    PCRE2_CODE_UNIT_WIDTH equ 8
  endif
endif

if PCRE2_CODE_UNIT_WIDTH eq 8
  PCRE2_UCHAR textequ <PCRE2_UCHAR8>
  PCRE2_SPTR  textequ <PCRE2_SPTR8>
  pcre2_code                                   textequ <pcre2_code_8>
  pcre2_jit_callback                           textequ <pcre2_jit_callback_8>
  pcre2_jit_stack                              textequ <pcre2_jit_stack_8>
  pcre2_real_code                              textequ <pcre2_real_code_8>
  pcre2_real_general_context                   textequ <pcre2_real_general_context_8>
  pcre2_real_compile_context                   textequ <pcre2_real_compile_context_8>
  pcre2_real_convert_context                   textequ <pcre2_real_convert_context_8>
  pcre2_real_match_context                     textequ <pcre2_real_match_context_8>
  pcre2_real_jit_stack                         textequ <pcre2_real_jit_stack_8>
  pcre2_real_match_data                        textequ <pcre2_real_match_data_8>
  pcre2_callout_block                          textequ <pcre2_callout_block_8>
  pcre2_callout_enumerate_block                textequ <pcre2_callout_enumerate_block_8>
  pcre2_substitute_callout_block               textequ <pcre2_substitute_callout_block_8>
  pcre2_general_context                        textequ <pcre2_general_context_8>
  pcre2_compile_context                        textequ <pcre2_compile_context_8>
  pcre2_convert_context                        textequ <pcre2_convert_context_8>
  pcre2_match_context                          textequ <pcre2_match_context_8>
  pcre2_match_data                             textequ <pcre2_match_data_8>
  pcre2_callout_enumerate                      textequ <pcre2_callout_enumerate_8>
  pcre2_code_copy                              textequ <pcre2_code_copy_8>
  pcre2_code_copy_with_tables                  textequ <pcre2_code_copy_with_tables_8>
  pcre2_code_free                              textequ <pcre2_code_free_8>
  pcre2_compile                                textequ <pcre2_compile_8>
  pcre2_compile_context_copy                   textequ <pcre2_compile_context_copy_8>
  pcre2_compile_context_create                 textequ <pcre2_compile_context_create_8>
  pcre2_compile_context_free                   textequ <pcre2_compile_context_free_8>
  pcre2_config                                 textequ <pcre2_config_8>
  pcre2_convert_context_copy                   textequ <pcre2_convert_context_copy_8>
  pcre2_convert_context_create                 textequ <pcre2_convert_context_create_8>
  pcre2_convert_context_free                   textequ <pcre2_convert_context_free_8>
  pcre2_converted_pattern_free                 textequ <pcre2_converted_pattern_free_8>
  pcre2_dfa_match                              textequ <pcre2_dfa_match_8>
  pcre2_general_context_copy                   textequ <pcre2_general_context_copy_8>
  pcre2_general_context_create                 textequ <pcre2_general_context_create_8>
  pcre2_general_context_free                   textequ <pcre2_general_context_free_8>
  pcre2_get_error_message                      textequ <pcre2_get_error_message_8>
  pcre2_get_mark                               textequ <pcre2_get_mark_8>
  pcre2_get_match_data_heapframes_size         textequ <pcre2_get_match_data_heapframes_size_8>
  pcre2_get_match_data_size                    textequ <pcre2_get_match_data_size_8>
  pcre2_get_ovector_pointer                    textequ <pcre2_get_ovector_pointer_8>
  pcre2_get_ovector_count                      textequ <pcre2_get_ovector_count_8>
  pcre2_get_startchar                          textequ <pcre2_get_startchar_8>
  pcre2_jit_compile                            textequ <pcre2_jit_compile_8>
  pcre2_jit_match                              textequ <pcre2_jit_match_8>
  pcre2_jit_free_unused_memory                 textequ <pcre2_jit_free_unused_memory_8>
  pcre2_jit_stack_assign                       textequ <pcre2_jit_stack_assign_8>
  pcre2_jit_stack_create                       textequ <pcre2_jit_stack_create_8>
  pcre2_jit_stack_free                         textequ <pcre2_jit_stack_free_8>
  pcre2_maketables                             textequ <pcre2_maketables_8>
  pcre2_maketables_free                        textequ <pcre2_maketables_free_8>
  pcre2_match                                  textequ <pcre2_match_8>
  pcre2_match_context_copy                     textequ <pcre2_match_context_copy_8>
  pcre2_match_context_create                   textequ <pcre2_match_context_create_8>
  pcre2_match_context_free                     textequ <pcre2_match_context_free_8>
  pcre2_match_data_create                      textequ <pcre2_match_data_create_8>
  pcre2_match_data_create_from_pattern         textequ <pcre2_match_data_create_from_pattern_8>
  pcre2_match_data_free                        textequ <pcre2_match_data_free_8>
  pcre2_next_match                             textequ <pcre2_next_match_8>
  pcre2_pattern_convert                        textequ <pcre2_pattern_convert_8>
  pcre2_pattern_info                           textequ <pcre2_pattern_info_8>
  pcre2_serialize_decode                       textequ <pcre2_serialize_decode_8>
  pcre2_serialize_encode                       textequ <pcre2_serialize_encode_8>
  pcre2_serialize_free                         textequ <pcre2_serialize_free_8>
  pcre2_serialize_get_number_of_codes          textequ <pcre2_serialize_get_number_of_codes_8>
  pcre2_set_bsr                                textequ <pcre2_set_bsr_8>
  pcre2_set_callout                            textequ <pcre2_set_callout_8>
  pcre2_set_character_tables                   textequ <pcre2_set_character_tables_8>
  pcre2_set_compile_extra_options              textequ <pcre2_set_compile_extra_options_8>
  pcre2_set_compile_recursion_guard            textequ <pcre2_set_compile_recursion_guard_8>
  pcre2_set_depth_limit                        textequ <pcre2_set_depth_limit_8>
  pcre2_set_glob_escape                        textequ <pcre2_set_glob_escape_8>
  pcre2_set_glob_separator                     textequ <pcre2_set_glob_separator_8>
  pcre2_set_heap_limit                         textequ <pcre2_set_heap_limit_8>
  pcre2_set_match_limit                        textequ <pcre2_set_match_limit_8>
  pcre2_set_max_varlookbehind                  textequ <pcre2_set_max_varlookbehind_8>
  pcre2_set_max_pattern_length                 textequ <pcre2_set_max_pattern_length_8>
  pcre2_set_max_pattern_compiled_length        textequ <pcre2_set_max_pattern_compiled_length_8>
  pcre2_set_newline                            textequ <pcre2_set_newline_8>
  pcre2_set_parens_nest_limit                  textequ <pcre2_set_parens_nest_limit_8>
  pcre2_set_offset_limit                       textequ <pcre2_set_offset_limit_8>
  pcre2_set_optimize                           textequ <pcre2_set_optimize_8>
  pcre2_set_substitute_callout                 textequ <pcre2_set_substitute_callout_8>
  pcre2_set_substitute_case_callout            textequ <pcre2_set_substitute_case_callout_8>
  pcre2_substitute                             textequ <pcre2_substitute_8>
  pcre2_substring_copy_byname                  textequ <pcre2_substring_copy_byname_8>
  pcre2_substring_copy_bynumber                textequ <pcre2_substring_copy_bynumber_8>
  pcre2_substring_free                         textequ <pcre2_substring_free_8>
  pcre2_substring_get_byname                   textequ <pcre2_substring_get_byname_8>
  pcre2_substring_get_bynumber                 textequ <pcre2_substring_get_bynumber_8>
  pcre2_substring_length_byname                textequ <pcre2_substring_length_byname_8>
  pcre2_substring_length_bynumber              textequ <pcre2_substring_length_bynumber_8>
  pcre2_substring_list_get                     textequ <pcre2_substring_list_get_8>
  pcre2_substring_list_free                    textequ <pcre2_substring_list_free_8>
  pcre2_substring_nametable_scan               textequ <pcre2_substring_nametable_scan_8>
  pcre2_substring_number_from_name             textequ <pcre2_substring_number_from_name_8>
  pcre2_set_recursion_limit                    textequ <pcre2_set_recursion_limit_8>
  pcre2_set_recursion_memory_management        textequ <pcre2_set_recursion_memory_management_8>
elseif PCRE2_CODE_UNIT_WIDTH eq 16
  PCRE2_UCHAR textequ <PCRE2_UCHAR16>
  PCRE2_SPTR  textequ <PCRE2_SPTR16>
  pcre2_code                                   textequ <pcre2_code_16>
  pcre2_jit_callback                           textequ <pcre2_jit_callback_16>
  pcre2_jit_stack                              textequ <pcre2_jit_stack_16>
  pcre2_real_code                              textequ <pcre2_real_code_16>
  pcre2_real_general_context                   textequ <pcre2_real_general_context_16>
  pcre2_real_compile_context                   textequ <pcre2_real_compile_context_16>
  pcre2_real_convert_context                   textequ <pcre2_real_convert_context_16>
  pcre2_real_match_context                     textequ <pcre2_real_match_context_16>
  pcre2_real_jit_stack                         textequ <pcre2_real_jit_stack_16>
  pcre2_real_match_data                        textequ <pcre2_real_match_data_16>
  pcre2_callout_block                          textequ <pcre2_callout_block_16>
  pcre2_callout_enumerate_block                textequ <pcre2_callout_enumerate_block_16>
  pcre2_substitute_callout_block               textequ <pcre2_substitute_callout_block_16>
  pcre2_general_context                        textequ <pcre2_general_context_16>
  pcre2_compile_context                        textequ <pcre2_compile_context_16>
  pcre2_convert_context                        textequ <pcre2_convert_context_16>
  pcre2_match_context                          textequ <pcre2_match_context_16>
  pcre2_match_data                             textequ <pcre2_match_data_16>
  pcre2_callout_enumerate                      textequ <pcre2_callout_enumerate_16>
  pcre2_code_copy                              textequ <pcre2_code_copy_16>
  pcre2_code_copy_with_tables                  textequ <pcre2_code_copy_with_tables_16>
  pcre2_code_free                              textequ <pcre2_code_free_16>
  pcre2_compile                                textequ <pcre2_compile_16>
  pcre2_compile_context_copy                   textequ <pcre2_compile_context_copy_16>
  pcre2_compile_context_create                 textequ <pcre2_compile_context_create_16>
  pcre2_compile_context_free                   textequ <pcre2_compile_context_free_16>
  pcre2_config                                 textequ <pcre2_config_16>
  pcre2_convert_context_copy                   textequ <pcre2_convert_context_copy_16>
  pcre2_convert_context_create                 textequ <pcre2_convert_context_create_16>
  pcre2_convert_context_free                   textequ <pcre2_convert_context_free_16>
  pcre2_converted_pattern_free                 textequ <pcre2_converted_pattern_free_16>
  pcre2_dfa_match                              textequ <pcre2_dfa_match_16>
  pcre2_general_context_copy                   textequ <pcre2_general_context_copy_16>
  pcre2_general_context_create                 textequ <pcre2_general_context_create_16>
  pcre2_general_context_free                   textequ <pcre2_general_context_free_16>
  pcre2_get_error_message                      textequ <pcre2_get_error_message_16>
  pcre2_get_mark                               textequ <pcre2_get_mark_16>
  pcre2_get_match_data_heapframes_size         textequ <pcre2_get_match_data_heapframes_size_16>
  pcre2_get_match_data_size                    textequ <pcre2_get_match_data_size_16>
  pcre2_get_ovector_pointer                    textequ <pcre2_get_ovector_pointer_16>
  pcre2_get_ovector_count                      textequ <pcre2_get_ovector_count_16>
  pcre2_get_startchar                          textequ <pcre2_get_startchar_16>
  pcre2_jit_compile                            textequ <pcre2_jit_compile_16>
  pcre2_jit_match                              textequ <pcre2_jit_match_16>
  pcre2_jit_free_unused_memory                 textequ <pcre2_jit_free_unused_memory_16>
  pcre2_jit_stack_assign                       textequ <pcre2_jit_stack_assign_16>
  pcre2_jit_stack_create                       textequ <pcre2_jit_stack_create_16>
  pcre2_jit_stack_free                         textequ <pcre2_jit_stack_free_16>
  pcre2_maketables                             textequ <pcre2_maketables_16>
  pcre2_maketables_free                        textequ <pcre2_maketables_free_16>
  pcre2_match                                  textequ <pcre2_match_16>
  pcre2_match_context_copy                     textequ <pcre2_match_context_copy_16>
  pcre2_match_context_create                   textequ <pcre2_match_context_create_16>
  pcre2_match_context_free                     textequ <pcre2_match_context_free_16>
  pcre2_match_data_create                      textequ <pcre2_match_data_create_16>
  pcre2_match_data_create_from_pattern         textequ <pcre2_match_data_create_from_pattern_16>
  pcre2_match_data_free                        textequ <pcre2_match_data_free_16>
  pcre2_next_match                             textequ <pcre2_next_match_16>
  pcre2_pattern_convert                        textequ <pcre2_pattern_convert_16>
  pcre2_pattern_info                           textequ <pcre2_pattern_info_16>
  pcre2_serialize_decode                       textequ <pcre2_serialize_decode_16>
  pcre2_serialize_encode                       textequ <pcre2_serialize_encode_16>
  pcre2_serialize_free                         textequ <pcre2_serialize_free_16>
  pcre2_serialize_get_number_of_codes          textequ <pcre2_serialize_get_number_of_codes_16>
  pcre2_set_bsr                                textequ <pcre2_set_bsr_16>
  pcre2_set_callout                            textequ <pcre2_set_callout_16>
  pcre2_set_character_tables                   textequ <pcre2_set_character_tables_16>
  pcre2_set_compile_extra_options              textequ <pcre2_set_compile_extra_options_16>
  pcre2_set_compile_recursion_guard            textequ <pcre2_set_compile_recursion_guard_16>
  pcre2_set_depth_limit                        textequ <pcre2_set_depth_limit_16>
  pcre2_set_glob_escape                        textequ <pcre2_set_glob_escape_16>
  pcre2_set_glob_separator                     textequ <pcre2_set_glob_separator_16>
  pcre2_set_heap_limit                         textequ <pcre2_set_heap_limit_16>
  pcre2_set_match_limit                        textequ <pcre2_set_match_limit_16>
  pcre2_set_max_varlookbehind                  textequ <pcre2_set_max_varlookbehind_16>
  pcre2_set_max_pattern_length                 textequ <pcre2_set_max_pattern_length_16>
  pcre2_set_max_pattern_compiled_length        textequ <pcre2_set_max_pattern_compiled_length_16>
  pcre2_set_newline                            textequ <pcre2_set_newline_16>
  pcre2_set_parens_nest_limit                  textequ <pcre2_set_parens_nest_limit_16>
  pcre2_set_offset_limit                       textequ <pcre2_set_offset_limit_16>
  pcre2_set_optimize                           textequ <pcre2_set_optimize_16>
  pcre2_set_substitute_callout                 textequ <pcre2_set_substitute_callout_16>
  pcre2_set_substitute_case_callout            textequ <pcre2_set_substitute_case_callout_16>
  pcre2_substitute                             textequ <pcre2_substitute_16>
  pcre2_substring_copy_byname                  textequ <pcre2_substring_copy_byname_16>
  pcre2_substring_copy_bynumber                textequ <pcre2_substring_copy_bynumber_16>
  pcre2_substring_free                         textequ <pcre2_substring_free_16>
  pcre2_substring_get_byname                   textequ <pcre2_substring_get_byname_16>
  pcre2_substring_get_bynumber                 textequ <pcre2_substring_get_bynumber_16>
  pcre2_substring_length_byname                textequ <pcre2_substring_length_byname_16>
  pcre2_substring_length_bynumber              textequ <pcre2_substring_length_bynumber_16>
  pcre2_substring_list_get                     textequ <pcre2_substring_list_get_16>
  pcre2_substring_list_free                    textequ <pcre2_substring_list_free_16>
  pcre2_substring_nametable_scan               textequ <pcre2_substring_nametable_scan_16>
  pcre2_substring_number_from_name             textequ <pcre2_substring_number_from_name_16>
  pcre2_set_recursion_limit                    textequ <pcre2_set_recursion_limit_16>
  pcre2_set_recursion_memory_management        textequ <pcre2_set_recursion_memory_management_16>
else
  .err <PCRE2_CODE_UNIT_WIDTH must be 8 or 16>
endif
