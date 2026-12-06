# GenDX.py configuration for Common\D3D11.inc
SDK = "C:/Program Files (x86)/Windows Kits/10/Include/10.0.19041.0/"
TITLE = "D3D11.inc"
PURPOSE = "DXGI, Direct3D 11 and D3DCompiler declarations for the ObjAsm DirectX demos."
HEADERS = [SDK + "shared/dxgiformat.h", SDK + "shared/dxgicommon.h", SDK + "shared/dxgitype.h",
           SDK + "shared/dxgi.h", SDK + "um/d3dcommon.h", SDK + "um/d3d11.h", SDK + "um/d3dcompiler.h"]
FUNCTIONS = ["CreateDXGIFactory", "CreateDXGIFactory1", "D3D11CreateDevice",
             "D3D11CreateDeviceAndSwapChain", "D3DCompile", "D3DCompileFromFile", "D3DReadFileToBlob"]
INCLUDELIBS = ["dxgi.lib", "d3d11.lib", "d3dcompiler.lib"]
