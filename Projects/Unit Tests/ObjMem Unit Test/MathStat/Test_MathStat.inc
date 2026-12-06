; ==================================================================================================
; Title:      Test_MathStat.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - Math, statistics, sorting and random.
; Version:    See ObjMemTest.asm
; ==================================================================================================


.const
align 16
MathStat_r8Tol      REAL8 1.0e-9                        ;Absolute tolerance for REAL8 comparisons
MathStat_r8NegTol   REAL8 -1.0e-9
MathStat_r8Zero     REAL8 0.0
MathStat_r8One      REAL8 1.0
MathStat_r8Two      REAL8 2.0
MathStat_r8Four     REAL8 4.0
MathStat_r8Ten      REAL8 10.0
MathStat_r8Thirty   REAL8 30.0
MathStat_r8Fifty    REAL8 50.0
MathStat_r8Quarter  REAL8 0.25
MathStat_r8Nine10   REAL8 0.9
MathStat_r8Mse175   REAL8 0.175

;Variance data set {2,4,4,4,5,5,7,9}: population variance = 4, sample variance = 32/7
MathStat_VarDW      DWORD 2, 4, 4, 4, 5, 5, 7, 9
MathStat_VarQW      QWORD 2, 4, 4, 4, 5, 5, 7, 9
MathStat_VarR4      REAL4 2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0
MathStat_VarR8      REAL8 2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0
MathStat_VarR8b     REAL8 1.5, 2.5                      ;Variance = 0.25

;SLR data: y = 2x + 1 for x = 0..4 => A = 2, B = 1, MSE = 0
;The DWORD/REAL4 arrays are padded with zeros to make an over-read harmless
MathStat_SlrDW      DWORD 1, 3, 5, 7, 9, 0, 0, 0, 0, 0
MathStat_SlrQW      QWORD 1, 3, 5, 7, 9
MathStat_SlrR4      REAL4 1.0, 3.0, 5.0, 7.0, 9.0, 0.0, 0.0, 0.0, 0.0, 0.0
MathStat_SlrR8      REAL8 1.0, 3.0, 5.0, 7.0, 9.0
;SLR data: y = {1,2,2,4} for x = 0..3 => A = 0.9, B = 0.9, MSE = 0.175
MathStat_Slr2QW     QWORD 1, 2, 2, 4
MathStat_Slr2R8     REAL8 1.0, 2.0, 2.0, 4.0

;Radix sort data
MathStat_I32In      SDWORD 5, -3, 0, 2147483647, -2147483648, -3, 1, 0
MathStat_I32Exp     SDWORD -2147483648, -3, -3, 0, 0, 1, 5, 2147483647
MathStat_I32Rev     SDWORD 9, 8, 7, 6, 5, 4, 3, 2
MathStat_I32Asc     SDWORD 2, 3, 4, 5, 6, 7, 8, 9
MathStat_UI32In     DWORD 5, 0FFFFFFFFh, 0, 80000000h, 1, 5
MathStat_UI32Exp    DWORD 0, 1, 5, 5, 80000000h, 0FFFFFFFFh
MathStat_F32In      label REAL4
  REAL4 3.5, -1.0, 0.0
  DWORD 80000000h                                       ;-0.0
  REAL4 2.0, -7.25, 2.0, 100.0
MathStat_F32Exp     label REAL4
  REAL4 -7.25, -1.0
  DWORD 80000000h                                       ;-0.0
  REAL4 0.0, 2.0, 2.0, 3.5, 100.0
MathStat_F64In      label REAL8
  REAL8 3.5, -1.0, 0.0
  QWORD 8000000000000000h                               ;-0.0
  REAL8 2.0, -7.25, 2.0, 100.0, -1.0e300
MathStat_F64Exp     label REAL8
  REAL8 -1.0e300, -7.25, -1.0
  QWORD 8000000000000000h                               ;-0.0
  REAL8 0.0, 2.0, 2.0, 3.5, 100.0

;Expected keys for the pointer sorts (6 records each)
MathStat_PI32Exp    SDWORD -2147483648, -3, -3, 0, 5, 2147483647
MathStat_PUI32Exp   DWORD 0, 1, 5, 5, 80000000h, 0FFFFFFFFh
MathStat_PF32Exp    label REAL4
  REAL4 -7.25, -1.0
  DWORD 80000000h
  REAL4 0.0, 2.0, 3.5
