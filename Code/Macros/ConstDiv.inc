;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
; Biterider                                                ;
; 2019: extension of the original macros for signed        ;
;    dividends and 64-bit dividends                        ;
; 2026-12:                                                 ;
; - remainder computed as x - q*d (exact)                  ;
; - divisor 1, negative divisors for the signed macros     ;
; - 64-bit macros with 64-bit magic numbers                ;
; - signed macros use signed magic numbers (branch free)   ;
; - optional AuxReg to avoid stack use                     ;
;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
; by qWord, 2009                                           ;
; - the original source code for the used algorithm can be ;
;   obtained through AMD's Optimization Guide              ;
; - thanks go to raymond for improving the algorithm       ;
;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;

; macros of interest:
;  +--------------------------+-------------------------------------------+
;  | macro/param              | description                               |
;  +--------------------------+-------------------------------------------+
;  | cdiv imm32               | EDX = EAX / imm32         (unsigned)      |
;  | cmod imm32 [,AuxReg]     | EDX = EAX MOD imm32       (unsigned)      |
;  | cDivMod imm32 [,AuxReg]  | EAX = EAX / imm32, EDX = EAX MOD imm32    |
;  +--------------------------+-------------------------------------------+
;  | icdiv imm32 [,AuxReg]    | signed versions: the quotient is          |
;  | icmod imm32 [,AuxReg]    | truncated toward zero and the remainder   |
;  | icDivMod imm32 [,AuxReg] | has the sign of the dividend (like IDIV). |
;  |                          | imm32 = -80000000h .. 7FFFFFFFh           |
;  +--------------------------+-------------------------------------------+
;  | cdiv64, cmod64,          | 64-bit versions (RAX/RDX instead of       |
;  | cDivMod64, icdiv64,      | EAX/EDX), 64-bit targets only.            |
;  | icmod64, icDivMod64      | Unsigned: imm32 = 1 .. 0FFFFFFFFh         |
;  +--------------------------+-------------------------------------------+
;  USES: EAX/RAX, EDX/RDX. Some divisors need the dividend once more; it is kept in AuxReg
;        (any register except EAX/EDX, same size as the dividend) or, if AuxReg is omitted, in
;        one stack slot (push / lea xsp,[xsp+@WordSize]). AuxReg is destroyed.
;        Divisor 0 is an error, divisor 1 is accepted with a warning.


;===============================================================;
; internal helpers                                              ;
;===============================================================;

;Checks an unsigned divisor. Returns 0 = error, 1 = divisor is 1, 2 = divisor >= 2
??cd_CheckDivisor macro imm32:req
  IF (imm32) LT 0
    .err <ConstDiv: negative divisor (use the signed macros)>
    EXITM <0>
  ELSEIF (imm32) EQ 0
    .err <ConstDiv: division by zero>
    EXITM <0>
  ELSEIF (imm32) GT 0FFFFFFFFh
    .err <ConstDiv: divisor exceeds 32 bits>
    EXITM <0>
  ELSEIF (imm32) EQ 1
    %echo WARNING: ConstDiv: division by 1 is senseless
    EXITM <1>
  ENDIF
  EXITM <2>
endm

;Checks a signed divisor. Returns 0 = error, 1 = divisor is +/-1, 2 = otherwise
??cd_CheckSDivisor macro imm32:req
  IF (imm32) EQ 0
    .err <ConstDiv: division by zero>
    EXITM <0>
  ELSEIF ((imm32) LT -80000000h) OR ((imm32) GT 7FFFFFFFh)
    .err <ConstDiv: signed divisor out of range (-80000000h .. 7FFFFFFFh)>
    EXITM <0>
  ELSEIF ((imm32) EQ 1) OR ((imm32) EQ -1)
    %echo WARNING: ConstDiv: division by +/-1 is senseless
    EXITM <1>
  ENDIF
  EXITM <2>
endm

??cd_Check64 macro
  IF @WordSize NE 8
    .err <ConstDiv: 64-bit macros require a 64-bit target>
    EXITM <0>
  ENDIF
  EXITM <1>
endm

;Rejects EAX/EDX/RAX/RDX as AuxReg
??cd_CheckAux macro Aux
  IFNB <Aux>
    FOR ??cd_Reg, <al,ah,ax,eax,rax,xax,dl,dh,dx,edx,rdx,xdx>
      IFIDNI <Aux>, <??cd_Reg>
        .err <ConstDiv: AuxReg must not be EAX/EDX/RAX/RDX>
      ENDIF
    ENDM
  ENDIF
endm

