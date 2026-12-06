# ==================================================================================================
# Title:      GenIfc.py
# Author:     G. Friedrich
# Version:    C.1.0
# Purpose:    Translate the COM interface declarations (DECLARE_INTERFACE_ blocks) of a C header
#             into ObjAsm COM_INTERFACE_BEG / COM_MTD_STD blocks that work in 32 and 64 bit.
# Usage:      python GenIfc.py <header.h> [Interface1 Interface2 ...] > Out.inc
#             Without interface names, all interfaces of the header are translated.
# Notes:      - Each interface is emitted flat (all methods, including the IUnknown and ancestor
#               methods, in vtable order), so ICall finds every method in the interface itself.
#             - Pointers, handles, strings and REFIID become POINTER, float becomes REAL4 (in
#               64 bit the first four arguments go in XMM registers, so the type matters), int and
#               LONG become SDWORD, SIZE_T and UINT_PTR become XWORD, everything else DWORD.
#             - Arguments passed by value that are larger than 8 bytes are reported as errors.
# ==================================================================================================

import re
import sys

PTR_TYPES = {
    "REFIID", "REFGUID", "REFCLSID", "HWND", "HMONITOR", "HANDLE", "HDC", "HMODULE", "HINSTANCE",
    "LPCSTR", "LPCWSTR", "LPSTR", "LPWSTR", "LPCTSTR", "LPTSTR", "LPVOID", "LPCVOID", "LPUNKNOWN",
    "D3DXHANDLE", "LPDATAOBJECT", "HRSRC", "HFONT", "HBITMAP", "HGLOBAL", "LPGUID", "LPCGUID",
    "LPRECT", "LPCRECT", "LPPOINT", "LPDWORD", "LPLONG", "PVOID", "LPLOGFONTA", "LPLOGFONTW",
    "LPDIENUMDEVICESCALLBACKA", "LPDIENUMDEVICESCALLBACKW", "LPDIENUMDEVICEOBJECTSCALLBACKA",
    "LPDIENUMDEVICEOBJECTSCALLBACKW", "LPDIENUMEFFECTSCALLBACKA", "LPDIENUMEFFECTSCALLBACKW",
    "LPDIENUMCREATEDEFFECTOBJECTSCALLBACK", "LPDIENUMEFFECTSINFILECALLBACK",
    "LPDICONFIGUREDEVICESCALLBACK", "LPDIENUMDEVICESBYSEMANTICSCBA", "LPDIENUMDEVICESBYSEMANTICSCBW",
    "LPDSENUMCALLBACKA", "LPDSENUMCALLBACKW", "LPWAVEFORMATEX", "LPCWAVEFORMATEX",
    "LPD3DXFILE", "LPD3DXFILEDATA", "LPD3DXFILESAVEOBJECT", "LPD3DXFILESAVEDATA",
    "LPD3DXFILEENUMOBJECT", "LPD3DXBUFFER", "LPD3DXFONT", "LPD3DXSPRITE", "LPD3DXMESH",
    "LPD3DXBASEMESH", "LPD3DXPMESH", "LPD3DXSPMESH", "LPD3DXSKININFO", "LPD3DXPATCHMESH",
    "LPD3DXEFFECT", "LPD3DXEFFECTPOOL", "LPD3DXEFFECTSTATEMANAGER", "LPD3DXBASEEFFECT",
    "LPD3DXANIMATIONCONTROLLER", "LPD3DXKEYFRAMEDANIMATIONSET", "LPD3DXANIMATIONSET",
    "LPD3DXALLOCATEHIERARCHY", "LPD3DXLOADUSERDATA", "LPD3DXSAVEUSERDATA", "LPD3DXFRAME",
    "LPD3DXMESHCONTAINER", "LPD3DXANIMATIONCALLBACKHANDLER", "LPD3DXINCLUDE",
    "LPD3DXCONSTANTTABLE", "LPD3DXTEXTURESHADER", "LPD3DXRENDERTOSURFACE", "LPD3DXRENDERTOENVMAP",
    "LPD3DXLINE", "LPD3DXEFFECTCOMPILER", "LPD3DXFRAGMENTLINKER", "LPD3DXPRMTEXTURE",
    "LPD3DXPRTBUFFER", "LPD3DXPRTCOMPBUFFER", "LPD3DXTEXTUREGUTTERHELPER", "LPD3DXPRTENGINE",
    "LPD3DXSHPRTSIMCB", "LPD3DXUVATLASCB", "LPD3DXIMTSIGNALCALLBACK", "LPD3DXSHADER_CONSTANTINFO",
    "LPCD3DXMACRO", "LPCD3DXSHADER_CONSTANTINFO", "LPD3DXSHADER_CONSTANTINFO",
    "LPDIRECT3DDEVICE9", "LPDIRECT3DTEXTURE9", "LPDIRECT3DSURFACE9", "LPDIRECT3DVERTEXBUFFER9",
    "LPDIRECT3DINDEXBUFFER9", "LPDIRECT3DBASETEXTURE9", "LPDIRECT3DCUBETEXTURE9",
    "LPDIRECT3DVOLUMETEXTURE9", "LPDIRECT3DVOLUME9", "LPDIRECT3DSTATEBLOCK9",
    "LPDIRECT3DVERTEXSHADER9", "LPDIRECT3DPIXELSHADER9", "LPDIRECT3DVERTEXDECLARATION9",
    "LPDIRECT3D9", "LPDIRECTINPUTDEVICE8A", "LPDIRECTINPUTDEVICE8W", "LPDIRECTINPUTEFFECT",
    "LPDIRECTSOUNDBUFFER", "LPDIRECTSOUND", "LPDIRECTSOUND8", "LPDIRECTSOUNDBUFFER8",
    "LPCDSBUFFERDESC", "LPDSBCAPS", "LPDSCAPS", "LPDIDEVCAPS", "LPDIDEVICEOBJECTDATA",
    "LPDIDEVICEINSTANCEA", "LPDIDEVICEINSTANCEW", "LPDIDEVICEOBJECTINSTANCEA",
    "LPDIDEVICEOBJECTINSTANCEW", "LPDIPROPHEADER", "LPCDIPROPHEADER", "LPCDIDATAFORMAT",
    "LPDIEFFECT", "LPCDIEFFECT", "LPDIEFFECTINFOA", "LPDIEFFECTINFOW", "LPDIEFFESCAPE",
    "LPDIFILEEFFECT", "LPDIACTIONFORMATA", "LPDIACTIONFORMATW", "LPDIDEVICEIMAGEINFOHEADERA",
    "LPDIDEVICEIMAGEINFOHEADERW", "LPDICONFIGUREDEVICESPARAMSA", "LPDICONFIGUREDEVICESPARAMSW",
    "LPCDSFXDesc", "LPDWORD_PTR", "LPDSEFFECTDESC", "LPCDSEFFECTDESC",
}
REAL4_TYPES = {"FLOAT", "float"}
SDWORD_TYPES = {"INT", "int", "LONG", "long"}
XWORD_TYPES = {"SIZE_T", "UINT_PTR", "ULONG_PTR", "DWORD_PTR", "LONG_PTR", "INT_PTR"}
QWORD_TYPES = {"UINT64", "ULONGLONG", "LONGLONG", "INT64", "LARGE_INTEGER"}
REAL8_TYPES = {"DOUBLE", "double"}
DWORD_TYPES = {"UINT", "DWORD", "ULONG", "BOOL", "WORD", "BYTE", "USHORT", "UCHAR", "D3DCOLOR",
               "HRESULT", "UINT32", "INT32", "UINT16", "UINT8", "CHAR", "char", "WCHAR", "short", "SHORT", "unsigned"}