MathStat_PF64Exp    label REAL8
  REAL8 -7.25, -1.0
  QWORD 8000000000000000h
  REAL8 0.0, 2.0, 3.5

.data
;Records for the pointer sorts: QWORD tag + key at offset 8 (padded to 8 bytes)
MathStat_RecI32     QWORD 0, 5, 1, -3, 2, 0, 3, 2147483647, 4, 80000000h, 5, -3
MathStat_RecUI32    QWORD 0, 5, 1, 0FFFFFFFFh, 2, 0, 3, 80000000h, 4, 1, 5, 5
MathStat_RecF32     label QWORD
  QWORD 0
  REAL4 3.5, 0.0
  QWORD 1
  REAL4 -1.0, 0.0
  QWORD 2
  REAL4 0.0, 0.0
  QWORD 3
  DWORD 80000000h, 0
  QWORD 4
  REAL4 -7.25, 0.0
  QWORD 5
  REAL4 2.0, 0.0
MathStat_RecF64     label QWORD
  QWORD 0
  REAL8 3.5
  QWORD 1
  REAL8 -1.0
  QWORD 2
  REAL8 0.0
  QWORD 3
  QWORD 8000000000000000h
  QWORD 4
  REAL8 -7.25
  QWORD 5
  REAL8 2.0

MathStat_PtrI32     POINTER MathStat_RecI32, MathStat_RecI32 + 16, MathStat_RecI32 + 32, \
                            MathStat_RecI32 + 48, MathStat_RecI32 + 64, MathStat_RecI32 + 80
MathStat_PtrUI32    POINTER MathStat_RecUI32, MathStat_RecUI32 + 16, MathStat_RecUI32 + 32, \
                            MathStat_RecUI32 + 48, MathStat_RecUI32 + 64, MathStat_RecUI32 + 80
MathStat_PtrF32     POINTER MathStat_RecF32, MathStat_RecF32 + 16, MathStat_RecF32 + 32, \
                            MathStat_RecF32 + 48, MathStat_RecF32 + 64, MathStat_RecF32 + 80
MathStat_PtrF64     POINTER MathStat_RecF64, MathStat_RecF64 + 16, MathStat_RecF64 + 32, \
                            MathStat_RecF64 + 48, MathStat_RecF64 + 64, MathStat_RecF64 + 80

.data?
align 16
MathStat_SortBuf    QWORD 16 dup (?)                    ;Working copy of the array to sort
MathStat_WorkBuf    QWORD 16 dup (?)                    ;Caller supplied shadow work area
MathStat_KeyBuf     QWORD 16 dup (?)                    ;Keys gathered from a sorted pointer array

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  MathStat_NearR8
; Purpose:    Compare two REAL8 values with an absolute tolerance of 1e-9.
; Arguments:  Arg1: -> REAL8 A.
;             Arg2: -> REAL8 B.
; Return:     eax = TRUE if |A - B| <= 1e-9, otherwise FALSE (also if any of them is NaN).

MathStat_NearR8 proc pA:POINTER, pB:POINTER
  mov xax, pA
  mov xdx, pB
  movsd xmm0, REAL8 ptr [xax]
  subsd xmm0, REAL8 ptr [xdx]
  xor eax, eax
  comisd xmm0, MathStat_r8Tol
  ja @@Exit
  comisd xmm0, MathStat_r8NegTol
  jb @@Exit
  mov eax, TRUE
@@Exit:
  ret
MathStat_NearR8 endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MathStat_IsNaN
; Purpose:    Check if a REAL8 value is NaN.
; Arguments:  Arg1: -> REAL8.
; Return:     eax = TRUE if NaN, otherwise FALSE.

MathStat_IsNaN proc pA:POINTER
  mov xax, pA
  movsd xmm0, REAL8 ptr [xax]
  xor eax, eax
  ucomisd xmm0, xmm0
  setp al
  ret
MathStat_IsNaN endp