;Saves the dividend (Reg = eax or rax) in Aux or on the stack and sets ??cd_XOp to its location
??cd_SaveX macro Reg:req, Aux
  IFB <Aux>
    push xax
    IFIDNI <Reg>, <eax>
      ??cd_XOp textequ <DWORD ptr [xsp]>
    ELSE
      ??cd_XOp textequ <QWORD ptr [rsp]>
    ENDIF
  ELSE
    mov Aux, Reg
    ??cd_XOp textequ <Aux>
  ENDIF
endm

;Releases the stack slot of ??cd_SaveX (flags are preserved)
??cd_DropX macro Aux
  IFB <Aux>
    lea xsp, [xsp + @WordSize]
  ENDIF
endm

;Long division at assembly time: cd_q = floor(r0 * 2^64 / num), cd_r = remainder.
;Requires 0 <= r0 < num < 2^32. 16-bit limbs keep all intermediate values below 2^48.
??cd_Div2p64 macro r0:req, num:req
  cd_r = r0
  cd_q = 0
  REPEAT 4
    cd_t = cd_r SHL 16
    cd_q = (cd_q SHL 16) OR (cd_t / (num))
    cd_r = cd_t MOD (num)
  ENDM
endm


;===============================================================;
; unsigned 32-bit                                               ;
;===============================================================;

;---------------------------------------------------------------;
; internal: EDX = EAX / imm32 (unsigned), imm32 >= 2.           ;
; USES: EAX, EDX                                                ;
;                                                by qWord, 2009 ;
;---------------------------------------------------------------;
??cd_Quot32 macro imm32:req
  make_c32 imm32
  IF mc32_a EQ 0
    mov edx, mc32_m
    mul edx
    IF mc32_s NE 0
      shr edx, mc32_s
    ENDIF
  ELSEIF mc32_a EQ 1                                    ;;q = ((x+1)*m) >> (32+s)
    mov edx, mc32_m
    add eax, 1                                          ;;Saturating increment (branch free):
    sbb eax, 0                                          ;;  0FFFFFFFFh stays 0FFFFFFFFh
    mul edx
    IF mc32_s NE 0
      shr edx, mc32_s
    ENDIF
  ELSEIF mc32_a EQ 2                                    ;;imm32 >= 2^31 => quotient is 0 or 1
    xor edx, edx
    cmp eax, imm32
    sbb edx, -1
  ELSE                                                  ;;Power of 2
    shr eax, mc32_s
    mov edx, eax
  ENDIF
endm

;---------------------------------------------------------------;
; divides (unsigned) EAX by a constant.                         ;
; In:   imm32   = divisor (1 .. 0FFFFFFFFh)                     ;
;       EAX     = dividend                                      ;
; Out:  EDX     = quotient                                      ;
; USES: EAX,EDX                                                 ;
;---------------------------------------------------------------;
cdiv macro imm32:req
  ??cd_Chk = ??cd_CheckDivisor(imm32)
  IF ??cd_Chk EQ 1
    mov edx, eax
  ELSEIF ??cd_Chk EQ 2
    ??cd_Quot32 imm32
  ENDIF
endm

;---------------------------------------------------------------;
; quotient and remainder (unsigned). Remainder = x - q*d.       ;
; In:   imm32   = divisor (1 .. 0FFFFFFFFh)                     ;
;       EAX     = dividend                                      ;
;       AuxReg  = optional 32-bit scratch register              ;
; Out:  EAX     = quotient                                      ;
;       EDX     = remainder                                     ;
; USES: EAX,EDX,AuxReg or 1 stack slot                          ;
;---------------------------------------------------------------;
cDivMod macro imm32:req, AuxReg
  ??cd_CheckAux AuxReg
  ??cd_Chk = ??cd_CheckDivisor(imm32)
  IF ??cd_Chk EQ 1
    xor edx, edx
  ELSEIF ??cd_Chk EQ 2
    make_c32 imm32
    IF mc32_a EQ 2                                      ;;imm32 >= 2^31
      mov edx, eax
      xor eax, eax
      cmp edx, imm32
      sbb eax, -1
      .if !ZERO?
        sub edx, imm32
      .endif
    ELSEIF mc32_a EQ 3                                  ;;Power of 2
      mov edx, eax
      shr eax, mc32_s
      and edx, NOT(0FFFFFFFFh SHL mc32_s)
    ELSE
      ??cd_SaveX eax, AuxReg
      ??cd_Quot32 imm32                                 ;;EDX = q
      mov eax, edx
      imul edx, edx, -(imm32)                           ;;-q*d (imm32 < 2^31 here)
      add edx, ??cd_XOp                                 ;;x - q*d
      ??cd_DropX AuxReg
    ENDIF
  ENDIF
endm

;---------------------------------------------------------------;
; remainder (unsigned)                                          ;
; Out:  EDX     = remainder (EAX = quotient)                    ;
;---------------------------------------------------------------;
cmod macro imm32:req, AuxReg
  cDivMod imm32, AuxReg
