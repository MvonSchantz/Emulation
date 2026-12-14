#include <windows.h>
#include <d3d11.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "HeadlessChecks.h"

#pragma comment(lib, "d3d11.lib")

static const UINT ciWidth = 640;
static const UINT ciHeight = 480;

static int Probe(const char* strName, D3D_DRIVER_TYPE eDriver, UINT flags)
{
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    D3D_FEATURE_LEVEL fl;

    HRESULT hr = D3D11CreateDevice(nullptr, eDriver, nullptr, flags, nullptr, 0,
        D3D11_SDK_VERSION, &device, &fl, &context);
    if (FAILED(hr)) {
        printf("%s: no device, hr=0x%08lx\n", strName, (unsigned long) hr);
        return 0;
    }

    printf("%s: feature level %d.%d\n", strName, (fl >> 12) & 0xf, (fl >> 8) & 0xf);

    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = ciWidth;
    td.Height = ciHeight;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.SampleDesc.Count = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_UNORDERED_ACCESS;

    ID3D11Texture2D* pColor = nullptr;
    hr = device->CreateTexture2D(&td, nullptr, &pColor);
    if (FAILED(hr)) {
        printf("%s: texture hr=0x%08lx\n", strName, (unsigned long) hr);
        return 0;
    }

    D3D11_UNORDERED_ACCESS_VIEW_DESC ud;
    memset(&ud, 0, sizeof(ud));
    ud.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    ud.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
    ID3D11UnorderedAccessView* pUav = nullptr;
    hr = device->CreateUnorderedAccessView(pColor, &ud, &pUav);
    if (FAILED(hr)) {
        printf("%s: uav hr=0x%08lx\n", strName, (unsigned long) hr);
        return 0;
    }

    td.BindFlags = 0;
    td.Usage = D3D11_USAGE_STAGING;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
    ID3D11Texture2D* pStaging = nullptr;
    hr = device->CreateTexture2D(&td, nullptr, &pStaging);
    if (FAILED(hr)) {
        printf("%s: staging hr=0x%08lx\n", strName, (unsigned long) hr);
        return 0;
    }

    D3D11_MAPPED_SUBRESOURCE ms;

    std::vector<unsigned char> rgFill((size_t) ciWidth * ciHeight * 4);
    for (size_t i = 0; i < rgFill.size(); i += 4) {
        rgFill[i] = 199;
        rgFill[i + 1] = 10;
        rgFill[i + 2] = 21;
        rgFill[i + 3] = 0;
    }
    context->UpdateSubresource(pColor, 0, nullptr, rgFill.data(), ciWidth * 4u, 0);
    context->CopyResource(pStaging, pColor);
    hr = context->Map(pStaging, 0, D3D11_MAP_READ, 0, &ms);
    if (SUCCEEDED(hr)) {
        const unsigned char* pb = (const unsigned char*) ms.pData;
        printf("%s: cpu-write px(0,0)=%d,%d,%d,%d\n", strName, pb[0], pb[1], pb[2], pb[3]);
        context->Unmap(pStaging, 0);
    }
    else {
        printf("%s: cpu-write map hr=0x%08lx\n", strName, (unsigned long) hr);
    }

    const float rgColor[4] = { 32.0f / 255.0f, 64.0f / 255.0f, 96.0f / 255.0f, 0.0f };
    context->ClearUnorderedAccessViewFloat(pUav, rgColor);

    context->CopyResource(pStaging, pColor);
    hr = context->Map(pStaging, 0, D3D11_MAP_READ, 0, &ms);
    if (SUCCEEDED(hr)) {
        const unsigned char* pb = (const unsigned char*) ms.pData;
        const unsigned char* pc = pb + (size_t) (ciHeight / 2) * ms.RowPitch + (size_t) (ciWidth / 2) * 4;
        printf("%s: unbound copy px(0,0)=%d,%d,%d,%d center=%d,%d,%d\n", strName,
            pb[0], pb[1], pb[2], pb[3], pc[0], pc[1], pc[2]);
        context->Unmap(pStaging, 0);
    }
    else {
        printf("%s: unbound copy map hr=0x%08lx\n", strName, (unsigned long) hr);
    }

    const float rgColor2[4] = { 200.0f / 255.0f, 10.0f / 255.0f, 30.0f / 255.0f, 0.0f };
    ID3D11UnorderedAccessView* rgUav[1] = { pUav };
    const UINT rgCounts[1] = { 0xFFFFFFFFu };
    context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 1, rgUav, rgCounts);

    context->ClearUnorderedAccessViewFloat(pUav, rgColor2);
    context->CopyResource(pStaging, pColor);
    hr = context->Map(pStaging, 0, D3D11_MAP_READ, 0, &ms);
    if (SUCCEEDED(hr)) {
        const unsigned char* pb = (const unsigned char*) ms.pData;
        printf("%s: bound-copy px(0,0)=%d,%d,%d,%d\n", strName, pb[0], pb[1], pb[2], pb[3]);
        context->Unmap(pStaging, 0);
    }
    else {
        printf("%s: bound-copy map hr=0x%08lx\n", strName, (unsigned long) hr);
    }

    const float rgColor3[4] = { 7.0f / 255.0f, 8.0f / 255.0f, 9.0f / 255.0f, 0.0f };
    context->ClearUnorderedAccessViewFloat(pUav, rgColor3);
    ID3D11UnorderedAccessView* rgNull[1] = { nullptr };
    context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 1, rgNull, rgCounts);
    context->CopyResource(pStaging, pColor);
    hr = context->Map(pStaging, 0, D3D11_MAP_READ, 0, &ms);
    if (SUCCEEDED(hr)) {
        const unsigned char* pb = (const unsigned char*) ms.pData;
        printf("%s: clear-bound-then-copy px(0,0)=%d,%d,%d,%d\n", strName, pb[0], pb[1], pb[2], pb[3]);
        context->Unmap(pStaging, 0);
    }
    else {
        printf("%s: clear-bound-then-copy map hr=0x%08lx\n", strName, (unsigned long) hr);
    }

    if (pStaging != nullptr) {
        pStaging->Release();
    }
    if (pUav != nullptr) {
        pUav->Release();
    }
    if (pColor != nullptr) {
        pColor->Release();
    }
    if (context != nullptr) {
        context->Release();
    }
    if (device != nullptr) {
        device->Release();
    }
    return 1;
}

int RunUavChecks()
{
    Probe("warp-plain", D3D_DRIVER_TYPE_WARP, 0u);
    Probe("warp-bgra", D3D_DRIVER_TYPE_WARP, D3D11_CREATE_DEVICE_BGRA_SUPPORT);
    Probe("warp-bgra-debug", D3D_DRIVER_TYPE_WARP, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_DEBUG);
    Probe("hardware-bgra", D3D_DRIVER_TYPE_HARDWARE, D3D11_CREATE_DEVICE_BGRA_SUPPORT);
    return 0;
}