; --------------------------------------------------------------------------------------------------
; Procedure:  MathStat_GatherKeys
; Purpose:    Copy the keys (at offset 8 of each record) of a pointer array into a key buffer.
; Arguments:  Arg1: -> POINTER array.
;             Arg2: Number of POINTERs.
;             Arg3: Key size (4 or 8).
;             Arg4: -> Output buffer.
; Return:     Nothing.

MathStat_GatherKeys proc uses xbx xdi xsi pArr:POINTER, dCount:DWORD, dKeySize:DWORD, pOut:POINTER
  mov xsi, pArr
  mov xdi, pOut
  mov ebx, dCount
  .while ebx != 0
    mov xcx, [xsi]
    mov eax, [xcx + 8]
    mov [xdi], eax
    add xdi, 4
    .if dKeySize == 8
      mov eax, [xcx + 12]
      mov [xdi], eax
      add xdi, 4
    .endif
    add xsi, sizeof(POINTER)
    dec ebx
  .endw
  ret
MathStat_GatherKeys endp

;Check a REAL8 variable against an expected REAL8 constant (tolerance 1e-9)
MathStat_AssertR8 macro Var:req, Exp:req, TestName:req
  invoke MathStat_NearR8, addr Var, addr Exp
  TestAssert <eax>, <TestName>                          ;eax != 0 => pass
endm

;Read the FPU TOP field into eax
MathStat_GetFpuTop macro
  fnstsw ax
  and eax, 3800h
endm

TestMathStatFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local r8Var:REAL8, dRes:DWORD, dTop:DWORD, dLoop:DWORD, dMin:DWORD, dMax:DWORD
  local Slr:SLR_DATA

  DbgText "Test group: Math, statistics, sorting and random"
  DbgLine

  fclex                                                 ;Start with clean FPU exception flags

; ==================================================================================================
; CalcVarianceDW / QW / R4 / R8  (population variance: Var = (Y2*N - Y^2)/N^2)
; ==================================================================================================
  ;Known-answer test: {2,4,4,4,5,5,7,9} => population variance 4 (sample variance would be 32/7)
  CheckProc <invoke CalcVarianceDW, offset MathStat_VarDW, 8, addr r8Var>, <CalcVarianceDW>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <CalcVarianceDW test 1>
  MathStat_AssertR8 r8Var, MathStat_r8Four, <CalcVarianceDW test 2>

  CheckProc <invoke CalcVarianceQW, offset MathStat_VarQW, 8, addr r8Var>, <CalcVarianceQW>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <CalcVarianceQW test 1>
  MathStat_AssertR8 r8Var, MathStat_r8Four, <CalcVarianceQW test 2>

  CheckProc <invoke CalcVarianceR4, offset MathStat_VarR4, 8, addr r8Var>, <CalcVarianceR4>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <CalcVarianceR4 test 1>
  MathStat_AssertR8 r8Var, MathStat_r8Four, <CalcVarianceR4 test 2>

  CheckProc <invoke CalcVarianceR8, offset MathStat_VarR8, 8, addr r8Var>, <CalcVarianceR8>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <CalcVarianceR8 test 1>
  MathStat_AssertR8 r8Var, MathStat_r8Four, <CalcVarianceR8 test 2>

  ;Non-integer data: {1.5, 2.5} => 0.25
  CheckProc <invoke CalcVarianceR8, offset MathStat_VarR8b, 2, addr r8Var>, <CalcVarianceR8>
  MathStat_AssertR8 r8Var, MathStat_r8Quarter, <CalcVarianceR8 test 3>

  ;Single element => variance 0
  CheckProc <invoke CalcVarianceDW, offset MathStat_VarDW, 1, addr r8Var>, <CalcVarianceDW>
  MathStat_AssertR8 r8Var, MathStat_r8Zero, <CalcVarianceDW test 3>

  ;Edge test: count 0 => 0/0 => FALSE and NaN; the FPU stack must be balanced afterwards
  ; Was LIBRARY BUG (fixed): test 4 fails - the proc stores NaN but returns TRUE. The exception check uses
  ;   MASK(fOverflow or fZeroDiv or fDenorm or fInvOp), which ORs the bit positions (3|2|1|0 = 3)
  ;   before applying MASK, instead of MASK fOverflow or MASK fZeroDiv or ... so the invalid
  ;   operation flag (IE) is not detected. The same expression is used in SLR_Calc_AB*_XP.inc.
  MathStat_GetFpuTop
  mov dTop, eax
  CheckProc <invoke CalcVarianceR8, offset MathStat_VarR8, 0, addr r8Var>, <CalcVarianceR8>
  mov dRes, eax
  TestAssert <dRes == FALSE>, <CalcVarianceR8 test 4>
  invoke MathStat_IsNaN, addr r8Var
  TestAssert <eax>, <CalcVarianceR8 test 5>
  ; Note: the 64-bit error path of CalcVariance_XP.inc pops only 2 of the 3 loaded values
  ;   ("fUnload 2" without the fstp of the success path), which would leak one FPU register.
  ;   This test checks the FPU stack balance; it passes today only because the error path is
  ;   not reached (see test 4).
  MathStat_GetFpuTop
  .if eax == dTop
    TestPass "CalcVarianceR8 test 6: Pass"
  .else
    TestFail "CalcVarianceR8 test 6: FAIL"
    fstp st(0)                                          ;Rebalance the FPU stack
  .endif
  fclex

  DbgLine

