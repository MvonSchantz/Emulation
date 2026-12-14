#include <windows.h>
#include <d3d11.h>
#include <d3d11sdklayers.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>

#include "voodoo2_shaders.h"
#include "HeadlessChecks.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

static const int ciWidth = 640;
static const int ciHeight = 480;

struct ProbePlanes {
    float rgGroup[15][4];
};

struct ProbeState {
    float rgGroup[81][4];
};

enum {
    pgFogColor = 0, pgColor0 = 1, pgColor1 = 2, pgModes = 3, pgMasks = 4, pgTest = 5,
    pgBlend = 6, pgCcRgb = 7, pgCcAlpha = 8, pgCcBits = 9, pgCcAdd = 10, pgMisc = 11,
    pgFogBlend = 12, pgFogDelta = 28, pgTmu0 = 44, pgTmu1 = 52, pgSlice0 = 60, pgSlice1 = 69,
    pgExtra = 78, pgRender = 79
};

static void SetPlane(ProbePlanes* ptrPlanes, int iGroup, float a, float b, float c, float d)
{
    ptrPlanes->rgGroup[iGroup][0] = a;
    ptrPlanes->rgGroup[iGroup][1] = b;
    ptrPlanes->rgGroup[iGroup][2] = c;
    ptrPlanes->rgGroup[iGroup][3] = d;
}

static void ReportInfoQueue(ID3D11Device* device)
{
    ID3D11InfoQueue* pInfo = nullptr;
    if (FAILED(device->QueryInterface(__uuidof(ID3D11InfoQueue), (void**) &pInfo)) || pInfo == nullptr) {
        printf("info queue: the device has no debug layer\n");
        return;
    }

    const UINT64 cMessages = pInfo->GetNumStoredMessagesAllowedByRetrievalFilter();
    for (UINT64 i = 0; i < cMessages; i++) {
        SIZE_T cbMessage = 0;
        if (FAILED(pInfo->GetMessage((UINT) i, nullptr, &cbMessage)) || cbMessage < sizeof(D3D11_MESSAGE)) {
            continue;
        }

        std::vector<BYTE> rgMessage(cbMessage);
        if (FAILED(pInfo->GetMessage((UINT) i, (D3D11_MESSAGE*) rgMessage.data(), &cbMessage))) {
            continue;
        }

        const D3D11_MESSAGE* pMessage = (const D3D11_MESSAGE*) rgMessage.data();
        if (pMessage->pDescription != nullptr) {
            printf("device message [category %d, severity %d, id %d]: %.*s\n",
                (int) pMessage->Category, (int) pMessage->Severity, (int) pMessage->ID,
                (int) pMessage->DescriptionByteLength, pMessage->pDescription);
        }
    }

    pInfo->ClearStoredMessages();
    pInfo->Release();
}