endm


;===============================================================;
; signed                                                        ;
;                                                               ;
; Signed magic numbers (Granlund/Montgomery, Hacker's Delight   ;
; 10-1), W = 32 or 64, ad = |d|, l = ceil(log2(ad)):            ;
;  1. p = W-2+l: M = floor(2^p/ad)+1 < 2^(W-1),                 ;
;     valid if ad - (2^p MOD ad) <= 2^(p-W+1)                   ;
;     => q = mulhi(x,M) SAR (p-W)                               ;
;  2. otherwise p = W-1+l: M >= 2^(W-1) is used as M-2^W        ;
;     => q = (mulhi(x,M) + x) SAR (p-W)                         ;
;  then q = q + (q SHR (W-1)) (round toward zero), negated if   ;
;  d < 0. Powers of 2: q = (x + bias) SAR k.                    ;
;===============================================================;

;Plan for a signed divisor. Out: cd_sk (0 = power of 2, 1 = no add, 2 = add), cd_sm, cd_ss
??cd_SPlan macro imm32:req, W:req
  cd_ad = imm32
  IF cd_ad LT 0
    cd_ad = -cd_ad
  ENDIF
  IF (cd_ad AND (cd_ad - 1)) EQ 0
    cd_sk = 0
    cd_ss = @BSR_DWORD(%cd_ad)
  ELSE
    cd_l = @BSR_DWORD(%cd_ad) + 1
    IF W EQ 32
      cd_p = 30 + cd_l                                  ;;<= 61
      cd_q = (1 SHL cd_p) / cd_ad
      cd_r = (1 SHL cd_p) MOD cd_ad
      IF (cd_ad - cd_r) LE (1 SHL (cd_p - 31))
        cd_sk = 1
        cd_sm = cd_q + 1
        cd_ss = cd_p - 32
      ELSE
        cd_p = 31 + cd_l                                ;;<= 62
        cd_sk = 2
        cd_sm = (1 SHL cd_p) / cd_ad + 1
        cd_ss = cd_p - 32
      ENDIF
    ELSE
      ??cd_Div2p64 %(1 SHL (cd_l - 2)), %cd_ad          ;;p = 62 + l
      IF (cd_ad - cd_r) LE (1 SHL (cd_l - 1))
        cd_sk = 1
        cd_sm = cd_q + 1
        cd_ss = cd_l - 2
      ELSE
        ??cd_Div2p64 %(1 SHL (cd_l - 1)), %cd_ad        ;;p = 63 + l
        cd_sk = 2
        cd_sm = cd_q + 1
        cd_ss = cd_l - 1
      ENDIF
    ENDIF
  ENDIF
endm

;---------------------------------------------------------------;
; internal: EDX = EAX / imm32 (signed), |imm32| >= 2.           ;
; Shared = 1: the dividend was already saved by ??cd_SaveX.     ;
; USES: EAX, EDX, AuxReg or 1 stack slot                        ;
;---------------------------------------------------------------;
??cd_SQuot32 macro imm32:req, AuxReg, Shared:=<0>
  ??cd_SPlan imm32, 32
  IF cd_sk EQ 0                                         ;;Power of 2
    cdq
    shr edx, 32 - cd_ss                                 ;;Bias = 2^k-1 for negative x
    add eax, edx
    sar eax, cd_ss
    mov edx, eax
  ELSE
    IF (cd_sk EQ 2) AND (Shared EQ 0)
      ??cd_SaveX eax, AuxReg
    ENDIF
    mov edx, cd_sm
    imul edx
    IF cd_sk EQ 2
      add edx, ??cd_XOp
      IF Shared EQ 0
        ??cd_DropX AuxReg
      ENDIF
    ENDIF
    IF cd_ss NE 0
      sar edx, cd_ss
    ENDIF
    mov eax, edx
    shr eax, 31
    add edx, eax
  ENDIF
  IF (imm32) LT 0
    neg edx
  ENDIF
endm

;---------------------------------------------------------------;
; In:   imm32   = divisor (-80000000h .. 7FFFFFFFh)             ;
;       EAX     = dividend (signed)                             ;
;       AuxReg  = optional 32-bit scratch register              ;
; Out:  EDX     = quotient                                      ;
; USES: EAX,EDX,AuxReg or 1 stack slot (only some divisors)     ;
;---------------------------------------------------------------;
icdiv macro imm32:req, AuxReg
  ??cd_CheckAux AuxReg
  ??cd_Chk = ??cd_CheckSDivisor(imm32)
  IF ??cd_Chk EQ 1
    mov edx, eax
    IF (imm32) LT 0
      neg edx
    ENDIF
  ELSEIF ??cd_Chk EQ 2
    ??cd_SQuot32 imm32, AuxReg
  ENDIF
