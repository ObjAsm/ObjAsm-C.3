# ==================================================================================================
# Title:      CheckLayout.py
# Author:     G. Friedrich
# Version:    C.1.0
# Purpose:    Check the structure layouts of a GenDX.py include file against the C compiler.
#             Step 1 writes a C program that prints .erre lines with sizeof/offsetof of every
#             structure. The program is built for 32 and 64 bit (cl.exe), its output is appended to a
#             small assembler file that includes the generated include file; assembling it with
#             UASM fails on every structure or field that differs.
# Usage:      python CheckLayout.py <Generated.inc> <Out.c> <C include lines separated by ;>
# ==================================================================================================

import re
import sys


def main():
    IncFile, OutC, Includes = sys.argv[1:4]
    Lines = open(IncFile, encoding="latin-1").read().splitlines()
    Checks = []
    Stack = []                                         #(Struct, Path prefix or None if hidden)
    Struct = None
    for L in Lines:
        S = L.strip()
        M = re.match(r"^(\w+) (struct|union)\b", L)
        if M and not L.startswith(" "):
            Struct = M.group(1)
            Checks.append(("size", Struct, None, None))
            Stack = []
            continue
        if Struct is None:
            continue
        if re.match(r"^%s ends" % Struct, L):
            Struct = None
            continue
        if S in ("union", "struct"):
            Stack.append(True)                         #Anonymous: fields keep their names
            continue
        M = re.match(r"^(\w+) (union|struct)$", S)
        if M:
            Stack.append(False)                        #Named nested block: skip its fields
            continue
        if S == "ends":
            Stack.pop()
            continue
        if all(Stack) and not S.startswith("BitField"):
            F = S.split()[0]
            CName = F[:-1] if F.endswith("_") else F
            Checks.append(("field", Struct, F, CName))
    with open(OutC, "w") as C:
        C.write("#define WIN32_LEAN_AND_MEAN\n#include <windows.h>\n#include <stddef.h>\n#include <stdio.h>\n")
        for I in Includes.split(";"):
            C.write("#include <%s>\n" % I)
        C.write("int main(void) {\n")
        for Kind, St, F, CName in Checks:
            if Kind == "size":
                C.write('  printf(".erre sizeof(%s) eq %%u, <size %s>\\n", (unsigned)sizeof(%s));\n' % (St, St, St))
            else:
                C.write('  printf(".erre %s.%s eq %%u, <offset %s.%s>\\n", (unsigned)offsetof(%s, %s));\n'
                        % (St, F, St, F, St, CName))
        C.write("  return 0;\n}\n")
    print("%d checks" % len(Checks))


if __name__ == "__main__":
    main()
