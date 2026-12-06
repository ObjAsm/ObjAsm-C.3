# ==================================================================================================
# Title:      GenDX.py
# Author:     G. Friedrich
# Version:    C.1.0
# Purpose:    Translate MIDL generated Windows SDK headers (dxgi.h, d3dcommon.h, d3d11.h, ...) into
#             an ObjAsm include file that works in 32 and 64 bit.
# Usage:      python GenDX.py <Out.inc> <Config.py>
#             The config file defines HEADERS (list of header paths, in dependency order),
#             FUNCTIONS (exported functions to declare), INCLUDELIBS, TITLE and PURPOSE.
# Notes:      - Numeric #defines and enums become equates. Expressions are evaluated here, so the
#               include file only holds plain numbers. Floating point #defines become text equates.
#             - Structures are emitted with "struct 8", the default packing of the C compiler.
#               Field names that are assembler reserved words get a trailing underscore (Type_).
#             - Interfaces are taken from the C style vtable structures (xxxVtbl), so each one is
#               flat: it lists every method, including the IUnknown and ancestor methods.
#             - Pointers and handles become POINTER, float REAL4, INT/LONG SDWORD, SIZE_T XWORD,
#               UINT64 QWORD, enumerations and all other 32 bit values DWORD.
# ==================================================================================================

import re
import sys

RESERVED = {
    "type", "width", "mask", "size", "length", "offset", "name", "this", "high", "low", "ptr",
    "short", "near", "far", "page", "title", "comment", "abs", "mod", "end", "record", "addr",
    "flat", "frame", "align", "even", "org", "option", "proc", "invoke", "str", "sizeof",
    "lengthof", "highword", "lowword", "seg", "dup", "real4", "real8", "byte", "word", "dword",
    "qword", "tbyte", "sbyte", "sword", "sdword", "eq", "ne", "lt", "gt", "le", "ge", "and", "or",
    "not", "xor", "shl", "shr", "label", "struct", "union", "ends", "endm", "macro", "local",
    "public", "extern", "proto", "typedef", "include", "if", "else", "endif", "elseif", "exitm",
    "goto", "repeat", "while", "for", "forc", "irp", "irpc", "rept", "echo", "out", "in", "lock",
    "rep", "nop", "int", "call", "ret", "push", "pop", "loop", "test", "bt", "stack", "carry?",
    "zero?", "overflow?", "parity?", "sign?", "pascal", "c", "stdcall", "syscall", "fastcall",
    "vectorcall", "basic", "fortran", "uses", "assume", "nothing", "error", "catstr", "instr",
    "substr", "sizestr", "textequ", "equ", "count", "flags", "ss", "cs", "ds", "es", "fs", "gs",
    "al", "ah", "ax", "eax", "rax", "cl", "ch", "cx", "ecx", "rcx", "dl", "dh", "dx", "edx",
    "rdx", "bl", "bh", "bx", "ebx", "rbx", "si", "esi", "rsi", "di", "edi", "rdi", "sp", "esp",
    "rsp", "bp", "ebp", "rbp", "mm", "oword", "ymmword", "zmmword", "xmmword", "real10",
    "fword", "pword", "mmword", "opattr", "imagerel", "sectionrel", "lroffset", "segment",
    "group", "model", "x", "y", "z", "w", "monitor", "mwait", "pause", "wait", "enter", "leave",
    "hlt", "sub", "add", "cmp", "mov", "div", "mul", "neg", "inc", "dec", "lea", "bound", "into",
    "iret", "clc", "stc", "cli", "sti", "std", "cld", "emms", "cpuid", "rdtsc", "fence", "lfence",
    "sfence", "mfence", "prefetch", "scas", "lods", "stos", "movs", "cmps", "xlat", "aaa", "aad",
    "aam", "aas", "daa", "das", "cwd", "cdq", "cqo", "invd", "lar", "lsl", "ltr", "str", "verr",
    "verw", "arpl", "clts", "ud2", "rsm", "sahf", "lahf", "setz", "jmp", "je", "jne", "jz", "jnz",
    "fld", "fst", "fstp", "fadd", "fmul", "fdiv", "fsub", "fabs", "fsin", "fcos", "fsqrt",
    "ins", "outs", "bt", "bts", "btr", "btc", "bsf", "bsr", "rol", "ror", "rcl", "rcr", "sal",
    "sar", "adc", "sbb", "imul", "idiv", "xchg", "cmc", "nop", "wbinvd", "invlpg",
}
#x, y, z, w are not reserved, but they are often used as macro arguments; they stay unchanged
RESERVED -= {"x", "y", "z", "w", "flags", "count"}

