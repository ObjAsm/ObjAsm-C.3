; ==================================================================================================
; Title:      Test_GuidCom.inc
; Author:     G. Friedrich
; Purpose:    ObjMem library unit tests - GUID and COM.
; Version:    See ObjMemTest.asm
; ==================================================================================================


;Minimal hand-written COM object (IUnknown only) used to test ComPtrAssign deterministically.
GC_FAKE_OBJ struct
  pVtbl     POINTER   ?                                 ;-> IUnknown vtable
  dRefs     DWORD     ?                                 ;Reference counter
GC_FAKE_OBJ ends

.const
;Known GUID {12345678-9ABC-DEF0-1122-334455667788}
align 8
GC_Guid1  DWORD 12345678h
          WORD  9ABCh, 0DEF0h
          BYTE  11h, 22h, 33h, 44h, 55h, 66h, 77h, 88h
;Null GUID
GC_Guid0  BYTE  16 dup (0)

align 8
GC_FakeVtbl POINTER offset GC_FakeQueryInterface, offset GC_FakeAddRef, offset GC_FakeRelease

.data
align 8
GC_FakeObj1 GC_FAKE_OBJ <offset GC_FakeVtbl, 1>
GC_FakeObj2 GC_FAKE_OBJ <offset GC_FakeVtbl, 1>

.code
GC_FakeQueryInterface proc pThis:POINTER, pIID:POINTER, ppv:POINTER
  mov xcx, ppv
  .if xcx != NULL
    mov POINTER ptr [xcx], NULL
  .endif
  mov eax, E_NOINTERFACE
  ret
GC_FakeQueryInterface endp

GC_FakeAddRef proc pThis:POINTER
  mov xcx, pThis
  inc [xcx].GC_FAKE_OBJ.dRefs
  mov eax, [xcx].GC_FAKE_OBJ.dRefs
  ret
GC_FakeAddRef endp

GC_FakeRelease proc pThis:POINTER
  mov xcx, pThis
  dec [xcx].GC_FAKE_OBJ.dRefs
  mov eax, [xcx].GC_FAKE_OBJ.dRefs
  ret
GC_FakeRelease endp

TestGuidComFunctions proc TEST_PROC_USES
  local BufA[BUF_CHARS]:BYTE                            ;ANSI scratch buffer #1
  local BufA2[BUF_CHARS]:BYTE                           ;ANSI scratch buffer #2
  local BufW[BUF_CHARS]:WORD                            ;WIDE scratch buffer #1
  local BufW2[BUF_CHARS]:WORD                           ;WIDE scratch buffer #2
  local pTemp:POINTER                                   ;Holds dynamically allocated results
  local GuidTmp[16]:BYTE                                ;Modifiable GUID copy

  DbgText "Test group: GUID and COM"
  DbgLine

; ==================================================================================================
; GUID2StrA / GUID2StrW  (GUID -> "XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX", no braces, uppercase)
; ==================================================================================================
  ;Known answer
  invoke MemFillB, addr BufA, BUF_CHARS, "#"
  CheckProc <invoke GUID2StrA, addr BufA, offset GC_Guid1>, <GUID2StrA>
  invoke StrCompA, addr BufA, $OfsCStrA("12345678-9ABC-DEF0-1122-334455667788")
  TestAssert <eax == 0>, <GUID2StrA test 1>
  invoke StrLengthA, addr BufA
  TestAssert <eax == 36>, <GUID2StrA test 2>
  ;Null GUID
  CheckProc <invoke GUID2StrA, addr BufA, offset GC_Guid0>, <GUID2StrA>
  invoke StrCompA, addr BufA, $OfsCStrA("00000000-0000-0000-0000-000000000000")
  TestAssert <eax == 0>, <GUID2StrA test 3>

  invoke MemFillB, addr BufW, 2*BUF_CHARS, "#"
  CheckProc <invoke GUID2StrW, addr BufW, offset GC_Guid1>, <GUID2StrW>
  invoke StrCompW, addr BufW, $OfsCStrW("12345678-9ABC-DEF0-1122-334455667788")
  TestAssert <eax == 0>, <GUID2StrW test 1>
  invoke StrLengthW, addr BufW
  TestAssert <eax == 36>, <GUID2StrW test 2>
  CheckProc <invoke GUID2StrW, addr BufW, offset GC_Guid0>, <GUID2StrW>
  invoke StrCompW, addr BufW, $OfsCStrW("00000000-0000-0000-0000-000000000000")
  TestAssert <eax == 0>, <GUID2StrW test 3>

  DbgLine