; ==================================================================================================
; SLR_Init  (precomputes X = N(N-1)/2, X2 = X(2N-1)/3, Q = N^2(N^2-1)/12)
; ==================================================================================================
  ;Known-answer test: N = 5 => X = 10, X2 = 30, Q = 50, outputs initialized to NaN
  m2m Slr.pData, offset MathStat_SlrQW, xax
  mov Slr.xCount, 5
  CheckProc <invoke SLR_Init, addr Slr>, <SLR_Init>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <SLR_Init test 1>
  MathStat_AssertR8 Slr.r8X, MathStat_r8Ten, <SLR_Init test 2>
  MathStat_AssertR8 Slr.r8X2, MathStat_r8Thirty, <SLR_Init test 3>
  MathStat_AssertR8 Slr.r8Q, MathStat_r8Fifty, <SLR_Init test 4>
  invoke MathStat_IsNaN, addr Slr.r8Slope
  TestAssert <eax>, <SLR_Init test 5>

  ;Negative tests: NULL structure, NULL data, zero count => FALSE
  CheckProc <invoke SLR_Init, NULL>, <SLR_Init>
  TestAssert <eax == FALSE>, <SLR_Init test 6>
  mov Slr.xCount, 0
  CheckProc <invoke SLR_Init, addr Slr>, <SLR_Init>
  TestAssert <eax == FALSE>, <SLR_Init test 7>
  mov Slr.pData, NULL
  mov Slr.xCount, 5
  CheckProc <invoke SLR_Init, addr Slr>, <SLR_Init>
  TestAssert <eax == FALSE>, <SLR_Init test 8>

  DbgLine

; ==================================================================================================
; SLR_Calc_AB_DW / QW / R4 / R8  (slope A and intercept B of y = A*x + B, x = 0..N-1)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): SLR_Calc_AB_XP.inc / SLR_Calc_AB_MSE_XP.inc advance the data pointer by
  ;   sizeof QWORD for every SRC_TYPE, so the DWORD and REAL4 variants skip every other element
  ;   (and over-read the array). The DW/R4 tests below are expected to fail until fixed.
  ;Known-answer test: y = 2x + 1 => A = 2, B = 1
  m2m Slr.pData, offset MathStat_SlrDW, xax
  mov Slr.xCount, 5
  invoke SLR_Init, addr Slr
  CheckProc <invoke SLR_Calc_AB_DW, addr Slr>, <SLR_Calc_AB_DW>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <SLR_Calc_AB_DW test 1>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Two, <SLR_Calc_AB_DW test 2>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8One, <SLR_Calc_AB_DW test 3>

  m2m Slr.pData, offset MathStat_SlrQW, xax
  CheckProc <invoke SLR_Calc_AB_QW, addr Slr>, <SLR_Calc_AB_QW>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <SLR_Calc_AB_QW test 1>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Two, <SLR_Calc_AB_QW test 2>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8One, <SLR_Calc_AB_QW test 3>
  invoke MathStat_IsNaN, addr Slr.r8MSE                 ;MSE is not computed => NaN
  TestAssert <eax>, <SLR_Calc_AB_QW test 4>

  m2m Slr.pData, offset MathStat_SlrR4, xax
  CheckProc <invoke SLR_Calc_AB_R4, addr Slr>, <SLR_Calc_AB_R4>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <SLR_Calc_AB_R4 test 1>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Two, <SLR_Calc_AB_R4 test 2>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8One, <SLR_Calc_AB_R4 test 3>

  m2m Slr.pData, offset MathStat_SlrR8, xax
  CheckProc <invoke SLR_Calc_AB_R8, addr Slr>, <SLR_Calc_AB_R8>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <SLR_Calc_AB_R8 test 1>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Two, <SLR_Calc_AB_R8 test 2>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8One, <SLR_Calc_AB_R8 test 3>

  ;Negative test: NULL data => FALSE and NaN results
  mov Slr.pData, NULL
  CheckProc <invoke SLR_Calc_AB_R8, addr Slr>, <SLR_Calc_AB_R8>
  mov dRes, eax
  TestAssert <dRes == FALSE>, <SLR_Calc_AB_R8 test 4>
  invoke MathStat_IsNaN, addr Slr.r8Slope
  TestAssert <eax>, <SLR_Calc_AB_R8 test 5>
  fclex

  DbgLine