endm

;---------------------------------------------------------------;
; Out:  EAX     = quotient                                      ;
;       EDX     = remainder (sign of the dividend)              ;
; USES: EAX,EDX,AuxReg or 1 stack slot                          ;
;---------------------------------------------------------------;
icDivMod macro imm32:req, AuxReg
  ??cd_CheckAux AuxReg
  ??cd_Chk = ??cd_CheckSDivisor(imm32)
  IF ??cd_Chk EQ 1
    IF (imm32) LT 0
      neg eax
    ENDIF
    xor edx, edx
  ELSEIF ??cd_Chk EQ 2
    ??cd_SaveX eax, AuxReg
    ??cd_SQuot32 imm32, AuxReg, 1                       ;;EDX = q
    mov eax, edx
    imul edx, edx, imm32                                ;;q*d
    neg edx
    add edx, ??cd_XOp                                   ;;x - q*d
    ??cd_DropX AuxReg
  ENDIF
endm

icmod macro imm32:req, AuxReg
  icDivMod imm32, AuxReg
endm


;===============================================================;
; unsigned 64-bit                                               ;
;                                                               ;
; d = 2^n                : q = x SHR n                          ;
; d = t*2^n, n > 0       : q = mulhi(x SHR n, M) SHR (l_t-1)    ;
;                          M = floor(2^(63+l_t)/t)+1            ;
; d odd, short form      : q = mulhi(x, M) SHR (l-1)            ;
;                          M = floor(2^(63+l)/d)+1, if          ;
;                          d - (2^(63+l) MOD d) <= 2^(l-1)      ;
; d odd, otherwise       : t = mulhi(x, m)                      ;
;                          q = (t + ((x-t) SHR 1)) SHR (l-1)    ;
;                          m = floor(2^64*(2^l-d)/d)+1          ;
; l = ceil(log2(d)). Exact for all 64-bit dividends.            ;
;===============================================================;

;Plan for an unsigned 64-bit divisor (2 .. 0FFFFFFFFh).
;Out: cd_uk (0 = power of 2, 1 = pre-shift, 2 = short, 3 = add), cd_un, cd_um, cd_us
??cd_UPlan64 macro imm32:req
  IF ((imm32) AND ((imm32) - 1)) EQ 0
    cd_uk = 0
    cd_us = @BSR_DWORD(imm32)
  ELSE
    cd_un = @BSF_DWORD(imm32)
    IF cd_un NE 0
      cd_ut = (imm32) SHR cd_un
      cd_l = @BSR_DWORD(%cd_ut) + 1
      ??cd_Div2p64 %(1 SHL (cd_l - 1)), %cd_ut
      cd_uk = 1
      cd_um = cd_q + 1
      cd_us = cd_l - 1
    ELSE
      cd_l = @BSR_DWORD(imm32) + 1
      ??cd_Div2p64 %(1 SHL (cd_l - 1)), imm32
      IF ((imm32) - cd_r) LE (1 SHL (cd_l - 1))
        cd_uk = 2
        cd_um = cd_q + 1
      ELSE
        ??cd_Div2p64 %((1 SHL cd_l) - (imm32)), imm32
        cd_uk = 3
        cd_um = cd_q + 1
      ENDIF
      cd_us = cd_l - 1
    ENDIF
  ENDIF
endm

;---------------------------------------------------------------;
; internal: RDX = RAX / imm32 (unsigned), imm32 >= 2.           ;
; Shared = 1: the dividend was already saved by ??cd_SaveX.     ;
; USES: RAX, RDX, AuxReg or 1 stack slot (add form only)        ;
;---------------------------------------------------------------;
??cd_Quot64 macro imm32:req, AuxReg, Shared:=<0>
  ??cd_UPlan64 imm32
  IF cd_uk EQ 0
    IF cd_us NE 0
      shr rax, cd_us
    ENDIF
    mov rdx, rax
  ELSEIF cd_uk EQ 3
    IF Shared EQ 0
      ??cd_SaveX rax, AuxReg
    ENDIF
    mov rdx, cd_um
    mul rdx                                             ;;RDX = t
    mov rax, ??cd_XOp
    sub rax, rdx
    shr rax, 1
    add rax, rdx
    IF Shared EQ 0
      ??cd_DropX AuxReg
    ENDIF
    IF cd_us NE 0
      shr rax, cd_us
    ENDIF
    mov rdx, rax
  ELSE
    IF cd_uk EQ 1
      shr rax, cd_un
    ENDIF
    mov rdx, cd_um
    mul rdx
    IF cd_us NE 0
      shr rdx, cd_us
    ENDIF
  ENDIF
