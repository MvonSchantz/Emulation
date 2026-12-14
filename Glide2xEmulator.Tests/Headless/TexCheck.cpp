#include <windows.h>
#include <d3d11.h>
#include <d3d11sdklayers.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <string.h>
#include <float.h>
#include <string>
#include <vector>

#include "HeadlessChecks.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

struct Probe
{
    int iPlain;
    int iSlice;
    float fU;
    float fV;
    const char* strName;
};

static const int ciProbes = 14;

static const Probe rgProbes[ciProbes] = {
    { 0, 2, 0.0f, 0.0f, "array Load(3,5,2): the texel the upload wrote" },
    { 0, 2, 3.0f / 256.0f, 5.0f / 256.0f, "array sample at (3,5) over the slice size" },
    { 0, 2, 3.5f / 256.0f, 5.5f / 256.0f, "array sample at the center of texel (3,5)" },
    { 0, 2, 3.0f, 5.0f, "array sample at the texel units (3,5)" },
    { 0, 2, 0.5f, 0.5f, "array sample at the half: texel(0,0) or texel(128,128)" },
    { 0, 2, 64.5f / 256.0f, 5.5f / 256.0f, "array sample at the first green column" },
    { 0, 2, 128.0f / 256.0f, 128.0f / 256.0f, "array sample at the half of the slice" },
    { 0, 35, 3.0f / 256.0f, 5.0f / 256.0f, "array sample on the slice nothing uploaded" },
    { 1, 0, 3.0f, 5.0f, "plain sample at the texel units (3,5)" },
    { 1, 0, 3.0f / 256.0f, 5.0f / 256.0f, "plain sample at (3,5) over the size" },
    { 1, 0, 0.5f, 0.5f, "plain sample at the half: texel(0,0) or texel(128,128)" },
    { 1, 0, 31.5f / 256.0f, 31.5f / 256.0f, "plain sample at the center of texel(31,31)" },
    { 1, 0, 0.0f, 0.0f, "plain Load(3,5): the texel the upload wrote" },
    { 0, 2, 3.0f / 256.0f, 5.0f / 256.0f, "array sample at slice 2.6: the rounding of the slice" },
};

static const char* const strProbeShader = R"EOTEX(
cbuffer ProbeTable : register(b0)
{
	float4 g_rgProbes[16];
};

Texture2DArray<float4> g_tex[2] : register(t0);
Texture2D<float4> g_plain : register(t2);
SamplerState g_point : register(s0);
RWTexture2D<uint4> g_out : register(u0);

float4 VSMain(uint iVid : SV_VertexID) : SV_Position
{
	float2 p = float2((float) ((iVid << 1) & 2), (float) (iVid & 2));
	return float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

void PSMain(float4 pos : SV_Position)
{
	int i = (int) pos.x;
	float4 texel;

	if (i == 0)
	{
		texel = g_tex[0].Load(int4(3, 5, 2, 0));
	}
	else if (i == 13)
	{
		texel = g_tex[0].SampleLevel(g_point, float3(0.01171875, 0.01953125, 2.6), 0.0);
	}
	else if (i == 12)
	{
		texel = g_plain.Load(int3(3, 5, 0));
	}
	else if (g_rgProbes[i].x > 0.5)
	{
		texel = g_plain.SampleLevel(g_point, float2(g_rgProbes[i].z, g_rgProbes[i].w), 0.0);
	}
	else
	{
		texel = g_tex[0].SampleLevel(g_point, float3(g_rgProbes[i].z, g_rgProbes[i].w, g_rgProbes[i].y), 0.0);
	}

	g_out[uint2((uint) i, 0u)] = uint4((uint) round(texel.r * 255.0), (uint) round(texel.g * 255.0),
		(uint) round(texel.b * 255.0), (uint) round(texel.a * 255.0));
}
)EOTEX";

static void ReportProbeMessages(ID3D11Device* device, const char* strName, const char* strStage)
{
    ID3D11InfoQueue* pInfo = nullptr;
    if (FAILED(device->QueryInterface(__uuidof(ID3D11InfoQueue), (void**) &pInfo)) || pInfo == nullptr) {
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
            printf("%s %s: device message [category %d, severity %d, id %d]: %.*s\n", strName, strStage,
                (int) pMessage->Category, (int) pMessage->Severity, (int) pMessage->ID,
                (int) pMessage->DescriptionByteLength, pMessage->pDescription);
        }
    }

    pInfo->ClearStoredMessages();
    pInfo->Release();
}