; ==================================================================================================
; SLR_Calc_AB_MSE_DW / QW / R4 / R8  (A, B and the mean squared error)
; ==================================================================================================
  ;Known-answer test: y = 2x + 1 => A = 2, B = 1, MSE = 0
  m2m Slr.pData, offset MathStat_SlrDW, xax
  mov Slr.xCount, 5
  invoke SLR_Init, addr Slr
  CheckProc <invoke SLR_Calc_AB_MSE_DW, addr Slr>, <SLR_Calc_AB_MSE_DW>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <SLR_Calc_AB_MSE_DW test 1>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Two, <SLR_Calc_AB_MSE_DW test 2>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8One, <SLR_Calc_AB_MSE_DW test 3>
  MathStat_AssertR8 Slr.r8MSE, MathStat_r8Zero, <SLR_Calc_AB_MSE_DW test 4>

  m2m Slr.pData, offset MathStat_SlrQW, xax
  CheckProc <invoke SLR_Calc_AB_MSE_QW, addr Slr>, <SLR_Calc_AB_MSE_QW>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <SLR_Calc_AB_MSE_QW test 1>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Two, <SLR_Calc_AB_MSE_QW test 2>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8One, <SLR_Calc_AB_MSE_QW test 3>
  MathStat_AssertR8 Slr.r8MSE, MathStat_r8Zero, <SLR_Calc_AB_MSE_QW test 4>

  m2m Slr.pData, offset MathStat_SlrR4, xax
  CheckProc <invoke SLR_Calc_AB_MSE_R4, addr Slr>, <SLR_Calc_AB_MSE_R4>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <SLR_Calc_AB_MSE_R4 test 1>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Two, <SLR_Calc_AB_MSE_R4 test 2>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8One, <SLR_Calc_AB_MSE_R4 test 3>
  MathStat_AssertR8 Slr.r8MSE, MathStat_r8Zero, <SLR_Calc_AB_MSE_R4 test 4>

  m2m Slr.pData, offset MathStat_SlrR8, xax
  CheckProc <invoke SLR_Calc_AB_MSE_R8, addr Slr>, <SLR_Calc_AB_MSE_R8>
  mov dRes, eax
  TestAssert <dRes == TRUE>, <SLR_Calc_AB_MSE_R8 test 1>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Two, <SLR_Calc_AB_MSE_R8 test 2>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8One, <SLR_Calc_AB_MSE_R8 test 3>
  MathStat_AssertR8 Slr.r8MSE, MathStat_r8Zero, <SLR_Calc_AB_MSE_R8 test 4>

  ;Non-zero residuals: y = {1,2,2,4} => A = 0.9, B = 0.9, MSE = 0.175
  m2m Slr.pData, offset MathStat_Slr2QW, xax
  mov Slr.xCount, 4
  invoke SLR_Init, addr Slr
  CheckProc <invoke SLR_Calc_AB_MSE_QW, addr Slr>, <SLR_Calc_AB_MSE_QW>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Nine10, <SLR_Calc_AB_MSE_QW test 5>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8Nine10, <SLR_Calc_AB_MSE_QW test 6>
  MathStat_AssertR8 Slr.r8MSE, MathStat_r8Mse175, <SLR_Calc_AB_MSE_QW test 7>

  m2m Slr.pData, offset MathStat_Slr2R8, xax
  CheckProc <invoke SLR_Calc_AB_MSE_R8, addr Slr>, <SLR_Calc_AB_MSE_R8>
  MathStat_AssertR8 Slr.r8Slope, MathStat_r8Nine10, <SLR_Calc_AB_MSE_R8 test 5>
  MathStat_AssertR8 Slr.r8Intercept, MathStat_r8Nine10, <SLR_Calc_AB_MSE_R8 test 6>
  MathStat_AssertR8 Slr.r8MSE, MathStat_r8Mse175, <SLR_Calc_AB_MSE_R8 test 7>

  ;Negative test: NULL structure => FALSE
  CheckProc <invoke SLR_Calc_AB_MSE_R8, NULL>, <SLR_Calc_AB_MSE_R8>
  TestAssert <eax == FALSE>, <SLR_Calc_AB_MSE_R8 test 8>
  fclex

  DbgLine