#Structures passed by value that are 8 bytes or smaller (any other struct is an error)
SMALL_STRUCTS = {}


def strip_comments(Text):
    Text = re.sub(r"/\*.*?\*/", " ", Text, flags=re.S)
    Text = re.sub(r"//[^\n]*", " ", Text)
    return Text


def map_arg(Arg, Errors, Where):
    Arg = Arg.strip()
    if Arg in ("", "void"):
        return None
    Arg = re.sub(r"\b(CONST|const|IN|OUT|OPTIONAL|_In_|_Out_|_Inout_|__in|__out|struct)\b", " ", Arg)
    Arg = re.sub(r"\[[^\]]*\]", "*", Arg)          #Array argument => pointer
    if "*" in Arg or "&" in Arg:
        return "POINTER"
    Words = Arg.split()
    Type = Words[0] if len(Words) > 0 else ""
    if len(Words) == 1:                           #Unnamed argument
        Type = Words[0]
    if Type in PTR_TYPES or (Type.startswith("LP") and Type.upper() == Type) or Type.startswith("PFN") \
       or Type.startswith("LPFN"):
        return "POINTER"
    if Type in REAL4_TYPES:
        return "REAL4"
    if Type in REAL8_TYPES:
        return "REAL8"
    if Type in SDWORD_TYPES:
        return "SDWORD"
    if Type in XWORD_TYPES:
        return "XWORD"
    if Type in QWORD_TYPES:
        return "QWORD"
    if Type in DWORD_TYPES or Type.startswith("D3D") and Type.upper() == Type and \
       not Type.startswith("D3DXVECTOR") and not Type.startswith("D3DXMATRIX") and \
       not Type.startswith("D3DXCOLOR") and not Type.startswith("D3DXQUATERNION") and \
       not Type.startswith("D3DXPLANE") and not Type.startswith("D3DXFLOAT16") and \
       Type not in ("D3DMATRIX", "D3DVECTOR", "D3DCOLORVALUE", "D3DXCOLOR", "GUID") or \
       Type.startswith("DI") or Type.startswith("DS"):
        return "DWORD"                            #Enumerations and 32 bit values
    if Type in SMALL_STRUCTS:
        return SMALL_STRUCTS[Type]
    Errors.append("%s: unknown or large by-value argument type '%s'" % (Where, Arg))
    return "DWORD"