endm

;---------------------------------------------------------------;
; In:   imm32   = divisor (1 .. 0FFFFFFFFh)                     ;
;       RAX     = dividend                                      ;
;       AuxReg  = optional 64-bit scratch register              ;
; Out:  RDX     = quotient                                      ;
; USES: RAX,RDX,AuxReg or 1 stack slot (only some divisors)     ;
;---------------------------------------------------------------;
cdiv64 macro imm32:req, AuxReg
  IF ??cd_Check64()
    ??cd_CheckAux AuxReg
    ??cd_Chk = ??cd_CheckDivisor(imm32)
    IF ??cd_Chk EQ 1
      mov rdx, rax
    ELSEIF ??cd_Chk EQ 2
      ??cd_Quot64 imm32, AuxReg
    ENDIF
  ENDIF
endm

;---------------------------------------------------------------;
; Out:  RAX     = quotient                                      ;
;       RDX     = remainder                                     ;
; USES: RAX,RDX,AuxReg or 1-2 stack slots                       ;
;---------------------------------------------------------------;
cDivMod64 macro imm32:req, AuxReg
  IF ??cd_Check64()
    ??cd_CheckAux AuxReg
    ??cd_Chk = ??cd_CheckDivisor(imm32)
    IF ??cd_Chk EQ 1
      xor edx, edx
    ELSEIF ??cd_Chk EQ 2
      IF ((imm32) AND ((imm32) - 1)) EQ 0               ;;Power of 2
        mov rdx, rax
        IF @BSR_DWORD(imm32) NE 0
          shr rax, @BSR_DWORD(imm32)
        ENDIF
        and edx, (imm32) - 1                            ;;Zero extends, imm32 <= 2^31 here
      ELSE
        ??cd_SaveX rax, AuxReg
        ??cd_Quot64 imm32, AuxReg, 1                    ;;RDX = q
        mov rax, rdx
        IF (imm32) LT 80000000h
          imul rdx, rdx, -(imm32)                       ;;-q*d
          add rdx, ??cd_XOp                             ;;x - q*d
        ELSE                                            ;;q*d = q*2^32 - q*(2^32-d)
          imul rdx, rdx, 100000000h - (imm32)           ;;q*(2^32-d)
          add rdx, ??cd_XOp
          push rax
          shl rax, 32
          sub rdx, rax                                  ;;x - q*d
          pop rax
        ENDIF
        ??cd_DropX AuxReg
      ENDIF
    ENDIF
  ENDIF
endm

cmod64 macro imm32:req, AuxReg
  cDivMod64 imm32, AuxReg
endm


;===============================================================;
; signed 64-bit                                                 ;
;===============================================================;

;---------------------------------------------------------------;
; internal: RDX = RAX / imm32 (signed), |imm32| >= 2.           ;
;---------------------------------------------------------------;
??cd_SQuot64 macro imm32:req, AuxReg, Shared:=<0>
  ??cd_SPlan imm32, 64
  IF cd_sk EQ 0                                         ;;Power of 2
    cqo
    shr rdx, 64 - cd_ss                                 ;;Bias = 2^k-1 for negative x
    add rax, rdx
    sar rax, cd_ss
    mov rdx, rax
  ELSE
    IF (cd_sk EQ 2) AND (Shared EQ 0)
      ??cd_SaveX rax, AuxReg
    ENDIF
    mov rdx, cd_sm
    imul rdx
    IF cd_sk EQ 2
      add rdx, ??cd_XOp
      IF Shared EQ 0
        ??cd_DropX AuxReg
      ENDIF
    ENDIF
    IF cd_ss NE 0
      sar rdx, cd_ss
    ENDIF
    mov rax, rdx
    shr rax, 63
    add rdx, rax
  ENDIF
  IF (imm32) LT 0
    neg rdx
  ENDIF
endm

;---------------------------------------------------------------;
; In:   imm32   = divisor (-80000000h .. 7FFFFFFFh)             ;
;       RAX     = dividend (signed)                             ;
;       AuxReg  = optional 64-bit scratch register              ;
; Out:  RDX     = quotient                                      ;
;---------------------------------------------------------------;
icdiv64 macro imm32:req, AuxReg
  IF ??cd_Check64()
    ??cd_CheckAux AuxReg
    ??cd_Chk = ??cd_CheckSDivisor(imm32)
    IF ??cd_Chk EQ 1
      mov rdx, rax
      IF (imm32) LT 0
        neg rdx
      ENDIF
    ELSEIF ??cd_Chk EQ 2
      ??cd_SQuot64 imm32, AuxReg
    ENDIF
  ENDIF
endm