PTR_WORDS = {
    "HWND", "HMONITOR", "HANDLE", "HDC", "HMODULE", "HINSTANCE", "LPCSTR", "LPCWSTR", "LPSTR",
    "LPWSTR", "LPVOID", "LPCVOID", "PVOID", "REFIID", "REFGUID", "REFCLSID", "LPUNKNOWN",
    "PCSTR", "PCWSTR", "PSTR", "PWSTR", "HRGN", "HBITMAP", "HICON", "HPALETTE",
}
FLOAT_WORDS = {"FLOAT", "float"}
DOUBLE_WORDS = {"DOUBLE", "double"}
SDWORD_WORDS = {"INT", "int", "LONG", "long", "INT32", "HRESULT"}
DWORD_WORDS = {"UINT", "DWORD", "ULONG", "BOOL", "UINT32", "unsigned"}
WORD_WORDS = {"WORD", "USHORT", "UINT16", "WCHAR", "SHORT", "short", "INT16"}
BYTE_WORDS = {"BYTE", "UCHAR", "UINT8", "CHAR", "char", "BOOLEAN", "INT8"}
QWORD_WORDS = {"UINT64", "ULONGLONG", "LONGLONG", "INT64", "LARGE_INTEGER", "ULARGE_INTEGER"}
XWORD_WORDS = {"SIZE_T", "UINT_PTR", "ULONG_PTR", "DWORD_PTR", "LONG_PTR", "INT_PTR"}
#Structures defined by the Windows includes of ObjAsm
EXTERNAL_STRUCTS = {"RECT": "RECT", "POINT": "POINT", "LUID": "LUID", "GUID": "GUID", "SIZE": "SIZE_"}

SMALL_STRUCTS = {"SIZE", "POINT"}             #8 byte structures, passed by value as QWORD
Enums = set()
Structs = {}          #Name -> emitted name
Consts = {}           #Name -> value
Errors = []


def strip(Text):
    Text = re.sub(r"/\*.*?\*/", " ", Text, flags=re.S)
    Text = re.sub(r"//[^\n]*", " ", Text)
    #SAL annotations, with or without arguments (one nesting level)
    Text = re.sub(r"\b_[A-Z][A-Za-z0-9_]*_\b(\s*\((?:[^()]|\([^()]*\))*\))?", " ", Text)
    Text = re.sub(r"\b(__RPC__\w+|__in\w*|__out\w*|__deref\w*)\b(\s*\([^()]*\))?", " ", Text)
    return Text


def c_expr(Expr):
    E = Expr.strip()
    E = re.sub(r"\b(0[xX][0-9a-fA-F]+|\d+)[uUlL]+\b", r"\1", E)
    E = re.sub(r"\(\s*(UINT|INT|DWORD|LONG|ULONG|UINT64|int|unsigned|HRESULT)\s*\)", "", E)
    E = E.replace("~", "~")
    return E


def eval_expr(Expr):
    E = c_expr(Expr)
    if re.search(r"\d\.\d*f?|\d+e[+-]?\d+f?|\d+\.f", E):
        return None                                   #Floating point
    Py = re.sub(r"\b([A-Za-z_]\w*)\b", lambda M: "Consts[%r]" % M.group(1), E)
    Py = re.sub(r"\b0+(\d)", r"\1", Py)
    try:
        V = eval(Py, {"Consts": Consts})
    except Exception:
        return None
    if isinstance(V, int):
        return V
    return None


def fmt_num(V):
    if V < 0:
        return "%d" % V
    if V > 9:
        H = "%X" % V
        return ("0" + H if H[0] in "ABCDEF" else H) + "h"
    return "%d" % V


def field_name(Name):
    return Name + "_" if Name.lower() in RESERVED else Name


def scalar_type(Words, IsPtr):
    if IsPtr:
        return "POINTER", False
    T = [W for W in Words if W not in ("CONST", "const", "struct", "enum", "volatile")]
    if not T:
        return None, False
    if len(T) > 1 and T[0] == "unsigned":
        T = T[1:]
        if T[0] in ("int", "long"):
            return "DWORD", False
        if T[0] == "short":
            return "WORD", False
        if T[0] == "char":
            return "BYTE", False
    W = T[0]
    if W in PTR_WORDS or (W.startswith("LP") and W.upper() == W) or W.startswith("PFN"):
        return "POINTER", False
    if W in FLOAT_WORDS: return "REAL4", False
    if W in DOUBLE_WORDS: return "REAL8", False
    if W in SDWORD_WORDS: return "SDWORD", False
    if W in DWORD_WORDS or W in Enums: return "DWORD", False
    if W in WORD_WORDS: return "WORD", False
    if W in BYTE_WORDS: return "BYTE", False
    if W in QWORD_WORDS: return "QWORD", False
    if W in XWORD_WORDS: return "XWORD", False
    if W in ALIASES: return ALIASES[W], False
    if W in Structs: return Structs[W], True
    if W in EXTERNAL_STRUCTS: return EXTERNAL_STRUCTS[W], True
    return None, False