; ==================================================================================================
; RadixSortI32  (ascending sort of SDWORDs)
; ==================================================================================================
  ; Was LIBRARY BUG (fixed): (32 bit) RadixSortX use "ret 8" instead of "ret 12" and RadixSortPtrX "ret 12" instead of
  ;        "ret 16" => esp is not restored.
  ;Negatives, duplicates, extremes; automatic work area
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_I32In, 8*sizeof(SDWORD)
  CheckProc <invoke RadixSortI32, offset MathStat_SortBuf, 8, NULL>, <RadixSortI32>
  TestAssert <eax == TRUE>, <RadixSortI32 test 1>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_I32Exp, 8*sizeof(SDWORD)
  TestAssert <eax == 0>, <RadixSortI32 test 2>

  ;Caller supplied work area
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_I32In, 8*sizeof(SDWORD)
  CheckProc <invoke RadixSortI32, offset MathStat_SortBuf, 8, offset MathStat_WorkBuf>, <RadixSortI32>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_I32Exp, 8*sizeof(SDWORD)
  TestAssert <eax == 0>, <RadixSortI32 test 3>

  ;Reversed input
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_I32Rev, 8*sizeof(SDWORD)
  CheckProc <invoke RadixSortI32, offset MathStat_SortBuf, 8, NULL>, <RadixSortI32>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_I32Asc, 8*sizeof(SDWORD)
  TestAssert <eax == 0>, <RadixSortI32 test 4>

  ;Already sorted input
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_I32Asc, 8*sizeof(SDWORD)
  CheckProc <invoke RadixSortI32, offset MathStat_SortBuf, 8, NULL>, <RadixSortI32>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_I32Asc, 8*sizeof(SDWORD)
  TestAssert <eax == 0>, <RadixSortI32 test 5>

  ;Single element and empty array: untouched, TRUE
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_I32Rev, 8*sizeof(SDWORD)
  CheckProc <invoke RadixSortI32, offset MathStat_SortBuf, 1, NULL>, <RadixSortI32>
  TestAssert <eax == TRUE>, <RadixSortI32 test 6>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_I32Rev, 8*sizeof(SDWORD)
  TestAssert <eax == 0>, <RadixSortI32 test 7>
  CheckProc <invoke RadixSortI32, offset MathStat_SortBuf, 0, NULL>, <RadixSortI32>
  TestAssert <eax == TRUE>, <RadixSortI32 test 8>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_I32Rev, 8*sizeof(SDWORD)
  TestAssert <eax == 0>, <RadixSortI32 test 9>

  DbgLine