static void BuildPattern(unsigned char* pbPattern, int iSize)
{
    for (int t = 0; t < iSize; t++) {
        for (int s = 0; s < iSize; s++) {
            const size_t tPixel = ((size_t) t * (size_t) iSize + (size_t) s) * 4;
            pbPattern[tPixel + 0] = (unsigned char) ((s < 64) ? (10 + s) : 0);
            pbPattern[tPixel + 1] = (unsigned char) ((s < 64) ? 0 : 200);
            pbPattern[tPixel + 2] = (unsigned char) (7 + (s & 7));
            pbPattern[tPixel + 3] = 255;
        }
    }
}

static int ProbeAddressing(const char* strName, D3D_DRIVER_TYPE eDriver, UINT flags)
{
    const std::string strSource(strProbeShader);

    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    D3D_FEATURE_LEVEL fl;
    const HRESULT hrDevice = D3D11CreateDevice(nullptr, eDriver, nullptr, flags, nullptr, 0,
        D3D11_SDK_VERSION, &device, &fl, &context);
    if (FAILED(hrDevice)) {
        printf("%s: no device, hr=0x%08lx\n", strName, (unsigned long) hrDevice);
        return 1;
    }

    ID3DBlob* pVs = nullptr;
    ID3DBlob* pPs = nullptr;
    ID3DBlob* pErr = nullptr;
    if (FAILED(D3DCompile(strSource.c_str(), strSource.size(), "texprobe", nullptr, nullptr,
        "VSMain", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pVs, &pErr))) {
        if (pErr != nullptr) {
            printf("%s VS: %s", strName, (const char*) pErr->GetBufferPointer());
            pErr->Release();
        }
        return 1;
    }
    if (pErr != nullptr) {
        pErr->Release();
    }
    if (FAILED(D3DCompile(strSource.c_str(), strSource.size(), "texprobe", nullptr, nullptr,
        "PSMain", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pPs, &pErr))) {
        if (pErr != nullptr) {
            printf("%s PS: %s", strName, (const char*) pErr->GetBufferPointer());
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

    D3D11_TEXTURE2D_DESC ad;
    memset(&ad, 0, sizeof(ad));
    ad.Width = 256;
    ad.Height = 256;
    ad.MipLevels = 1;
    ad.ArraySize = 36;
    ad.SampleDesc.Count = 1;
    ad.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    ad.Usage = D3D11_USAGE_DEFAULT;
    ad.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    ID3D11Texture2D* rgArray[2] = { nullptr, nullptr };
    ID3D11ShaderResourceView* rgArrayView[2] = { nullptr, nullptr };
    for (int i = 0; i < 2; i++) {
        if (FAILED(device->CreateTexture2D(&ad, nullptr, &rgArray[i]))) {
            printf("%s: the texture array failed\n", strName);
            return 1;
        }
        D3D11_SHADER_RESOURCE_VIEW_DESC sv;
        memset(&sv, 0, sizeof(sv));
        sv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        sv.Texture2DArray.MostDetailedMip = 0;
        sv.Texture2DArray.MipLevels = 1;
        sv.Texture2DArray.FirstArraySlice = 0;
        sv.Texture2DArray.ArraySize = 36;
        if (FAILED(device->CreateShaderResourceView(rgArray[i], &sv, &rgArrayView[i]))) {
            printf("%s: the texture array view failed\n", strName);
            return 1;
        }
    }

    ad.ArraySize = 1;
    ID3D11Texture2D* pPlain = nullptr;
    ID3D11ShaderResourceView* pPlainView = nullptr;
    if (FAILED(device->CreateTexture2D(&ad, nullptr, &pPlain))) {
        printf("%s: the plain texture failed\n", strName);
        return 1;
    }
    {
        D3D11_SHADER_RESOURCE_VIEW_DESC sv;
        memset(&sv, 0, sizeof(sv));
        sv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sv.Texture2D.MipLevels = 1;
        if (FAILED(device->CreateShaderResourceView(pPlain, &sv, &pPlainView))) {
            printf("%s: the plain texture view failed\n", strName);
            return 1;
        }
    }

    ad.Usage = D3D11_USAGE_STAGING;
    ad.BindFlags = 0;
    ad.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
    ID3D11Texture2D* rgStaging[2] = { nullptr, nullptr };
    for (int i = 0; i < 2; i++) {
        if (FAILED(device->CreateTexture2D(&ad, nullptr, &rgStaging[i]))) {
            printf("%s: the slice staging surface failed\n", strName);
            return 1;
        }
    }

    std::vector<unsigned char> rgPattern((size_t) 256 * 256 * 4);
    BuildPattern(rgPattern.data(), 256);

    D3D11_MAPPED_SUBRESOURCE ms;

    for (int i = 0; i < 2; i++) {
        HRESULT hrMap = context->Map(rgStaging[i], 0, D3D11_MAP_WRITE, 0, &ms);
        if (FAILED(hrMap)) {
            printf("%s: the staging map failed 0x%08lx\n", strName, (unsigned long) hrMap);
            continue;
        }
        unsigned char* pbRow = (unsigned char*) ms.pData;
        for (int t = 0; t < 256; t++) {
            memcpy(pbRow + (size_t) t * ms.RowPitch, rgPattern.data() + (size_t) t * 256 * 4, 256 * 4);
        }
        context->Unmap(rgStaging[i], 0);
        context->CopySubresourceRegion(rgArray[i], 2u, 0, 0, 0, rgStaging[i], 0, nullptr);
    }

    context->UpdateSubresource(pPlain, 0, nullptr, rgPattern.data(), 256 * 4u, 0);
    ReportProbeMessages(device, strName, "upload");

    D3D11_TEXTURE2D_DESC od;
    memset(&od, 0, sizeof(od));
    od.Width = (UINT) ciProbes;
    od.Height = 1;
    od.MipLevels = 1;
    od.ArraySize = 1;
    od.SampleDesc.Count = 1;
    od.Format = DXGI_FORMAT_R8G8B8A8_UINT;
    od.Usage = D3D11_USAGE_DEFAULT;
    od.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
    ID3D11Texture2D* pOut = nullptr;
    if (FAILED(device->CreateTexture2D(&od, nullptr, &pOut))) {
        printf("%s: the output surface failed\n", strName);
        return 1;
    }
    D3D11_UNORDERED_ACCESS_VIEW_DESC ud;
    memset(&ud, 0, sizeof(ud));
    ud.Format = DXGI_FORMAT_R8G8B8A8_UINT;
    ud.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
    ID3D11UnorderedAccessView* pOutUav = nullptr;
    if (FAILED(device->CreateUnorderedAccessView(pOut, &ud, &pOutUav))) {
        printf("%s: the output view failed\n", strName);
        return 1;
    }

    od.BindFlags = 0;
    od.Usage = D3D11_USAGE_STAGING;
    od.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* pOutStaging = nullptr;
    if (FAILED(device->CreateTexture2D(&od, nullptr, &pOutStaging))) {
        printf("%s: the output staging surface failed\n", strName);
        return 1;
    }

    float rgTable[16][4];
    memset(rgTable, 0, sizeof(rgTable));
    for (int i = 0; i < ciProbes; i++) {
        rgTable[i][0] = (float) rgProbes[i].iPlain;
        rgTable[i][1] = (float) rgProbes[i].iSlice;
        rgTable[i][2] = rgProbes[i].fU;
        rgTable[i][3] = rgProbes[i].fV;
    }

    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof(bd));
    bd.ByteWidth = (UINT) sizeof(rgTable);
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SUBRESOURCE_DATA initData;
    memset(&initData, 0, sizeof(initData));
    initData.pSysMem = rgTable;
    ID3D11Buffer* pTableBuffer = nullptr;
    if (FAILED(device->CreateBuffer(&bd, &initData, &pTableBuffer))) {
        printf("%s: the probe table buffer failed\n", strName);
        return 1;
    }

    D3D11_SAMPLER_DESC sd;
    memset(&sd, 0, sizeof(sd));
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxAnisotropy = 1;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sd.MinLOD = -FLT_MAX;
    sd.MaxLOD = FLT_MAX;
    ID3D11SamplerState* pSampler = nullptr;
    if (FAILED(device->CreateSamplerState(&sd, &pSampler))) {
        printf("%s: the sampler failed\n", strName);
        return 1;
    }

    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0;
    vp.TopLeftY = 0;
    vp.Width = (float) ciProbes;
    vp.Height = 1.0f;
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;

    const UINT rgMarker[4] = { 0u, 0u, 0u, 0u };
    context->ClearUnorderedAccessViewUint(pOutUav, rgMarker);

    ID3D11UnorderedAccessView* rgUav[1] = { pOutUav };
    const UINT rgCounts[1] = { 0u };
    context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 1, rgUav, rgCounts);

    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->RSSetViewports(1, &vp);

    context->VSSetShader(pVertexShader, nullptr, 0);
    context->PSSetShader(pPixelShader, nullptr, 0);
    context->PSSetConstantBuffers(0, 1, &pTableBuffer);
    context->PSSetSamplers(0, 1, &pSampler);
    ID3D11ShaderResourceView* rgSrv[3] = { rgArrayView[0], rgArrayView[1], pPlainView };
    context->PSSetShaderResources(0, 3, rgSrv);

    context->Draw(3, 0);
    ReportProbeMessages(device, strName, "draw");

    ID3D11UnorderedAccessView* rgNull[1] = { nullptr };
    context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 1, rgNull, rgCounts);
    ID3D11ShaderResourceView* rgNullSrv[3] = { nullptr, nullptr, nullptr };
    context->PSSetShaderResources(0, 3, rgNullSrv);

    context->CopyResource(pOutStaging, pOut);
    if (FAILED(context->Map(pOutStaging, 0, D3D11_MAP_READ, 0, &ms))) {
        printf("%s: the output map failed\n", strName);
        return 1;
    }

    const unsigned char* pbOut = (const unsigned char*) ms.pData;
    printf("%s: feature level %d.%d, the texel(3,5) the upload wrote is 13,0,10,255\n", strName,
        (fl >> 12) & 0xf, (fl >> 8) & 0xf);
    for (int i = 0; i < ciProbes; i++) {
        const unsigned char* pb = pbOut + (size_t) i * 4;
        printf("%s probe %2d: %s -> %d,%d,%d,%d\n", strName, i, rgProbes[i].strName,
            pb[0], pb[1], pb[2], pb[3]);
    }
    context->Unmap(pOutStaging, 0);
    ReportProbeMessages(device, strName, "readback");

    if (pSampler != nullptr) {
        pSampler->Release();
    }
    if (pTableBuffer != nullptr) {
        pTableBuffer->Release();
    }
    if (pOutStaging != nullptr) {
        pOutStaging->Release();
    }
    if (pOutUav != nullptr) {
        pOutUav->Release();
    }
    if (pOut != nullptr) {
        pOut->Release();
    }
    for (int i = 0; i < 2; i++) {
        if (rgStaging[i] != nullptr) {
            rgStaging[i]->Release();
        }
        if (rgArrayView[i] != nullptr) {
            rgArrayView[i]->Release();
        }
        if (rgArray[i] != nullptr) {
            rgArray[i]->Release();
        }
    }
    if (pPlainView != nullptr) {
        pPlainView->Release();
    }
    if (pPlain != nullptr) {
        pPlain->Release();
    }
    if (pPixelShader != nullptr) {
        pPixelShader->Release();
    }
    if (pVertexShader != nullptr) {
        pVertexShader->Release();
    }
    if (pVs != nullptr) {
        pVs->Release();
    }
    if (pPs != nullptr) {
        pPs->Release();
    }
    if (context != nullptr) {
        context->Release();
    }
    if (device != nullptr) {
        device->Release();
    }
    return 0;
}

int RunTexCheck()
{
    ProbeAddressing("warp-debug", D3D_DRIVER_TYPE_WARP,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_DEBUG);
    ProbeAddressing("warp", D3D_DRIVER_TYPE_WARP, D3D11_CREATE_DEVICE_BGRA_SUPPORT);
    if (ProbeAddressing("hardware-debug", D3D_DRIVER_TYPE_HARDWARE,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_DEBUG) != 0) {
        ProbeAddressing("hardware", D3D_DRIVER_TYPE_HARDWARE, D3D11_CREATE_DEVICE_BGRA_SUPPORT);
    }
    return 0;
}
