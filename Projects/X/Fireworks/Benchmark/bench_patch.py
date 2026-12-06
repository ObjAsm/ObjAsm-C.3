"""Make timing copies of the Fireworks variants (GDI, SSE2, AVX2, GPU) in a scratch tree.
Usage: python bench_patch.py <destination folder>   (the folder is deleted and created again)
CPU versions: no frame pacing, flash forced (luminosity 3200 at the center), blur / flash /
SetDIBitsToDevice / whole frame timed with QueryPerformanceCounter, averages in the caption.
GPU version: no vsync (D3DPRESENT_INTERVAL_IMMEDIATE), exactly one simulation step per frame.
"""
import os, shutil, sys

SRC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   #...\Projects\X\Fireworks
DST = sys.argv[1]                                   # ...\bench
CRLF = '\r\n'

def rd(p):
    return open(p, 'rb').read().decode('latin-1')

def wr(p, s):
    open(p, 'wb').write(s.encode('latin-1'))

def rep(s, a, b, crlf=True):
    if crlf:
        a = a.replace('\n', CRLF); b = b.replace('\n', CRLF)
    assert s.count(a) == 1, a
    return s.replace(a, b)

if os.path.exists(DST):
    shutil.rmtree(DST)
os.makedirs(os.path.join(DST, 'X', 'Shaders', 'Common'))
shutil.copy(os.path.join(os.path.dirname(SRC), 'Shaders', 'Common', 'D3D9Shader.inc'), os.path.join(DST, 'X', 'Shaders', 'Common'))

