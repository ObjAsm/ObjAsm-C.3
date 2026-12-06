@echo off
REM Compile the CUDA kernels of the demos to PTX (compute capability 3.0, 64 bit addresses).
REM Needs the CUDA Toolkit 10.x (the last one that supports compute capability 3.0) and a
REM Visual C++ compiler it accepts. Adjust NVCC and VC below if your installation differs.
REM The PTX files are checked in, so this is only needed after a change of a .cu file.

setlocal
if "%NVCC%" == "" set "NVCC=%CUDA_PATH%\bin\nvcc.exe"
if "%VC%" == "" set "VC=C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Tools\MSVC\14.25.28610"
set "PATH=%VC%\bin\Hostx64\x64;%PATH%"
for /d %%D in ("%ProgramFiles(x86)%\Windows Kits\10\Include\10.*") do set "SDKINC=%%D"
set "INCLUDE=%VC%\include;%SDKINC%\ucrt;%SDKINC%\shared;%SDKINC%\um"
cd /d "%~dp0"

for %%F in (*.cu) do (
  echo Compiling %%F ...
  "%NVCC%" --use-local-env -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH -m64 -ptx -arch=compute_30 -O3 %%F -o %%~nF.ptx
  if errorlevel 1 exit /b 1
)
exit /b 0