int RunDrawCheck()
{
    const std::string strSource = Voodoo2ShaderSource;

    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    D3D_FEATURE_LEVEL fl;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_DEBUG, nullptr, 0, D3D11_SDK_VERSION,
        &device, &fl, &context))) {
        printf("no device\n");
        return 1;
    }
    printf("stage: device built\n");

    ID3DBlob* pVs = nullptr;
    ID3DBlob* pPs = nullptr;
    ID3DBlob* pErr = nullptr;
    if (FAILED(D3DCompile(strSource.c_str(), strSource.size(), "shaders", nullptr, nullptr,
        "VSMain", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pVs, &pErr))) {
        if (pErr != nullptr) {
            printf("VS: %s", (const char*) pErr->GetBufferPointer());
            pErr->Release();
        }
        return 1;
    }
    if (pErr != nullptr) {
        pErr->Release();
    }
    if (FAILED(D3DCompile(strSource.c_str(), strSource.size(), "shaders", nullptr, nullptr,
        "PSMain", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pPs, &pErr))) {
        if (pErr != nullptr) {
            printf("PS: %s", (const char*) pErr->GetBufferPointer());
            pErr->Release();
        }
        return 1;
    }
    if (pErr != nullptr) {
        pErr->Release();
    }

    ID3D11VertexShader* pVertexShader = nullptr;
    ID3D11PixelShader* pPixelShader = nullptr;
    device->CreateVertexShader(pVs->GetBufferPointer(), pVs->GetBufferSize(), nullptr, &pVertexShader);
    device->CreatePixelShader(pPs->GetBufferPointer(), pPs->GetBufferSize(), nullptr, &pPixelShader);
    printf("stage: shaders built, vs=%lu bytes, ps=%lu bytes\n",
        (unsigned long) pVs->GetBufferSize(), (unsigned long) pPs->GetBufferSize());

    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = ciWidth; td.Height = ciHeight; td.MipLevels = 1; td.ArraySize = 1;
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
    td.Format = DXGI_FORMAT_R8G8B8A8_UINT;

    ID3D11Texture2D* rgColor[2] = { nullptr, nullptr };
    ID3D11UnorderedAccessView* rgColorUav[2] = { nullptr, nullptr };
    for (int i = 0; i < 2; i++) {
        if (FAILED(device->CreateTexture2D(&td, nullptr, &rgColor[i]))) {
            printf("stage: color plane texture failed\n");
            return 1;
        }
        D3D11_UNORDERED_ACCESS_VIEW_DESC ud;
        memset(&ud, 0, sizeof(ud));
        ud.Format = DXGI_FORMAT_R8G8B8A8_UINT;
        ud.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
        if (FAILED(device->CreateUnorderedAccessView(rgColor[i], &ud, &rgColorUav[i]))) {
            printf("stage: color plane view failed\n");
            return 1;
        }
    }

    td.Format = DXGI_FORMAT_R32_FLOAT;
    ID3D11Texture2D* pDepth = nullptr;
    ID3D11UnorderedAccessView* pDepthUav = nullptr;
    ID3D11Texture2D* pAlpha = nullptr;
    ID3D11UnorderedAccessView* pAlphaUav = nullptr;
    device->CreateTexture2D(&td, nullptr, &pDepth);
    {
        D3D11_UNORDERED_ACCESS_VIEW_DESC ud;
        memset(&ud, 0, sizeof(ud));
        ud.Format = DXGI_FORMAT_R32_FLOAT; ud.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
        device->CreateUnorderedAccessView(pDepth, &ud, &pDepthUav);
    }
    device->CreateTexture2D(&td, nullptr, &pAlpha);
    {
        D3D11_UNORDERED_ACCESS_VIEW_DESC ud;
        memset(&ud, 0, sizeof(ud));
        ud.Format = DXGI_FORMAT_R32_FLOAT; ud.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
        device->CreateUnorderedAccessView(pAlpha, &ud, &pAlphaUav);
    }

    td.Format = DXGI_FORMAT_R8G8B8A8_UINT;
    td.BindFlags = 0; td.Usage = D3D11_USAGE_STAGING;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
    ID3D11Texture2D* pStaging = nullptr;
    device->CreateTexture2D(&td, nullptr, &pStaging);
    printf("stage: frame buffer planes built\n");

    D3D11_TEXTURE2D_DESC ad;
    memset(&ad, 0, sizeof(ad));
    ad.Width = 256; ad.Height = 256; ad.MipLevels = 1; ad.ArraySize = 1;
    ad.SampleDesc.Count = 1; ad.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    ad.Usage = D3D11_USAGE_DEFAULT; ad.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D* rgArray[2] = { nullptr, nullptr };
    ID3D11ShaderResourceView* rgArrayView[2] = { nullptr, nullptr };
    for (int i = 0; i < 2; i++) {
        device->CreateTexture2D(&ad, nullptr, &rgArray[i]);
        D3D11_SHADER_RESOURCE_VIEW_DESC sv;
        memset(&sv, 0, sizeof(sv));
        sv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sv.Texture2D.MostDetailedMip = 0;
        sv.Texture2D.MipLevels = 1;
        device->CreateShaderResourceView(rgArray[i], &sv, &rgArrayView[i]);
    }
    printf("stage: probe textures built\n");

    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof(bd));
    bd.ByteWidth = (UINT) sizeof(ProbePlanes);
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ID3D11Buffer* pPlaneBuffer = nullptr;
    device->CreateBuffer(&bd, nullptr, &pPlaneBuffer);
    bd.ByteWidth = (UINT) sizeof(ProbeState);
    ID3D11Buffer* pStateBuffer = nullptr;
    device->CreateBuffer(&bd, nullptr, &pStateBuffer);

    printf("stage: constant buffers built\n");

    D3D11_RASTERIZER_DESC rd;
    memset(&rd, 0, sizeof(rd));
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = FALSE;
    rd.ScissorEnable = TRUE;
    ID3D11RasterizerState* pRaster = nullptr;
    device->CreateRasterizerState(&rd, &pRaster);

    D3D11_SAMPLER_DESC sd;
    memset(&sd, 0, sizeof(sd));
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    ID3D11SamplerState* pSampler = nullptr;
    device->CreateSamplerState(&sd, &pSampler);

    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0; vp.TopLeftY = 0; vp.Width = (float) ciWidth; vp.Height = (float) ciHeight;
    vp.MinDepth = 0; vp.MaxDepth = 1;

    D3D11_RECT rc;
    rc.left = 0; rc.top = 0; rc.right = ciWidth; rc.bottom = ciHeight;
    printf("stage: rasterizer, sampler, viewport and scissor built\n");

    const float x[3] = { 100.0f, 400.0f, 250.0f };
    const float y[3] = { 100.0f, 100.0f, 400.0f };
    const float rgAttr[11][3] = {
        { 1.0f, 1.0f, 1.0f },
        { 65535.0f, 65535.0f, 65535.0f },
        { 255.0f, 0.0f, 0.0f },
        { 0.0f, 255.0f, 0.0f },
        { 0.0f, 0.0f, 255.0f },
        { 255.0f, 255.0f, 255.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f }
    };

    ProbePlanes planes;
    memset(&planes, 0, sizeof(planes));
    const float fDiv = 1.0f / ((x[0] - x[1]) * (y[0] - y[2]) - (x[0] - x[2]) * (y[0] - y[1]));
    for (int iPlane = 0; iPlane < 11; iPlane++) {
        const float* A = rgAttr[iPlane];
        float fDx = ((A[0] - A[1]) * (y[0] - y[2]) - (A[0] - A[2]) * (y[0] - y[1])) * fDiv;
        float fDy = -((A[0] - A[1]) * (x[0] - x[2]) - (A[0] - A[2]) * (x[0] - x[1])) * fDiv;
        float fC = A[0] - fDx * x[0] - fDy * y[0];
        SetPlane(&planes, iPlane, fC, fDx, fDy, 0.0f);
    }
    printf("stage: planes built, W plane = %g + %g*x + %g*y\n",
        planes.rgGroup[0][0], planes.rgGroup[0][1], planes.rgGroup[0][2]);

    const int iWinding = 1;
    for (int i = 0; i < 3; i++) {
        const int iNext = (i + 1) % 3;
        float fDx = x[iNext] - x[i];
        float fDy = y[iNext] - y[i];
        float fLen = sqrtf(fDx * fDx + fDy * fDy);
        fDx /= fLen;
        fDy /= fLen;
        float fA = -fDy * (float) iWinding;
        float fB = fDx * (float) iWinding;
        SetPlane(&planes, 11 + i, -(fA * x[i] + fB * y[i]), fA, fB, 0.0f);
    }
    SetPlane(&planes, 14, (float) iWinding, x[0], y[0], 1.0f);
    printf("stage: edges built, edge0 = %g + %g*x + %g*y, tie=%g\n",
        planes.rgGroup[11][0], planes.rgGroup[11][1], planes.rgGroup[11][2], planes.rgGroup[11][3]);

    ProbeState state;
    memset(&state, 0, sizeof(state));
    state.rgGroup[pgMasks][0] = 1.0f;
    state.rgGroup[pgMasks][1] = 0.0f;
    state.rgGroup[pgMasks][2] = 0.0f;
    state.rgGroup[pgMasks][3] = 7.0f;
    state.rgGroup[pgTest][0] = 0.0f;
    state.rgGroup[pgTest][1] = 7.0f;
    state.rgGroup[pgTest][2] = 0.0f;
    state.rgGroup[pgTest][3] = 0.0f;
    state.rgGroup[pgBlend][0] = 4.0f;
    state.rgGroup[pgBlend][1] = 0.0f;
    state.rgGroup[pgBlend][2] = 4.0f;
    state.rgGroup[pgBlend][3] = 0.0f;
    state.rgGroup[pgCcRgb][0] = 2.0f;
    state.rgGroup[pgCcRgb][1] = 8.0f;
    state.rgGroup[pgCcRgb][2] = 0.0f;
    state.rgGroup[pgCcRgb][3] = 0.0f;
    state.rgGroup[pgCcAlpha][0] = 0.0f;
    state.rgGroup[pgCcAlpha][1] = 0.0f;
    state.rgGroup[pgCcAlpha][2] = 1.0f;
    state.rgGroup[pgCcAlpha][3] = 0.0f;
    state.rgGroup[pgMisc][0] = 0xfc;
    state.rgGroup[pgMisc][1] = 1.0f;
    state.rgGroup[pgMisc][2] = (float) ciWidth;
    state.rgGroup[pgMisc][3] = (float) ciHeight;
    state.rgGroup[pgExtra][0] = 0.0f;
    state.rgGroup[pgExtra][1] = 0.0f;
    state.rgGroup[pgExtra][2] = 0.0f;
    state.rgGroup[pgRender][0] = 0.0f;
    state.rgGroup[pgRender][1] = 0.0f;
    printf("stage: board state built\n");

    const UINT rgMarker[4] = { 1u, 2u, 3u, 0u };
    context->ClearUnorderedAccessViewUint(rgColorUav[0], rgMarker);

    ID3D11UnorderedAccessView* rgUav[4] = { rgColorUav[0], rgColorUav[1], pDepthUav, pAlphaUav };
    const UINT rgCounts[4] = { 0u, 0u, 0u, 0u };
    context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 4, rgUav, rgCounts);

    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    context->RSSetState(pRaster);
    context->RSSetViewports(1, &vp);
    context->RSSetScissorRects(1, &rc);

    context->VSSetShader(pVertexShader, nullptr, 0);
    context->VSSetConstantBuffers(0, 1, &pPlaneBuffer);
    context->PSSetShader(pPixelShader, nullptr, 0);
    context->PSSetConstantBuffers(0, 1, &pPlaneBuffer);
    context->PSSetConstantBuffers(1, 1, &pStateBuffer);
    context->PSSetSamplers(0, 1, &pSampler);
    context->PSSetShaderResources(0, 2, rgArrayView);
    printf("stage: pipeline bound\n");

    D3D11_MAPPED_SUBRESOURCE ms;
    if (SUCCEEDED(context->Map(pPlaneBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
        memcpy(ms.pData, &planes, sizeof(planes));
        context->Unmap(pPlaneBuffer, 0);
    }
    if (SUCCEEDED(context->Map(pStateBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
        memcpy(ms.pData, &state, sizeof(state));
        context->Unmap(pStateBuffer, 0);
    }
    printf("stage: constants uploaded, drawing\n");

    context->Draw(3, 0);
    printf("stage: draw issued\n");

    ReportInfoQueue(device);

    ID3D11UnorderedAccessView* rgNull[4] = { nullptr, nullptr, nullptr, nullptr };
    context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 4, rgNull, rgCounts);
    ID3D11ShaderResourceView* rgNullSrv[2] = { nullptr, nullptr };
    context->PSSetShaderResources(0, 2, rgNullSrv);
    context->VSSetShaderResources(0, 2, rgNullSrv);

    context->CopyResource(pStaging, rgColor[0]);
    printf("stage: plane copied, reading back\n");

    if (SUCCEEDED(context->Map(pStaging, 0, D3D11_MAP_READ, 0, &ms))) {
        const unsigned char* pb = (const unsigned char*) ms.pData;
        size_t cChanged = 0;
        for (int yy = 0; yy < ciHeight; yy++) {
            const unsigned char* pbRow = pb + (size_t) yy * ms.RowPitch;
            for (int xx = 0; xx < ciWidth; xx++) {
                if (pbRow[(size_t) xx * 4] != 1 || pbRow[(size_t) xx * 4 + 1] != 2 || pbRow[(size_t) xx * 4 + 2] != 3) {
                    cChanged++;
                }
            }
        }
        const unsigned char* pbAt = pb + (size_t) 200 * ms.RowPitch + (size_t) 250 * 4;
        const unsigned char* pbIn = pb + (size_t) 150 * ms.RowPitch + (size_t) 250 * 4;
        printf("draw check: changed=%u at(250,200)=%d,%d,%d inside(250,150)=%d,%d,%d\n",
            (unsigned) cChanged, pbAt[0], pbAt[1], pbAt[2], pbIn[0], pbIn[1], pbIn[2]);
        context->Unmap(pStaging, 0);
    }
    else {
        printf("draw check: map failed\n");
    }

    ReportInfoQueue(device);
    return 0;
}