;---------------------------------------------------------------;
; Out:  RAX     = quotient                                      ;
;       RDX     = remainder (sign of the dividend)              ;
;---------------------------------------------------------------;
icDivMod64 macro imm32:req, AuxReg
  IF ??cd_Check64()
    ??cd_CheckAux AuxReg
    ??cd_Chk = ??cd_CheckSDivisor(imm32)
    IF ??cd_Chk EQ 1
      IF (imm32) LT 0
        neg rax
      ENDIF
      xor edx, edx
    ELSEIF ??cd_Chk EQ 2
      ??cd_SaveX rax, AuxReg
      ??cd_SQuot64 imm32, AuxReg, 1                     ;;RDX = q
      mov rax, rdx
      imul rdx, rdx, imm32                              ;;q*d
      neg rdx
      add rdx, ??cd_XOp                                 ;;x - q*d
      ??cd_DropX AuxReg
    ENDIF
  ENDIF
endm

icmod64 macro imm32:req, AuxReg
  icDivMod64 imm32, AuxReg
endm

;-------------------------------------------------------------;
; determinate the multiplier, shift-count and type of         ;
; algorithm needed for replacing an division (unsigned,32bit) ;
; by multiplication with an constant value                    ;
;                                                             ;
; In:   num      = unsigned 32bit number                      ;
; Out:  mc32_a   = type of algo.: 0,1,2 or 3                  ;
;       mc32_m   = multiplier                                 ;
;       mc32_s   = number of bits to shift after mul.         ;
;                                                             ;
;                                              by qWord, 2009 ;
;-------------------------------------------------------------;
make_c32 macro num

  ;Out:
  mc32_error  = 0
  mc32_err_txt TEXTEQU <>
  mc32_a    = 0
  mc32_s    = 0
  mc32_m    = 0

  IF (num EQ 0) OR (num EQ 1)
    mc32_error = 1
    mc32_err_txt TEXTEQU <senseless or invalid divider>
    EXITM
  ENDIF

  IF num GE 080000000h
    mc32_a = 2
    mc32_m = num
    EXITM
  ENDIF

  mc32_log2   = @BSR_DWORD(num)
  mc32_n      = @BSF_DWORD(num)
  mc32_lg2_t  = mc32_log2 - mc32_n

  IF mc32_lg2_t EQ 0
    mc32_a = 3
    mc32_s = mc32_log2
    mc32_m = 0
    EXITM
  ENDIF

  mc32_t    = _SHR(&num,%mc32_n)
  mc32_pwrL = 1 SHL mc32_lg2_t
  mc32_L    = mc32_lg2_t + 1
  mc32_pwrH = mc32_pwrL*2
  mc32_j    = 0ffffffffh MOD mc32_t

  div_u64 0,%mc32_pwrH,%((-1)-mc32_j),0
  mc32_k = du64_quotient_lo

  div_u64 %mc32_k,%(mc32_pwrH-mc32_t),%mc32_t,0
  mc32_m_high  = _SHR(%du64_quotient_lo,1) OR 080000000h

  div_u64 0,%mc32_pwrH-mc32_t,%mc32_t,0
  mc32_m_low  = _SHR(%du64_quotient_lo,1) OR 080000000h

  IF mc32_m_high NE mc32_m_low
    mc32_a     = 0
    mc32_L     = mc32_L - 1
    mc32_tmp   = @BSR_DWORD(%(mc32_m_high XOR mc32_m_low))
    mc32_m     = _SHR(mc32_m_high,%mc32_tmp)
    mc32_L     = mc32_L - mc32_tmp
  ELSE
    mc32_a     = 1
    mc32_L     = mc32_L - 1

    div_u64 0,%mc32_pwrL,%mc32_t,0
    mc32_m_low = du64_quotient_lo
    mc32_r     = du64_remainder_lo

    IF  (mc32_r AND 0ffffffffh) GT (_SHR(%mc32_t,1))
      mc32_m_low = mc32_m_low + 1
    ENDIF
    mc32_m = mc32_m_low
  ENDIF

  mc32_s = mc32_n + mc32_L

  EXITM

endm

@BSR_DWORD macro number:req
  bsrd_txt   TEXTEQU <>
  bsrd_num  = number
  pushcontext radix
    .radix 2
    bsrd_txt TEXTEQU %(bsrd_num)
  popcontext radix
  IF number NE 0
    EXITM @CatStr(%(@SizeStr(%bsrd_txt)-1))
  ELSE
    EXITM <0>
  ENDIF
endm