# --------------------------------------------------------------------------------------------------
# Constants

def do_defines(Text, Out):
    for M in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*)[ \t]+([^\n]+)$", Text, flags=re.M):
        Name, Val = M.group(1), M.group(2).strip()
        if Name.startswith("_") or Name.endswith("_H") or "(" in Name:
            continue
        if Name in Consts:
            continue
        V = eval_expr(Val)
        if V is not None:
            Consts[Name] = V
            Out.append("%-48s equ %s" % (Name, fmt_num(V)))
            continue
        F = re.fullmatch(r"\(?\s*(-?\d*\.\d*(?:[eE][+-]?\d+)?|-?\d+[eE][+-]?\d+)f?\s*\)?", Val)
        if F:
            Num = F.group(1)
            if Num.startswith("."): Num = "0" + Num
            if Num.endswith("."): Num += "0"
            if "." not in Num: Num = Num.replace("e", ".0e").replace("E", ".0E")
            Out.append("%-48s textequ <%s>" % (Name, Num))


def do_typedefs(Text):
    for M in re.finditer(r"\btypedef\s+(?:enum\s+|struct\s+)?(\w+)\s+(\w+)\s*;", Text):
        Base, Name = M.groups()
        T, IsStruct = scalar_type([Base], False)
        if IsStruct:
            Structs[Name] = T
        elif T == "DWORD" or Base in Enums:
            Enums.add(Name)
        elif T is not None and T != "POINTER":
            ALIASES[Name] = T


ALIASES = {}


def do_enums(Text, Out):
    for M in re.finditer(r"typedef\s+enum\s+(\w+)?\s*\{(.*?)\}\s*(\w+)\s*;", Text, flags=re.S):
        Name = M.group(3)
        Enums.add(Name)
        if M.group(1): Enums.add(M.group(1))
        Out.append("")
        Out.append(";%s" % Name)
        Next = 0
        for Item in M.group(2).split(","):
            Item = Item.strip()
            if not Item:
                continue
            if "=" in Item:
                N, E = [P.strip() for P in Item.split("=", 1)]
                V = eval_expr(E)
                if V is None:
                    Errors.append("enum %s: cannot evaluate %s = %s" % (Name, N, E))
                    continue
            else:
                N, V = Item, Next
            if V >= 1 << 31 and V < 1 << 32:
                pass
            Consts[N] = V
            Next = V + 1
            Out.append("%-48s equ %s" % (N, fmt_num(V & 0xFFFFFFFF if V >= 0 else V)))


# --------------------------------------------------------------------------------------------------
# Structures

def split_fields(Body):
    #Split a struct body into top level declarations; nested union/struct blocks stay together
    Items, Depth, Cur = [], 0, ""
    for Ch in Body:
        Cur += Ch
        if Ch == "{":
            Depth += 1
        elif Ch == "}":
            Depth -= 1
        elif Ch == ";" and Depth == 0:
            Items.append(Cur.strip())
            Cur = ""
    if Cur.strip():
        Errors.append("struct body rest: %r" % Cur.strip())
    return Items