for v in ('GDI', 'SSE2', 'AVX2'):
    d = os.path.join(DST, 'X', 'Fireworks', v)
    shutil.copytree(os.path.join(SRC, 'Fireworks - ' + v), d,
                    ignore=shutil.ignore_patterns('*.exe', '*.res', '*.adewsp', 'Make.log'))
    p = os.path.join(d, 'Fireworks.inc')
    s = rd(p)
    s = rep(s, "  DefineVariable  dMotion,            DWORD,      16\n",
               "  DefineVariable  dMotion,            DWORD,      16\n"
               "  DefineVariable  qBenchBlur,         QWORD,      0\n"
               "  DefineVariable  qBenchFlash,        QWORD,      0\n"
               "  DefineVariable  qBenchDib,          QWORD,      0\n"
               "  DefineVariable  qBenchFrame,        QWORD,      0\n"
               "  DefineVariable  dBenchFrames,       DWORD,      0\n")
    s = rep(s, "  local dHeight:DWORD, dMotion:DWORD\n",
               "  local dHeight:DWORD, dMotion:DWORD, qT0:QWORD, qT1:QWORD, qF0:QWORD, dCx:DWORD, dCy:DWORD\n")
    s = rep(s, "      m2m dMotion, [xsi].dMotion, eax\n",
               "      invoke QueryPerformanceCounter, addr qF0\n"
               "      m2m dMotion, [xsi].dMotion, eax\n")
    s = rep(s, "        OCall xsi.Flash, [xsi].LightPosition.x, [xsi].LightPosition.y, [xsi].dFlashIntensity\n"
               "        mov xdi, xax                                    ;xdi -> Pixelfield to display\n",
               "        mov eax, [xsi].dWidth\n"
               "        shr eax, 1\n"
               "        mov dCx, eax\n"
               "        mov eax, [xsi].dHeight\n"
               "        shr eax, 1\n"
               "        mov dCy, eax\n"
               "        invoke QueryPerformanceCounter, addr qT0\n"
               "        OCall xsi.Flash, dCx, dCy, 3200\n"
               "        mov xdi, xax                                    ;xdi -> Pixelfield to display\n"
               "        invoke QueryPerformanceCounter, addr qT1\n"
               "        mov rax, qT1\n"
               "        sub rax, qT0\n"
               "        add [xsi].qBenchFlash, rax\n"
               "        invoke QueryPerformanceCounter, addr qT0\n")
    # time the first SetDIBitsToDevice (effects branch): insert after its last line
    a = "                                  xdi, addr [xsi].BmpInfo, DIB_RGB_COLORS\n" \
        "        .ifBitClr [xsi].dMode, mask FWK_CMode\n" \
        "          OCall xsi.Blur\n"
    b = "                                  xdi, addr [xsi].BmpInfo, DIB_RGB_COLORS\n" \
        "        invoke QueryPerformanceCounter, addr qT1\n" \
        "        mov rax, qT1\n" \
        "        sub rax, qT0\n" \
        "        add [xsi].qBenchDib, rax\n" \
        "        .ifBitClr [xsi].dMode, mask FWK_CMode\n" \
        "          invoke QueryPerformanceCounter, addr qT0\n" \
        "          OCall xsi.Blur\n" \
        "          invoke QueryPerformanceCounter, addr qT1\n" \
        "          mov rax, qT1\n" \
        "          sub rax, qT0\n" \
        "          add [xsi].qBenchBlur, rax\n"
    s = rep(s, a, b)
    s = rep(s, "      inc [xsi].dFrameCount                             ;Count the frames => Caption info\n",
               "      inc [xsi].dFrameCount                             ;Count the frames => Caption info\n"
               "      invoke QueryPerformanceCounter, addr qT1\n"
               "      mov rax, qT1\n"
               "      sub rax, qF0\n"
               "      add [xsi].qBenchFrame, rax\n"
               "      inc [xsi].dBenchFrames\n")
    s = rep(s, "        invoke Sleep, ecx                               ;Exact thanks to timeBeginPeriod\n",
               "        ;No frame pacing in the timing copy\n")
    wr(p, s)

    p = os.path.join(d, 'Fireworks' + v + '_Main.inc')
    s = rd(p)
    s = rep(s, "  .if [xsi].Fwks.dPaused == FALSE\n"
               "    mov eax, [xsi].Fwks.dFrameCount\n"
               "    mov [xsi].dFps, eax\n"
               "    sub [xsi].Fwks.dFrameCount, eax                     ;Keep frames counted meanwhile\n"
               "    OCall xsi.ShowTitle\n"
               "  .endif\n",
               "  .if [xsi].Fwks.dPaused == FALSE\n"
               "    mov eax, [xsi].Fwks.dFrameCount\n"
               "    mov [xsi].dFps, eax\n"
               "    sub [xsi].Fwks.dFrameCount, eax                     ;Keep frames counted meanwhile\n"
               "    OCall xsi.ShowBench\n"
               "  .endif\n")
    s = rep(s, "  StaticMethod      ShowTitle\n",
               "  StaticMethod      ShowTitle\n"
               "  StaticMethod      ShowBench\n"
               "  DefineVariable    qFreq,          QWORD,      0\n")
    s = rep(s, "; --------------------------------------------------------------------------------------------------\n"
               "; Method:     Application.Startup\n",
               "Method Application.ShowBench, uses xsi\n"
               "  local cTitle[256]:CHR, dBlur:DWORD, dFlash:DWORD, dDib:DWORD, dFrame:DWORD, dCount:DWORD, r8Scale:REAL8\n"
               "  SetObject xsi\n"
               "  invoke QueryPerformanceFrequency, addr [xsi].qFreq\n"
               "  mov eax, [xsi].Fwks.dBenchFrames\n"
               "  .if eax == 0\n"
               "    ExitMethod\n"
               "  .endif\n"
               "  mov dCount, eax\n"
               "  ;scale = 1e7 / (freq * frames) => tenths of microseconds\n"
               "  mov dBlur, 10000000\n"
               "  fild dBlur\n"
               "  fild [xsi].qFreq\n"
               "  fimul dCount\n"
               "  fdivp st(1), st(0)\n"
               "  fstp r8Scale\n"
               "  fild [xsi].Fwks.qBenchBlur\n"
               "  fmul r8Scale\n"
               "  fistp dBlur\n"
               "  fild [xsi].Fwks.qBenchFlash\n"
               "  fmul r8Scale\n"
               "  fistp dFlash\n"
               "  fild [xsi].Fwks.qBenchDib\n"
               "  fmul r8Scale\n"
               "  fistp dDib\n"
               "  fild [xsi].Fwks.qBenchFrame\n"
               "  fmul r8Scale\n"
               "  fistp dFrame\n"
               "  mov [xsi].Fwks.qBenchBlur, 0\n"
               "  mov [xsi].Fwks.qBenchFlash, 0\n"
               "  mov [xsi].Fwks.qBenchDib, 0\n"
               "  mov [xsi].Fwks.qBenchFrame, 0\n"
               "  mov [xsi].Fwks.dBenchFrames, 0\n"
               "  invoke wsprintf, addr cTitle, $OfsCStr(\"BENCH %u x %u fps=%u blur=%u flash=%u dib=%u frame=%u\"), \\\n"
               "         [xsi].dClientWidth, [xsi].dClientHeight, [xsi].dFps, dBlur, dFlash, dDib, dFrame\n"
               "  invoke SetWindowText, [xsi].hWnd, addr cTitle\n"
               "MethodEnd\n\n"
               "; --------------------------------------------------------------------------------------------------\n"
               "; Method:     Application.Startup\n")
    wr(p, s)

# GPU
d = os.path.join(DST, 'X', 'Fireworks', 'GPU')
shutil.copytree(os.path.join(SRC, 'Fireworks - GPU'), d,
                ignore=shutil.ignore_patterns('*.exe', '*.res', 'Make.log'))
p = os.path.join(d, 'FireworksGPU_Main.inc')
s = rd(p)
crlf = '\r\n' in s
s = rep(s, "  mov [xsi].PresentParams.PresentationInterval, D3DPRESENT_INTERVAL_ONE\n",
           "  mov [xsi].PresentParams.PresentationInterval, 80000000h   ;IMMEDIATE (timing copy)\n", crlf)
s = rep(s, "      .while ebx < MAX_STEPS\n", "      .while ebx < 1                                     ;Timing copy: 1 step per frame\n", crlf)
s = rep(s, "        .break .if SIGN?                                ;Not yet due\n", "", crlf)
wr(p, s)
print('ok')