@BSF_DWORD macro number:req

  bsfd_value  = number
  bsfd_index  = 0
  bsfd_txt  TEXTEQU <>
  bsfd_pos    = 0
  bsfd_size   = 0

  IF number EQ 0
    EXITM <0>
  ENDIF

  pushcontext radix
    .radix 2
    bsfd_txt TEXTEQU %(bsfd_value)
  popcontext radix

  bsfd_size SIZESTR bsfd_txt
  bsfd_pos   = bsfd_size

  REPEAT bsfd_size
    IFIDN <1>,@SubStr(%bsfd_txt,%bsfd_pos,1)
      EXITM
    ENDIF
    bsfd_pos = bsfd_pos - 1
    bsfd_index = bsfd_index + 1
  ENDM
  EXITM @CatStr(%(bsfd_index))
endm

@BSR_QWORD macro loDword:req,hiDword:req
  IF (loDword EQ 0) AND (hiDword EQ 0)
    EXITM <0>
  ENDIF

  IF hiDword EQ 0
    EXITM @BSR_DWORD(loDword)
  ELSE
    EXITM @CatStr(%(@BSR_DWORD(hiDword)+32t))
  ENDIF
endm

;bugfix for masm v8,9 and 10: SHR is interpreted as SAR
_SHR macro value,nBits
  IF nBits GT 31t
    EXITM <0>
  ELSEIF nBits EQ 0
    EXITM <&value>
  ENDIF

  IF value AND 080000000h
    EXITM @CatStr(%(((value) AND 7fffffffh) SHR nBits) OR (1 SHL (31t-nBits)))
  ELSE
    EXITM @CatStr(%((value) SHR nBits))
  ENDIF
endm

IFNDEF __JWASM__
sub_u64 macro eqLoDest:req,eqHiDest:req,LoSrc:req,HiSrc:req

  IFNDEF eqLoDest
    %echo error: _macro-var expected
    EXITM
  ELSEIFNDEF eqHiDest
    %echo _macro-var expected
    EXITM
  ENDIF

  IF (eqLoDest AND 0ffffffffh) GE (LoSrc AND 0ffffffffh)
    eqLoDest = (eqLoDest - LoSrc)
    eqHiDest = (eqHiDest - HiSrc)
  ELSE
    eqLoDest = (eqLoDest - LoSrc)
    eqHiDest = (eqHiDest - HiSrc - 1)
  ENDIF
  EXITM
endm
ELSE
sub_u64 macro eqLoDest:req,eqHiDest:req,LoSrc:req,HiSrc:req

  IFNDEF eqLoDest
    %echo error: _macro-var expected
    EXITM
  ELSEIFNDEF eqHiDest
    %echo _macro-var expected
    EXITM
  ENDIF

  IF  LOW32 eqLoDest GE LOW32 LoSrc
    eqLoDest = LOW32 (eqLoDest - LoSrc)
    eqHiDest = LOW32 (eqHiDest - HiSrc)
  ELSE
    eqLoDest = LOW32 (eqLoDest - LoSrc)
    eqHiDest = LOW32 (eqHiDest - HiSrc - 1)
  ENDIF
  EXITM
endm
ENDIF

;---------------------------------------------------------------------------;
; divide two unsigned QWORD's                                               ;
; In:   HighDividend::LowDividend            = divident                     ;
;       HighDivisor::LowDivisor              = divisor                      ;
; Out:  du64_quotient_hi::du64_quotient_lo   = qoutient                     ;
;       du64_remainder_hi::du64_remainder_lo = remainder                    ;
;                                                             by qWord 2009 ;
;---------------------------------------------------------------------------;
IFNDEF __JWASM__
div_u64 macro LowDividend:req,HighDividend:req,LowDivisor:req,HighDivisor:req

  ;OUT:
  du64_remainder_lo = LowDividend
  du64_remainder_hi = HighDividend
  du64_quotient_lo  = 0
  du64_quotient_hi  = 0

  ;internal:
  du64_divisor_lo   = LowDivisor
  du64_divisor_hi   = HighDivisor
  du64_dividend_lo  = LowDividend
  du64_dividend_hi  = HighDividend

  IF (LowDivisor EQ 0) AND (HighDivisor EQ 0)
    %echo ERR: div_u64: division by zero!!
    EXITM
  ENDIF

  du64_count = @BSR_QWORD(LowDividend,HighDividend)-@BSR_QWORD(LowDivisor,HighDivisor)
  pushcontext radix
  .radix 10
  IF du64_count GT 0
    IF du64_count LE 31t
      du64_bits    = _SHR(%du64_divisor_lo,%(32t-du64_count))
      du64_divisor_lo = du64_divisor_lo SHL du64_count
      du64_divisor_hi = (du64_divisor_hi SHL du64_count) OR du64_bits
    ELSE
      du64_divisor_hi = du64_divisor_lo SHL (du64_count-32t)
      du64_divisor_lo = 0
    ENDIF
  ENDIF

  WHILE du64_count GE 0
    IF (du64_dividend_hi NE 0) OR (du64_divisor_hi NE 0)
      IF (du64_dividend_hi AND 0ffffffffh) LT (du64_divisor_hi AND 0ffffffffh)
        goto skip
      ELSEIF (du64_dividend_hi AND 0ffffffffh) EQ (du64_divisor_hi AND 0ffffffffh)
        IF (du64_dividend_lo AND 0ffffffffh) LT (du64_divisor_lo AND 0ffffffffh)
          goto skip
        ENDIF
      ENDIF
    ELSE
      IF (du64_dividend_lo AND 0ffffffffh) LT (du64_divisor_lo AND 0ffffffffh)
        goto skip
      ENDIF
    ENDIF
    sub_u64 <du64_dividend_lo>,<du64_dividend_hi>,du64_divisor_lo,du64_divisor_hi
    IF du64_count LE 31t
      du64_quotient_lo = du64_quotient_lo OR (1 SHL du64_count)
    ELSE
      du64_quotient_hi = du64_quotient_hi OR (1 SHL (du64_count-32t))
    ENDIF
    :skip
    du64_divisor_lo = _SHR(%du64_divisor_lo,1) OR (((du64_divisor_hi AND 1) NE 0) AND 080000000h)
    du64_divisor_hi = _SHR(%du64_divisor_hi,1)
    du64_count = du64_count - 1
  ENDM
  popcontext radix
  du64_remainder_lo  = du64_dividend_lo
  du64_remainder_hi  = du64_dividend_hi
  EXITM
