; ==================================================================================================
; Title:      TimeToHnsecs_X.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Notes:      Version C.1.0, October 2023
;               - Initial release.
; ==================================================================================================


; --------------------------------------------------------------------------------------------------
; Procedure:  TimeToHnsecs
; Purpose:    Convert DTL_TIME information into hecto-nano-seconds.
; Arguments:  Arg1: -> hnsecs or NULL
;             Arg2: -> DTL_TIME
; Return:     rax or edx::eax = Time.

.code
align ALIGN_CODE
if TARGET_BITNESS eq 32
  TimeToHnsecs proc pHnsecs:PDTL_HNSECS, pTime:PDTL_TIME
    mov ecx, pTime
    movzx eax, [ecx].DTL_TIME.wHour
    imul eax, eax, 60
    movzx edx, [ecx].DTL_TIME.wMinute
    add eax, edx
    imul eax, eax, 60
    movzx edx, [ecx].DTL_TIME.wSecond
    add eax, edx                                        ;eax = seconds
    mov edx, 10000000                                   ;hnsecs per second
    mul edx                                             ;edx::eax = seconds in hnsecs
    push edx
    movzx edx, [ecx].DTL_TIME.wMilli
    imul edx, edx, 10000                                ;hnsecs per millisecond
    add eax, edx
    pop edx
    adc edx, 0
    mov ecx, pHnsecs
    .if ecx != NULL
      mov [ecx].DTL_HNSECS.dLow, eax
      mov [ecx].DTL_HNSECS.dHigh, edx
    .endif
    ret
  TimeToHnsecs endp
else
  TimeToHnsecs proc pHnsecs:PDTL_HNSECS, pTime:PDTL_TIME
    mov rdx, pTime
    movzx eax, [rdx].DTL_TIME.wHour
    imul eax, eax, 60
    movzx r8d, [rdx].DTL_TIME.wMinute
    add eax, r8d
    imul eax, eax, 60
    movzx r8d, [rdx].DTL_TIME.wSecond
    add eax, r8d                                        ;rax = seconds
    imul rax, rax, 10000000                             ;hnsecs per second
    movzx r8d, [rdx].DTL_TIME.wMilli
    imul r8d, r8d, 10000                                ;hnsecs per millisecond
    add rax, r8
    mov rdx, pHnsecs
    .if rdx != NULL
      mov [rdx], rax
    .endif
    ret
  TimeToHnsecs endp
endif