def emit_fields(Body, Indent, Owner, Lines):
    Bits = 32                                         #Bits used in the current bit field unit
    Unit = 0
    for Item in split_fields(Body):
        Item = " ".join(Item.rstrip(";").split())
        BF = re.match(r"^[\w\s]+?\s(\w+)\s*:\s*(\d+)$", Item)
        if BF:
            N = int(BF.group(2))
            if Bits + N > 32:                         #Start a new 32 bit unit
                Lines.append("%s%-28s %-12s ?" % (Indent, "BitField%d" % Unit, "DWORD"))
                Unit += 1
                Bits = 0
            Bits += N
            continue
        Bits = 32
        Nested = re.match(r"^(union|struct)\s*(?:\w+\s*)?\{(.*)\}\s*(\w*)$", Item, flags=re.S)
        if Nested and ":" in Nested.group(2):
            Lines.append("%s%-28s %-12s ?" % (Indent, field_name(Nested.group(3)), "DWORD"))
            continue
        if Nested:
            Kind, Inner, Name = Nested.groups()
            Lines.append("%s%s %s" % (Indent, field_name(Name) if Name else "", Kind) if Name
                         else "%s%s" % (Indent, Kind))
            emit_fields(Inner, Indent + "  ", Owner, Lines)
            Lines.append("%s%s" % (Indent, "ends"))
            continue
        D = re.match(r"^(.*?)([\*\s]+)(\w+)((?:\s*\[[^\]]+\])*)$", Item)
        if not D:
            Errors.append("%s: cannot parse field %r" % (Owner, Item))
            continue
        TypeText, Stars, Name, Dims = D.groups()
        Words = TypeText.split()
        T, IsStruct = scalar_type(Words, "*" in Stars)
        if T is None:
            Errors.append("%s: unknown field type %r" % (Owner, Item))
            T = "DWORD"
        Count = 1
        for Dim in re.findall(r"\[([^\]]+)\]", Dims):
            V = eval_expr(Dim)
            if V is None:
                Errors.append("%s: cannot evaluate dimension %s" % (Owner, Dim))
                V = 1
            Count *= V
        Init = "<>" if IsStruct else "?"
        Val = "%d dup (%s)" % (Count, Init) if Count > 1 else Init
        Lines.append("%s%-28s %-12s %s" % (Indent, field_name(Name), T, Val))


def do_structs(Text, Out):
    Pos = 0
    Re = re.compile(r"typedef\s+(struct|union)\s+(\w+)?\s*\{")
    while True:
        M = Re.search(Text, Pos)
        if not M:
            break
        #Find the matching brace
        Depth, I = 1, M.end()
        while Depth:
            if Text[I] == "{": Depth += 1
            elif Text[I] == "}": Depth -= 1
            I += 1
        Body = Text[M.end():I - 1]
        Tail = re.match(r"\s*([^;]*);", Text[I:])
        Pos = I + (Tail.end() if Tail else 0)
        Names = [N.strip() for N in Tail.group(1).split(",")] if Tail else []
        Name = next((N for N in Names if not N.startswith("*")), M.group(2))
        if not Name or Name.endswith("Vtbl") or "BEGIN_INTERFACE" in Body:
            continue
        Kind = M.group(1)
        Lines = ["", "%s %s 8" % (Name, Kind) if Kind == "struct" else "%s union" % Name]
        Structs[Name] = Name
        if M.group(2): Structs[M.group(2)] = Name
        emit_fields(Body, "  ", Name, Lines)
        Lines.append("%s ends" % Name)
        Out.extend(Lines)
        for N in Names:
            if N.startswith("*"):
                Out.append("%s typedef ptr %s" % (N.lstrip("* "), Name))


# --------------------------------------------------------------------------------------------------
# Interfaces and functions

def arg_type(Arg, Where):
    Arg = " ".join(Arg.split())
    if Arg in ("", "void"):
        return None
    Arg = re.sub(r"\[[^\]]*\]", "*", Arg)
    IsPtr = "*" in Arg or "&" in Arg
    Words = re.sub(r"[\*&]", " ", Arg).split()
    if len(Words) > 1:
        Words = Words[:-1]                            #Drop the argument name
    T, IsStruct = scalar_type(Words, IsPtr)
    if IsStruct and Words[0] in SMALL_STRUCTS:
        return "QWORD"
    if T is None or IsStruct:
        Errors.append("%s: by-value argument %r" % (Where, Arg))
        return "DWORD"
    return T