; ==================================================================================================
; RadixSortUI32  (ascending sort of DWORDs)
; ==================================================================================================
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_UI32In, 6*sizeof(DWORD)
  CheckProc <invoke RadixSortUI32, offset MathStat_SortBuf, 6, NULL>, <RadixSortUI32>
  TestAssert <eax == TRUE>, <RadixSortUI32 test 1>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_UI32Exp, 6*sizeof(DWORD)
  TestAssert <eax == 0>, <RadixSortUI32 test 2>

  invoke MemClone, offset MathStat_SortBuf, offset MathStat_UI32In, 6*sizeof(DWORD)
  CheckProc <invoke RadixSortUI32, offset MathStat_SortBuf, 6, offset MathStat_WorkBuf>, <RadixSortUI32>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_UI32Exp, 6*sizeof(DWORD)
  TestAssert <eax == 0>, <RadixSortUI32 test 3>

  DbgLine

; ==================================================================================================
; RadixSortF32  (ascending sort of REAL4s, -0.0 sorts before +0.0)
; ==================================================================================================
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_F32In, 8*sizeof(REAL4)
  CheckProc <invoke RadixSortF32, offset MathStat_SortBuf, 8, NULL>, <RadixSortF32>
  TestAssert <eax == TRUE>, <RadixSortF32 test 1>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_F32Exp, 8*sizeof(REAL4)
  TestAssert <eax == 0>, <RadixSortF32 test 2>

  invoke MemClone, offset MathStat_SortBuf, offset MathStat_F32In, 8*sizeof(REAL4)
  CheckProc <invoke RadixSortF32, offset MathStat_SortBuf, 8, offset MathStat_WorkBuf>, <RadixSortF32>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_F32Exp, 8*sizeof(REAL4)
  TestAssert <eax == 0>, <RadixSortF32 test 3>

  ;Already sorted input stays sorted
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_F32Exp, 8*sizeof(REAL4)
  CheckProc <invoke RadixSortF32, offset MathStat_SortBuf, 8, NULL>, <RadixSortF32>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_F32Exp, 8*sizeof(REAL4)
  TestAssert <eax == 0>, <RadixSortF32 test 4>

  DbgLine

; ==================================================================================================
; RadixSortF64  (ascending sort of REAL8s, -0.0 sorts before +0.0)
; ==================================================================================================
  ; Was CRASH (fixed in the library): RadixSortF64 crashes (access violation) with or without a caller supplied work area.
  ;   In RadixSort64.inc, SortRadixData64 loads the radix index with "mov rax, [rsp + rcx*sizeof(DWORD)]",
  ;   i.e. a QWORD read from the DWORD counter array: the upper half is the next counter, so the
  ;   destination index is huge and the store faults.
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_F64In, 9*sizeof(REAL8)
  CheckProc <invoke RadixSortF64, offset MathStat_SortBuf, 9, NULL>, <RadixSortF64>
  TestAssert <eax == TRUE>, <RadixSortF64 test 1>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_F64Exp, 9*sizeof(REAL8)
  TestAssert <eax == 0>, <RadixSortF64 test 2>
  invoke MemClone, offset MathStat_SortBuf, offset MathStat_F64In, 9*sizeof(REAL8)
  CheckProc <invoke RadixSortF64, offset MathStat_SortBuf, 9, offset MathStat_WorkBuf>, <RadixSortF64>
  invoke MemComp, offset MathStat_SortBuf, offset MathStat_F64Exp, 9*sizeof(REAL8)
  TestAssert <eax == 0>, <RadixSortF64 test 3>

  DbgLine