; ==================================================================================================
; GUID2BStr  (GUID -> BSTR, byte length prefix = 72)
; ==================================================================================================
  invoke MemFillB, addr BufW, 2*BUF_CHARS, "#"
  lea xax, BufW
  add xax, 4                                            ;BSTR chars start after the DWORD prefix
  mov pTemp, xax
  CheckProc <invoke GUID2BStr, pTemp, offset GC_Guid1>, <GUID2BStr>
  invoke StrCompW, pTemp, $OfsCStrW("12345678-9ABC-DEF0-1122-334455667788")
  TestAssert <eax == 0>, <GUID2BStr test 1>
  mov eax, DWORD ptr [BufW]
  TestAssert <eax == 72>, <GUID2BStr test 2>
  invoke SysStringLen, pTemp
  TestAssert <eax == 36>, <GUID2BStr test 3>

  DbgLine

; ==================================================================================================
; IsGUIDEqual  (TRUE if both GUIDs are identical)
; ==================================================================================================
  invoke MemClone, addr GuidTmp, offset GC_Guid1, 16
  CheckProc <invoke IsGUIDEqual, addr GuidTmp, offset GC_Guid1>, <IsGUIDEqual>
  TestAssert <xax == TRUE>, <IsGUIDEqual test 1>
  CheckProc <invoke IsGUIDEqual, offset GC_Guid1, offset GC_Guid0>, <IsGUIDEqual>
  TestAssert <xax == FALSE>, <IsGUIDEqual test 2>
  ;Differ in Data1
  xor BYTE ptr [GuidTmp + 0], 1
  CheckProc <invoke IsGUIDEqual, addr GuidTmp, offset GC_Guid1>, <IsGUIDEqual>
  TestAssert <xax == FALSE>, <IsGUIDEqual test 3>
  xor BYTE ptr [GuidTmp + 0], 1
  ;Differ in Data2
  xor BYTE ptr [GuidTmp + 5], 80h
  CheckProc <invoke IsGUIDEqual, addr GuidTmp, offset GC_Guid1>, <IsGUIDEqual>
  TestAssert <xax == FALSE>, <IsGUIDEqual test 4>
  xor BYTE ptr [GuidTmp + 5], 80h
  ;Differ in Data3
  xor BYTE ptr [GuidTmp + 6], 1
  CheckProc <invoke IsGUIDEqual, addr GuidTmp, offset GC_Guid1>, <IsGUIDEqual>
  TestAssert <xax == FALSE>, <IsGUIDEqual test 5>
  xor BYTE ptr [GuidTmp + 6], 1
  ;Differ in Data4 (first and last byte)
  xor BYTE ptr [GuidTmp + 8], 1
  CheckProc <invoke IsGUIDEqual, addr GuidTmp, offset GC_Guid1>, <IsGUIDEqual>
  TestAssert <xax == FALSE>, <IsGUIDEqual test 6>
  xor BYTE ptr [GuidTmp + 8], 1
  xor BYTE ptr [GuidTmp + 15], 80h
  CheckProc <invoke IsGUIDEqual, addr GuidTmp, offset GC_Guid1>, <IsGUIDEqual>
  TestAssert <xax == FALSE>, <IsGUIDEqual test 7>
  xor BYTE ptr [GuidTmp + 15], 80h
  ;Restored copy is equal again
  CheckProc <invoke IsGUIDEqual, addr GuidTmp, offset GC_Guid1>, <IsGUIDEqual>
  TestAssert <xax == TRUE>, <IsGUIDEqual test 8>

  DbgLine

; ==================================================================================================
; ComPtrAssign  (AddRef new interface, Release old one, store new pointer)
; ==================================================================================================
  mov GC_FakeObj1.dRefs, 1
  mov GC_FakeObj2.dRefs, 1
  mov pTemp, NULL
  ;NULL -> Obj1
  CheckProc <invoke ComPtrAssign, addr pTemp, offset GC_FakeObj1>, <ComPtrAssign>
  lea xax, GC_FakeObj1
  TestAssert <xax == pTemp>, <ComPtrAssign test 1>
  TestAssert <GC_FakeObj1.dRefs == 2>, <ComPtrAssign test 2>
  ;Obj1 -> Obj2
  CheckProc <invoke ComPtrAssign, addr pTemp, offset GC_FakeObj2>, <ComPtrAssign>
  lea xax, GC_FakeObj2
  TestAssert <xax == pTemp>, <ComPtrAssign test 3>
  TestAssert <GC_FakeObj1.dRefs == 1>, <ComPtrAssign test 4>
  TestAssert <GC_FakeObj2.dRefs == 2>, <ComPtrAssign test 5>
  ;Self assignment keeps the count
  CheckProc <invoke ComPtrAssign, addr pTemp, offset GC_FakeObj2>, <ComPtrAssign>
  lea xax, GC_FakeObj2
  TestAssert <xax == pTemp>, <ComPtrAssign test 6>
  TestAssert <GC_FakeObj2.dRefs == 2>, <ComPtrAssign test 7>
  ;Obj2 -> NULL
  CheckProc <invoke ComPtrAssign, addr pTemp, NULL>, <ComPtrAssign>
  TestAssert <pTemp == NULL>, <ComPtrAssign test 8>
  TestAssert <GC_FakeObj2.dRefs == 1>, <ComPtrAssign test 9>
  ;NULL -> NULL
  CheckProc <invoke ComPtrAssign, addr pTemp, NULL>, <ComPtrAssign>
  TestAssert <pTemp == NULL>, <ComPtrAssign test 10>

  DbgLine