def do_interfaces(Text, Out, Guids):
    for M in re.finditer(r"typedef\s+struct\s+(\w+)Vtbl\s*\{\s*BEGIN_INTERFACE(.*?)END_INTERFACE", Text, flags=re.S):
        Name, Body = M.group(1), M.group(2)
        Methods = []
        for MM in re.finditer(r"([\w\s\*]+?)\(\s*STDMETHODCALLTYPE\s*\*\s*(\w+)\s*\)\s*\((.*?)\)\s*;", Body, flags=re.S):
            Ret, MtdName, Args = MM.group(1).split(), MM.group(2), MM.group(3)
            ArgList = [A for A in Args.split(",")][1:]      #Drop "This"
            if Ret and Ret[-1] not in ("void", "HRESULT", "ULONG", "UINT", "BOOL", "INT", "FLOAT", "DWORD", "LONG") \
               and Ret[-1] not in Enums and not Ret[-1].endswith("*") and "*" not in "".join(Ret):
                if Ret[-1] in Structs or Ret[-1] in EXTERNAL_STRUCTS:
                    ArgList.insert(0, "void *pRetVal")        #Hidden return value pointer
            Types = [T for T in (arg_type(A, "%s.%s" % (Name, MtdName)) for A in ArgList) if T]
            Methods.append((MtdName, Types))
        Guid = Guids.get(Name)
        Out.append("")
        Out.append("COM_INTERFACE_BEG %s,, <%s>" % (Name, Guid) if Guid else "COM_INTERFACE_BEG %s" % Name)
        Width = max([len(N) for N, T in Methods] + [10]) + 1
        for MtdName, Types in Methods:
            if Types:
                Out.append(("  COM_MTD_STD %s," % MtdName).ljust(15 + Width) + " " + ", ".join(Types))
            else:
                Out.append("  COM_MTD_STD %s" % MtdName)
        Out.append("COM_INTERFACE_END")


def find_guids(Text):
    Guids = {}
    for M in re.finditer(r'MIDL_INTERFACE\(\s*"([0-9A-Fa-f-]+)"\s*\)\s*(\w+)', Text):
        Guids[M.group(2)] = M.group(1).upper()
    for M in re.finditer(r"DEFINE_GUID\s*\(\s*IID_(\w+)\s*,\s*([^)]*)\)", Text):
        Parts = [int(P.strip().rstrip("lLuU"), 0) for P in M.group(2).split(",")]
        if len(Parts) == 11:
            Guids.setdefault(M.group(1), "%08X-%04X-%04X-%02X%02X-%s" % (
                Parts[0], Parts[1], Parts[2], Parts[3], Parts[4], "".join("%02X" % P for P in Parts[5:])))
    return Guids


def do_functions(Text, Out, Wanted):
    for Name in Wanted:
        M = re.search(r"\b(?:HRESULT|void|UINT|BOOL)\s+(?:WINAPI|STDMETHODCALLTYPE|__stdcall)\s+%s\s*\((.*?)\)\s*;" % Name,
                      Text, flags=re.S)
        if not M:
            continue
        Types = [T for T in (arg_type(A, Name) for A in M.group(1).split(",")) if T]
        Out.append("%s proto WIN_STD_CALL_CONV %s" % (Name, ", ".join(":" + T for T in Types)))
        Wanted.remove(Name) if False else None
        Done.add(Name)


Done = set()


def main():
    OutFile, CfgFile = sys.argv[1:3]
    Cfg = {}
    exec(open(CfgFile).read(), Cfg)
    Out = ["; " + "=" * 98,
           ";%-11s %s" % (" Title:", Cfg["TITLE"]),
           "; Author:     G. Friedrich",
           "; Version:    C.1.0",
           "; Purpose:    %s" % Cfg["PURPOSE"],
           "; Notes:      Version C.1.0, December 2026",
           ";               - Generated by Tools\\GenDX.py from the Windows SDK headers. Do not edit;",
           ";                 change the generator or its configuration instead.",
           ";               - COM.inc must be included first (&COMPath&COM.inc).",
           "; " + "=" * 98, "", ""]
    for Lib in Cfg.get("INCLUDELIBS", []):
        Out.append("%% includelib &LibPath&Windows\\%s" % Lib)
    Out.append("")
    Out.extend(Cfg.get("PROLOG", "").splitlines())
    for H in Cfg["HEADERS"]:
        Raw = open(H, "r", encoding="latin-1").read()
        Guids = find_guids(Raw)
        Text = strip(Raw)
        Part = []
        do_defines(Text, Part)
        do_typedefs(Text)
        do_enums(Text, Part)
        do_typedefs(Text)
        do_structs(Text, Part)
        do_interfaces(Text, Part, Guids)
        do_functions(Text, Part, Cfg.get("FUNCTIONS", []))
        Name = H.replace("\\", "/").split("/")[-1]
        Out.append("")
        Out.append("; " + "-" * 98)
        Out.append("; %s" % Name)
        Out.extend(Part)
    for F in Cfg.get("FUNCTIONS", []):
        if F not in Done:
            Errors.append("function %s not found" % F)
    with open(OutFile, "w", encoding="latin-1", newline="\r\n") as F:
        F.write("\n".join(Out) + "\n")
    for E in Errors:
        print("ERROR: " + E, file=sys.stderr)
    return 1 if Errors else 0


if __name__ == "__main__":
    sys.exit(main())