def parse_header(Text):
    Text = strip_comments(Text)
    Text = re.sub(r"#ifdef\s+D3D_DEBUG_INFO.*?#endif", " ", Text, flags=re.S)
    Result = []
    for Match in re.finditer(r"DECLARE_INTERFACE_?\(\s*(\w+)\s*(?:,\s*(\w+)\s*)?\)\s*\{(.*?)\n\s*\}\s*;",
                             Text, flags=re.S):
        Name, Base, Body = Match.group(1), Match.group(2), Match.group(3)
        Methods = []
        for M in re.finditer(r"STDMETHOD(?:_)?\s*\(\s*(?:[^,()]+?\s*,\s*)?(\w+)\s*\)\s*\((.*?)\)\s*(?:CONST|const)?\s*PURE\s*;",
                             Body, flags=re.S):
            MtdName, Args = M.group(1), " ".join(M.group(2).split())
            Args = re.sub(r"^THIS_?", "", Args).strip()
            Methods.append((MtdName, Args))
        Result.append((Name, Base, Methods))
    return Result


def find_guids(Text):
    Guids = {}
    for M in re.finditer(r"DEFINE_GUID\s*\(\s*IID_(\w+)\s*,\s*([^)]*)\)", Text):
        Parts = [int(P.strip().rstrip("lLuU"), 0) for P in M.group(2).split(",")]
        if len(Parts) == 11:
            Guids[M.group(1)] = "%08X-%04X-%04X-%02X%02X-%s" % (
                Parts[0], Parts[1], Parts[2], Parts[3], Parts[4],
                "".join("%02X" % P for P in Parts[5:]))
    return Guids


def main():
    if len(sys.argv) < 2:
        print(__doc__ or "Usage: python GenIfc.py <header.h> [Interfaces]")
        return 1
    with open(sys.argv[1], "r", encoding="latin-1") as F:
        Text = F.read()
    Wanted = set(sys.argv[2:])
    Guids = find_guids(Text)
    Errors = []
    Out = []
    for Name, Base, Methods in parse_header(Text):
        if Wanted and Name not in Wanted:
            continue
        Guid = Guids.get(Name)
        Out.append("")
        Out.append("COM_INTERFACE_BEG %s,, <%s>" % (Name, Guid) if Guid else "COM_INTERFACE_BEG %s" % Name)
        Width = max([len(N) for N, A in Methods] + [10]) + 1
        for MtdName, Args in Methods:
            Types = []
            for Arg in Args.split(",") if Args else []:
                T = map_arg(Arg, Errors, "%s.%s" % (Name, MtdName))
                if T:
                    Types.append(T)
            Line = "  COM_MTD_STD %s" % (MtdName + ("," if Types else ""))
            if Types:
                Line = Line.ljust(14 + Width) + " " + ", ".join(Types)
            Out.append(Line.rstrip())
        Out.append("COM_INTERFACE_END")
    print("\n".join(Out))
    for E in Errors:
        print("ERROR: " + E, file=sys.stderr)
    return 1 if Errors else 0


if __name__ == "__main__":
    sys.exit(main())