endm
ELSE
div_u64 macro LowDividend:req,HighDividend:req,LowDivisor:req,HighDivisor:req

  ;OUT:
  du64_remainder_lo = LOW32 LowDividend
  du64_remainder_hi = LOW32 HighDividend
  du64_quotient_lo  = 0
  du64_quotient_hi  = 0

  ;internal:
  du64_divisor_lo   = LOW32 LowDivisor
  du64_divisor_hi   = LOW32 HighDivisor
  du64_dividend_lo  = LOW32 LowDividend
  du64_dividend_hi  = LOW32 HighDividend

  IF (LowDivisor EQ 0) AND (HighDivisor EQ 0)
    %echo ERR: div_u64: division by zero!!
    EXITM
  ENDIF

  du64_count = @BSR_QWORD(LOW32 LowDividend,LOW32 HighDividend)-@BSR_QWORD(LOW32 LowDivisor,LOW32 HighDivisor)
  pushcontext radix
  .radix 10
  IF du64_count GT 0
    IF du64_count LE 31t
      du64_bits       = _SHR(%LOW32 du64_divisor_lo,%(32t-du64_count))
      du64_divisor_lo = LOW32 (LOW32 du64_divisor_lo SHL du64_count)
      du64_divisor_hi = LOW32 ((LOW32 du64_divisor_hi SHL du64_count) OR LOW32 du64_bits)
    ELSE
      du64_divisor_hi = LOW32 (LOW32 du64_divisor_lo SHL (du64_count-32t))
      du64_divisor_lo = 0
    ENDIF
  ENDIF

  WHILE du64_count GE 0
    IF (du64_dividend_hi NE 0) OR (du64_divisor_hi NE 0)
      IF LOW32 du64_dividend_hi LT LOW32 du64_divisor_hi
        goto skip
      ELSEIF  LOW32 du64_dividend_hi EQ LOW32 du64_divisor_hi
        IF LOW32 du64_dividend_lo LT LOW32 du64_divisor_lo
          goto skip
        ENDIF
      ENDIF
    ELSE
      IF LOW32 du64_dividend_lo LT LOW32 du64_divisor_lo
        goto skip
      ENDIF
    ENDIF
    sub_u64 <du64_dividend_lo>,<du64_dividend_hi>,%LOW32 du64_divisor_lo,%LOW32 du64_divisor_hi
    IF du64_count LE 31t
      du64_quotient_lo = LOW32 (LOW32 du64_quotient_lo OR (1 SHL du64_count))
    ELSE
      du64_quotient_hi = LOW32 (LOW32 du64_quotient_hi OR (1 SHL (du64_count-32t)))
    ENDIF
    :skip
    du64_divisor_lo = LOW32 _SHR(%LOW32 du64_divisor_lo,1) OR ((((LOW32 du64_divisor_hi) AND 1) NE 0) AND 080000000h)
    du64_divisor_hi = LOW32 _SHR(%LOW32 du64_divisor_hi,1)
    du64_count = du64_count - 1
  ENDM
  popcontext radix
  du64_remainder_lo = LOW32 du64_dividend_lo
  du64_remainder_hi = LOW32 du64_dividend_hi
  EXITM
endm
ENDIF