; ==================================================================================================
; RadixSortPtrI32 / PtrUI32 / PtrF32 / PtrF64  (sort POINTERs by a key at offset 8 of the record)
; ==================================================================================================
  ; Was CRASH (fixed in the library): all four 64-bit pointer radix sorts crash (access violation), each tested in isolation
  ;   with a caller supplied work area. RadixSort64.inc bugs: CountRadixPtr advances by
  ;   sizeof(DWORD) per POINTER entry (array size is Count*8), SortRadixPtr loads the POINTER with
  ;   "mov eax, [Src + rdx]" (truncated to 32 bits), scales the index with shl 2 but steps by 8,
  ;   and reads the radix index as a QWORD from the DWORD counter array. In addition, after
  ;   VirtualAlloc (pWorkArea = NULL) r8 (= dOffset) is no longer valid.

  invoke MemClone, offset MathStat_SortBuf, offset MathStat_PtrI32, 6*sizeof(POINTER)
  CheckProc <invoke RadixSortPtrI32, offset MathStat_SortBuf, 6, 8, offset MathStat_WorkBuf>, <RadixSortPtrI32>
  TestAssert <eax == TRUE>, <RadixSortPtrI32 test 1>
  invoke MathStat_GatherKeys, offset MathStat_SortBuf, 6, 4, offset MathStat_KeyBuf
  invoke MemComp, offset MathStat_KeyBuf, offset MathStat_PI32Exp, 6*sizeof(SDWORD)
  TestAssert <eax == 0>, <RadixSortPtrI32 test 2>

  invoke MemClone, offset MathStat_SortBuf, offset MathStat_PtrUI32, 6*sizeof(POINTER)
  CheckProc <invoke RadixSortPtrUI32, offset MathStat_SortBuf, 6, 8, offset MathStat_WorkBuf>, <RadixSortPtrUI32>
  TestAssert <eax == TRUE>, <RadixSortPtrUI32 test 1>
  invoke MathStat_GatherKeys, offset MathStat_SortBuf, 6, 4, offset MathStat_KeyBuf
  invoke MemComp, offset MathStat_KeyBuf, offset MathStat_PUI32Exp, 6*sizeof(DWORD)
  TestAssert <eax == 0>, <RadixSortPtrUI32 test 2>

  invoke MemClone, offset MathStat_SortBuf, offset MathStat_PtrF32, 6*sizeof(POINTER)
  CheckProc <invoke RadixSortPtrF32, offset MathStat_SortBuf, 6, 8, offset MathStat_WorkBuf>, <RadixSortPtrF32>
  TestAssert <eax == TRUE>, <RadixSortPtrF32 test 1>
  invoke MathStat_GatherKeys, offset MathStat_SortBuf, 6, 4, offset MathStat_KeyBuf
  invoke MemComp, offset MathStat_KeyBuf, offset MathStat_PF32Exp, 6*sizeof(REAL4)
  TestAssert <eax == 0>, <RadixSortPtrF32 test 2>

  invoke MemClone, offset MathStat_SortBuf, offset MathStat_PtrF64, 6*sizeof(POINTER)
  CheckProc <invoke RadixSortPtrF64, offset MathStat_SortBuf, 6, 8, offset MathStat_WorkBuf>, <RadixSortPtrF64>
  TestAssert <eax == TRUE>, <RadixSortPtrF64 test 1>
  invoke MathStat_GatherKeys, offset MathStat_SortBuf, 6, 8, offset MathStat_KeyBuf
  invoke MemComp, offset MathStat_KeyBuf, offset MathStat_PF64Exp, 6*sizeof(REAL8)
  TestAssert <eax == 0>, <RadixSortPtrF64 test 2>


  DbgLine

; ==================================================================================================
; Random32  (Park-Miller, result in [0..Limit-1])
; ==================================================================================================
  CheckProc <invoke Random32, 10>, <Random32>
  mov dRes, FALSE
  .if eax < 10
    mov dRes, TRUE
  .endif
  TestAssert <dRes == TRUE>, <Random32 test 1>

  ;1000 calls with limit 10: all in range, and more than one distinct value
  mov dMin, -1
  mov dMax, 0
  mov dRes, TRUE
  mov dLoop, 1000
  .while dLoop != 0
    invoke Random32, 10
    .if eax >= 10
      mov dRes, FALSE
    .endif
    .if eax < dMin
      mov dMin, eax
    .endif
    .if eax > dMax
      mov dMax, eax
    .endif
    dec dLoop
  .endw
  TestAssert <dRes == TRUE>, <Random32 test 2>
  mov eax, dMax
  sub eax, dMin                                         ;dMax - dMin != 0 => at least 2 values
  TestAssert <eax>, <Random32 test 3>

  ;Limit 1 => always 0
  mov dRes, TRUE
  mov dLoop, 100
  .while dLoop != 0
    invoke Random32, 1
    .if eax != 0
      mov dRes, FALSE
    .endif
    dec dLoop
  .endw
  TestAssert <dRes == TRUE>, <Random32 test 4>

  DbgLine

  ret
TestMathStatFunctions endp
