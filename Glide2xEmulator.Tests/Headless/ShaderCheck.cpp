#include <windows.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <string>

#include "voodoo2_shaders.h"
#include "HeadlessChecks.h"

#pragma comment(lib, "d3dcompiler.lib")

static int CompileOne(const std::string& strSource, const char* strEntry, const char* strModel)
{
    ID3DBlob* pBlob = nullptr;
    ID3DBlob* pError = nullptr;

    HRESULT hr = D3DCompile(strSource.c_str(), strSource.size(), "voodoo2_shaders.h", nullptr,
        nullptr, strEntry, strModel, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pBlob, &pError);

    if (pError != nullptr) {
        printf("%s: %s", strEntry, (const char*) pError->GetBufferPointer());
        pError->Release();
    }

    if (FAILED(hr)) {
        printf("%s: failed, hr=0x%08lx\n", strEntry, (unsigned long) hr);
        if (pBlob != nullptr) {
            pBlob->Release();
        }
        return 0;
    }

    printf("%s: compiled, %lu bytes of bytecode\n", strEntry, (unsigned long) pBlob->GetBufferSize());
    pBlob->Release();
    return 1;
}

int RunShaderChecks()
{
    const std::string strSource = Voodoo2ShaderSource;
    printf("shader source: %lu characters\n", (unsigned long) strSource.size());

    int fVs = CompileOne(strSource, "VSMain", "vs_5_0");
    int fPs = CompileOne(strSource, "PSMain", "ps_5_0");

    printf("VSMain=%d PSMain=%d\n", fVs, fPs);
    return (fVs && fPs) ? 0 : 1;
}