; ==================================================================================================
; ComGetErrStrA / ComGetErrStrW  (HRESULT -> description string)
; ==================================================================================================
  CheckProc <invoke ComGetErrStrA, E_FAIL>, <ComGetErrStrA>
  invoke StrCompA, xax, $OfsCStrA("Unspecified error")
  TestAssert <eax == 0>, <ComGetErrStrA test 1>
  CheckProc <invoke ComGetErrStrA, E_NOINTERFACE>, <ComGetErrStrA>
  invoke StrCompA, xax, $OfsCStrA("No such interface supported")
  TestAssert <eax == 0>, <ComGetErrStrA test 2>
  CheckProc <invoke ComGetErrStrA, S_OK>, <ComGetErrStrA>
  invoke StrCompA, xax, $OfsCStrA("Success")
  TestAssert <eax == 0>, <ComGetErrStrA test 3>
  CheckProc <invoke ComGetErrStrA, S_FALSE>, <ComGetErrStrA>
  invoke StrCompA, xax, $OfsCStrA("Success")
  TestAssert <eax == 0>, <ComGetErrStrA test 4>
  CheckProc <invoke ComGetErrStrA, 8FFFFFFFh>, <ComGetErrStrA>
  invoke StrCompA, xax, $OfsCStrA("Unknown error")
  TestAssert <eax == 0>, <ComGetErrStrA test 5>
  ;Last table entry
  CheckProc <invoke ComGetErrStrA, 0C03A0028h>, <ComGetErrStrA>
  invoke StrCompA, xax, $OfsCStrA("There is not enough space in the virtual disk file for the provided metadata item.")
  TestAssert <eax == 0>, <ComGetErrStrA test 6>
  ;First table entry
  CheckProc <invoke ComGetErrStrA, 80000001h>, <ComGetErrStrA>
  invoke StrCompA, xax, $OfsCStrA("Not implemented")
  TestAssert <eax == 0>, <ComGetErrStrA test 7>

  CheckProc <invoke ComGetErrStrW, E_FAIL>, <ComGetErrStrW>
  invoke StrCompW, xax, $OfsCStrW("Unspecified error")
  TestAssert <eax == 0>, <ComGetErrStrW test 1>
  CheckProc <invoke ComGetErrStrW, E_NOINTERFACE>, <ComGetErrStrW>
  invoke StrCompW, xax, $OfsCStrW("No such interface supported")
  TestAssert <eax == 0>, <ComGetErrStrW test 2>
  CheckProc <invoke ComGetErrStrW, S_OK>, <ComGetErrStrW>
  invoke StrCompW, xax, $OfsCStrW("Success")
  TestAssert <eax == 0>, <ComGetErrStrW test 3>
  CheckProc <invoke ComGetErrStrW, 8FFFFFFFh>, <ComGetErrStrW>
  invoke StrCompW, xax, $OfsCStrW("Unknown error")
  TestAssert <eax == 0>, <ComGetErrStrW test 4>
  CheckProc <invoke ComGetErrStrW, 80000001h>, <ComGetErrStrW>
  invoke StrCompW, xax, $OfsCStrW("Not implemented")
  TestAssert <eax == 0>, <ComGetErrStrW test 5>

  DbgLine

; ==================================================================================================
; ComEventsAdvice / ComEventsUnadvice
; ==================================================================================================
  ; skipped: needs a real connectable object (IConnectionPointContainer/IConnectionPoint);
  ;          a full fake implementation is out of scope for a safe, deterministic test.
  TestSkip "ComEventsAdvice: skipped - requires a connectable COM object"
  TestSkip "ComEventsUnadvice: skipped - requires a connectable COM object"

  DbgLine

  ret
TestGuidComFunctions endp
