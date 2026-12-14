#include "pch.h"
#include "framework.h"
#include "Direct3D11Emulation.h"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>
#include <string.h>
#include <wchar.h>

#if defined(_DEBUG)
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
#include "png.h"
#endif

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

#if defined(PERFORMANCE_TEST)
struct PresentProfileStep
{
	explicit PresentProfileStep(double* ptrDestination)
	{
		ptrTarget = ptrDestination;
		LARGE_INTEGER tNow;
		QueryPerformanceCounter(&tNow);
		qwStart = tNow.QuadPart;
	}

	~PresentProfileStep()
	{
		if (ptrTarget == nullptr)
		{
			return;
		}

		LARGE_INTEGER tNow;
		QueryPerformanceCounter(&tNow);
		*ptrTarget += (double) (tNow.QuadPart - qwStart) * 1000.0 / (double) qwFrequency;
	}

	double* ptrTarget;
	long long qwStart;

	static long long qwFrequency;
};

long long PresentProfileStep::qwFrequency = 0;

long long PresentProfileNow(void)
{
	LARGE_INTEGER tNow;
	QueryPerformanceCounter(&tNow);
	return tNow.QuadPart;
}

double PresentProfileElapsedMs(long long qwStart)
{
	LARGE_INTEGER tNow;
	QueryPerformanceCounter(&tNow);
	return (double) (tNow.QuadPart - qwStart) * 1000.0 / (double) PresentProfileStep::qwFrequency;
}
#endif

namespace
{
	const wchar_t* const ciWindowClassName = L"Direct3D11EmulationDisplay";
	bool g_windowClassRegistered = false;

	const UINT ciSetModeMessage = WM_APP + 3;

	const LPARAM ciKeyMessageAltDown = ((LPARAM) KF_ALTDOWN) << 16;
	const LPARAM ciKeyMessageMenuMode = ((LPARAM) KF_MENUMODE) << 16;

	int g_fHeadless = FALSE;

	int g_fHeadlessHardware = FALSE;

	const wchar_t* const ciDefaultTitle = L"Emulated display";
	const wchar_t* const ciDefaultCaptureFolder = L".\\";
	constexpr int ciScreenAspectWidth = 4;
	constexpr int ciScreenAspectHeight = 3;

	constexpr DXGI_FORMAT ciSwapChainFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
	constexpr UINT ciSwapChainBuffers = 2;

	struct StretchVertex
	{
		float fX;
		float fY;
	};

	const StretchVertex ciStretchVertices[3] = { { -1.0f, -1.0f }, { 3.0f, -1.0f }, { -1.0f, 3.0f } };

	const char* const ciVertexShaderSource =
		"struct StretchOut\n"
		"{\n"
		"	float4 fPosition : SV_Position;\n"
		"	float2 fTextureCoordinates : TEXCOORD0;\n"
		"};\n"
		"StretchOut main(float2 fPosition : POSITION)\n"
		"{\n"
		"	StretchOut output;\n"
		"	output.fPosition = float4(fPosition, 0.0, 1.0);\n"
		"	output.fTextureCoordinates = float2((fPosition.x + 1.0) * 0.5, (1.0 - fPosition.y) * 0.5);\n"
		"	return output;\n"
		"}\n";

	const char* const ciPixelShaderSource =
		"Texture2D source : register(t0);\n"
		"Texture2D<uint4> sourceInteger : register(t0);\n"
		"SamplerState pointSampler : register(s0);\n"
		"cbuffer StretchState : register(b0)\n"
		"{\n"
		"	float fInvGamma;\n"
		"	float fSourceWidth;\n"
		"	float fSourceHeight;\n"
		"	float fSourcePad;\n"
		"};\n"
		"float4 ScanOutGamma(float4 fColor)\n"
		"{\n"
		"	fColor.rgb = pow(max(fColor.rgb, float3(0.0, 0.0, 0.0)), fInvGamma);\n"
		"	return fColor;\n"
		"}\n"
		"float4 main(float4 fPosition : SV_Position, float2 fTextureCoordinates : TEXCOORD0) : SV_Target\n"
		"{\n"
		"	return ScanOutGamma(source.Sample(pointSampler, fTextureCoordinates));\n"
		"}\n"
		"float4 mainChannelSwap(float4 fPosition : SV_Position, float2 fTextureCoordinates : TEXCOORD0) : SV_Target\n"
		"{\n"
		"	float4 fColor = source.Sample(pointSampler, fTextureCoordinates);\n"
		"	return ScanOutGamma(float4(fColor.z, fColor.y, fColor.x, fColor.w));\n"
		"}\n"
		"float4 mainInteger(float4 fPosition : SV_Position, float2 fTextureCoordinates : TEXCOORD0) : SV_Target\n"
		"{\n"
		"	int2 iTexel = clamp(int2(fTextureCoordinates * float2(fSourceWidth, fSourceHeight)), int2(0, 0),\n"
		"		int2(fSourceWidth - 1.0, fSourceHeight - 1.0));\n"
		"	uint4 uColor = sourceInteger.Load(int3(iTexel, 0));\n"
		"	return ScanOutGamma(float4((float) uColor.x, (float) uColor.y, (float) uColor.z, (float) uColor.w) / 255.0);\n"
		"}\n";

	const char* const rgPixelShaderEntry[3] = {
		"main", "mainChannelSwap", "mainInteger"
	};

	int IsShortFormat(enum Direct3D11Format format)
	{
		return (format == Direct3D11Format_R5G6B5) || (format == Direct3D11Format_A1R5G5B5);
	}

	int BytesOfPixel(enum Direct3D11Format format)
	{
		return IsShortFormat(format) != 0 ? 2 : 4;
	}

	unsigned int ColorOf(enum Direct3D11Format format, unsigned int dwColor)
	{
		unsigned int red = (dwColor >> 16) & 0xFF;
		unsigned int green = (dwColor >> 8) & 0xFF;
		unsigned int blue = dwColor & 0xFF;
		if (format == Direct3D11Format_R5G6B5)
		{
			return ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3);
		}

		if (format == Direct3D11Format_A1R5G5B5)
		{
			return 0x8000 | ((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3);
		}

		return dwColor;
	}

	void PushSource(enum Direct3D11Format format, const unsigned char* pvSource, int iSourcePitch,
		unsigned char* pvStaging, int iStagingPitch, int iWidth, int iHeight)
	{
		for (int y = 0; y < iHeight; y = y + 1)
		{
			const unsigned char* pSourceRow = pvSource + static_cast<size_t>(y) * static_cast<size_t>(iSourcePitch);
			unsigned char* pStagingRow = pvStaging + static_cast<size_t>(y) * static_cast<size_t>(iStagingPitch);
			if (IsShortFormat(format) == 0)
			{
				memcpy(pStagingRow, pSourceRow, static_cast<size_t>(iWidth) * 4);
				continue;
			}

			const unsigned short* pPixels = reinterpret_cast<const unsigned short*>(pSourceRow);
			unsigned int* pStagingPixels = reinterpret_cast<unsigned int*>(pStagingRow);
			for (int x = 0; x < iWidth; x = x + 1)
			{
				unsigned short wPixel = pPixels[x];
				unsigned int red;
				unsigned int green;
				unsigned int blue;
				if (format == Direct3D11Format_R5G6B5)
				{
					red = ((wPixel >> 11) & 0x1F) * 255 / 31;
					green = ((wPixel >> 5) & 0x3F) * 255 / 63;
					blue = (wPixel & 0x1F) * 255 / 31;
				}
				else
				{
					red = ((wPixel >> 10) & 0x1F) * 255 / 31;
					green = ((wPixel >> 5) & 0x1F) * 255 / 31;
					blue = (wPixel & 0x1F) * 255 / 31;
				}

				pStagingPixels[x] = 0xFF000000u | (red << 16) | (green << 8) | blue;
			}
		}
	}

#if defined(_DEBUG)
	jmp_buf* g_captureJump = nullptr;

	void CapturePngError(png_structp png, png_const_charp message)
	{
		(void)png;
		(void)message;
		longjmp(*g_captureJump, 1);
	}

	void CapturePngWarning(png_structp png, png_const_charp message)
	{
		(void)png;
		(void)message;
	}

	int WritePngFile(const wchar_t* strPath, const unsigned char* pvPixels, int iPitch, int iWidth, int iHeight,
		enum Direct3D11Format format, int fRedFirst)
	{
		jmp_buf jump = {};
		g_captureJump = &jump;
		png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, CapturePngError, CapturePngWarning);
		if (png == nullptr)
		{
			return FALSE;
		}

		png_infop info = png_create_info_struct(png);
		if (info == nullptr)
		{
			png_destroy_write_struct(&png, nullptr);
			return FALSE;
		}

		FILE* file = nullptr;
		if (_wfopen_s(&file, strPath, L"wb") != 0 || file == nullptr)
		{
			png_destroy_write_struct(&png, &info);
			return FALSE;
		}

		if (setjmp(jump))
		{
			fclose(file);
			png_destroy_write_struct(&png, &info);
			return FALSE;
		}

		png_init_io(png, file);
		png_set_IHDR(png, info, static_cast<png_uint_32>(iWidth), static_cast<png_uint_32>(iHeight), 8, PNG_COLOR_TYPE_RGB,
			PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
		png_write_info(png, info);

		std::vector<unsigned char> row(static_cast<size_t>(iWidth) * 3);
		for (int y = 0; y < iHeight; y = y + 1)
		{
			const unsigned char* pSource = pvPixels + static_cast<size_t>(y) * static_cast<size_t>(iPitch);
			for (int x = 0; x < iWidth; x = x + 1)
			{
				unsigned char* pPixel = row.data() + static_cast<size_t>(x) * 3;
				if (IsShortFormat(format) != 0)
				{
					unsigned short wPixel = reinterpret_cast<const unsigned short*>(pSource)[x];
					if (format == Direct3D11Format_R5G6B5)
					{
						pPixel[0] = static_cast<unsigned char>(((wPixel >> 11) & 0x1F) * 255 / 31);
						pPixel[1] = static_cast<unsigned char>(((wPixel >> 5) & 0x3F) * 255 / 63);
						pPixel[2] = static_cast<unsigned char>((wPixel & 0x1F) * 255 / 31);
					}
					else
					{
						pPixel[0] = static_cast<unsigned char>(((wPixel >> 10) & 0x1F) * 255 / 31);
						pPixel[1] = static_cast<unsigned char>(((wPixel >> 5) & 0x1F) * 255 / 31);
						pPixel[2] = static_cast<unsigned char>((wPixel & 0x1F) * 255 / 31);
					}

					continue;
				}

				unsigned int dwPixel = reinterpret_cast<const unsigned int*>(pSource)[x];
				const unsigned char byFirst = static_cast<unsigned char>(dwPixel & 0xFFu);
				const unsigned char bySecond = static_cast<unsigned char>((dwPixel >> 8) & 0xFFu);
				const unsigned char byThird = static_cast<unsigned char>((dwPixel >> 16) & 0xFFu);
				if (fRedFirst != 0)
				{
					pPixel[0] = byFirst;
					pPixel[1] = bySecond;
					pPixel[2] = byThird;
				}
				else
				{
					pPixel[0] = byThird;
					pPixel[1] = bySecond;
					pPixel[2] = byFirst;
				}
			}

			png_write_row(png, reinterpret_cast<png_bytep>(row.data()));
		}

		png_write_end(png, info);
		fclose(file);
		png_destroy_write_struct(&png, &info);
		return TRUE;
	}

	int DisplayDebug(void)
	{
		return TRUE;
	}

#endif
}

Direct3D11Display::Direct3D11Display()
{
	memset(&desc, 0, sizeof(desc));
	fOpen = FALSE;
	fHeadless = FALSE;
	fClosingWindow = FALSE;
	window = nullptr;
	pFactory1 = nullptr;
	pFactory = nullptr;
	pAdapter = nullptr;
	pDevice = nullptr;
	pContext = nullptr;
	pSwapChain = nullptr;
	pRenderTarget = nullptr;
	pOffscreen = nullptr;
	pVertexBuffer = nullptr;
	pInputLayout = nullptr;
	pVertexShader = nullptr;
	for (int i = 0; i < 3; i = i + 1)
	{
		rgPixelShader[i] = nullptr;
	}
	pRasterizer = nullptr;
	pSampler = nullptr;
	pStaging = nullptr;
	pTexture = nullptr;
	pTextureView = nullptr;
	pGpuSource = nullptr;
	pGpuSourceView = nullptr;
	pCaptureStaging = nullptr;
	iGpuSourceFormat = 0;
	pGammaBuffer = nullptr;
	pvSource = nullptr;
	iPitch = 0;
	fLocked = 0;
	pfnFill = nullptr;
	pvFillContext = nullptr;
	iSwapChainWidth = 0;
	iSwapChainHeight = 0;
	fScanOutGamma = 1.0f;
	iStretchSourceWidth = 0;
	iStretchSourceHeight = 0;
	dwBackgroundColor = 0;
	fResizePending = 0;
	fFullscreenRequest = 0;
	fFullscreenResult = 0;
	fFullscreenPending = -1;
	fReturnKeyDown = 0;
	fFullscreenSwitchRunning = 0;
	fCursorHidden = 0;
	fSetModeRequest = 0;
	fSetModeResult = FALSE;
	iSetModeWidth = 0;
	iSetModeHeight = 0;
	eSetModeFormat = Direct3D11Format_A8R8G8B8;
	thread = nullptr;
	readyEvent = nullptr;
	stopEvent = nullptr;
	fStop = 0;
	fInitFailed = 0;
	fPresentRequest = 0;
	fCaptureRequest = 0;
	fCaptureDone = 0;
	iCaptureNumber = 0;

#if defined(PERFORMANCE_TEST)
	memset(&presentProfile, 0, sizeof(presentProfile));
	if (PresentProfileStep::qwFrequency == 0LL)
	{
		LARGE_INTEGER tFrequency;
		QueryPerformanceFrequency(&tFrequency);
		PresentProfileStep::qwFrequency = tFrequency.QuadPart;
	}
#endif
}

Direct3D11Display::~Direct3D11Display()
{
	Close();
}

Direct3D11Display& Direct3D11Display::Default()
{
	static Direct3D11Display display;
	return display;
}

void Direct3D11Display::SetHeadless(int bHeadless)
{
	g_fHeadless = (bHeadless != FALSE) ? TRUE : FALSE;
}

int Direct3D11Display::IsHeadless()
{
	return g_fHeadless;
}

void Direct3D11Display::SetHeadlessHardware(int bHardware)
{
	g_fHeadlessHardware = (bHardware != FALSE) ? TRUE : FALSE;
}

int Direct3D11Display::IsHeadlessHardware()
{
	return g_fHeadlessHardware;
}

ID3D11Device* Direct3D11Display::GetDevice() const
{
	return pDevice;
}

ID3D11DeviceContext* Direct3D11Display::GetDeviceContext() const
{
	return pContext;
}

void Direct3D11Display::SetScanOutGamma(float fGamma)
{
	fScanOutGamma = (fGamma > 0.0f) ? fGamma : 1.0f;
	WriteStretchConstants();
	if (pDevice != nullptr && pGammaBuffer != nullptr)
	{
		pContext->PSSetConstantBuffers(0, 1, &pGammaBuffer);
	}
}

void Direct3D11Display::WriteStretchConstants()
{
	if (pDevice == nullptr || pGammaBuffer == nullptr || pContext == nullptr)
	{
		return;
	}

	const float rgConstants[4] = {
		1.0f / fScanOutGamma,
		static_cast<float>(iStretchSourceWidth),
		static_cast<float>(iStretchSourceHeight),
		0.0f
	};
	D3D11_MAPPED_SUBRESOURCE mapped = {};
	if (pContext->Map(pGammaBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped) == S_OK)
	{
		memcpy(mapped.pData, rgConstants, sizeof(rgConstants));
		pContext->Unmap(pGammaBuffer, 0);
	}
}

void Direct3D11Display::SetBackgroundColor(unsigned int dwColor)
{
	dwBackgroundColor = dwColor & 0x00FFFFFFu;
}

unsigned int Direct3D11Display::GetBackgroundColor() const
{
	return dwBackgroundColor;
}

int Direct3D11Display::Open(const Direct3D11DisplayDesc* pDesc)
{
	if (pDesc == nullptr)
	{
		return FALSE;
	}

	Close();

	desc = *pDesc;
	if (desc.strTitle == nullptr)
	{
		desc.strTitle = ciDefaultTitle;
	}
	if (desc.iWidth <= 0)
	{
		desc.iWidth = 320;
	}
	if (desc.iHeight <= 0)
	{
		desc.iHeight = 200;
	}
	if (desc.iWindowWidth <= 0)
	{
		desc.iWindowWidth = desc.iWidth;
	}
	if (desc.iWindowHeight <= 0)
	{
		desc.iWindowHeight = desc.iHeight;
	}

	fHeadless = (desc.bHeadless != FALSE || g_fHeadless != FALSE) ? TRUE : FALSE;
	desc.bHeadless = fHeadless;

	if (desc.bGpuSource != FALSE && desc.bScanOutThread != FALSE)
	{
		memset(&desc, 0, sizeof(desc));
		return FALSE;
	}

	if (desc.bScanOutThread != FALSE)
	{
		return StartScanOutThread();
	}

	return OpenInternal();
}

void Direct3D11Display::Close()
{
	if (thread != nullptr)
	{
		StopScanOutThread();
		return;
	}

	CloseInternal();
}

int Direct3D11Display::IsOpen() const
{
	return fOpen != FALSE ? TRUE : FALSE;
}

HWND Direct3D11Display::GetWindowHandle() const
{
	return window;
}

void Direct3D11Display::SetTitle(const wchar_t* strTitle)
{
	if (strTitle != nullptr)
	{
		desc.strTitle = strTitle;
	}

	if (window != nullptr)
	{
		SetWindowTextW(window, desc.strTitle);
	}
}

int Direct3D11Display::GetWidth() const
{
	return desc.iWidth;
}

int Direct3D11Display::GetHeight() const
{
	return desc.iHeight;
}

int Direct3D11Display::GetPitch() const
{
	return iPitch;
}

enum Direct3D11Format Direct3D11Display::GetFormat() const
{
	return desc.format;
}

int Direct3D11Display::SetMode(int iWidth, int iHeight, enum Direct3D11Format format)
{
	if (iWidth <= 0 || iHeight <= 0)
	{
		return FALSE;
	}

	if (fOpen == FALSE)
	{
		desc.iWidth = iWidth;
		desc.iHeight = iHeight;
		desc.format = format;
		return TRUE;
	}

	if (desc.bScanOutThread != 0 && window != nullptr)
	{
		iSetModeWidth = iWidth;
		iSetModeHeight = iHeight;
		eSetModeFormat = format;
		fSetModeResult = FALSE;
		fSetModeRequest = 1;
		PostMessageW(window, ciSetModeMessage, 0, 0);
		while (fSetModeRequest != 0 && fStop == 0 && fOpen != FALSE)
		{
			Sleep(1);
		}

		fSetModeRequest = 0;
		return fSetModeResult != FALSE ? TRUE : FALSE;
	}

	desc.iWidth = iWidth;
	desc.iHeight = iHeight;
	desc.format = format;
	return ApplySetMode();
}

int Direct3D11Display::ApplySetMode()
{
	ReleaseSource();
	if (CreateSource())
	{
		return TRUE;
	}

	if (thread != nullptr)
	{
		fOpen = FALSE;
		fStop = 1;
		return FALSE;
	}

	Close();
	return FALSE;
}

int Direct3D11Display::LockSource(void** ppvPixels, int* piPitch)
{
	if (ppvPixels == nullptr || piPitch == nullptr || fOpen == FALSE)
	{
		return FALSE;
	}

	if (pvSource == nullptr)
	{
		return FALSE;
	}

	fLocked = 1;
	*ppvPixels = pvSource;
	*piPitch = iPitch;
	return 1;
}

void Direct3D11Display::FillSource(unsigned int dwColor)
{
	if (fOpen == FALSE)
	{
		return;
	}

	int fOwnLock = 0;
	if (fLocked == FALSE)
	{
		if (LockSource(reinterpret_cast<void**>(&pvSource), &iPitch) == 0)
		{
			return;
		}

		fOwnLock = 1;
	}

	unsigned int dwPixel = ColorOf(desc.format, dwColor);
	for (int y = 0; y < desc.iHeight; y = y + 1)
	{
		unsigned char* pRow = pvSource + static_cast<size_t>(y) * static_cast<size_t>(iPitch);
		if (IsShortFormat(desc.format) != 0)
		{
			unsigned short* pPixels = reinterpret_cast<unsigned short*>(pRow);
			for (int x = 0; x < desc.iWidth; x = x + 1)
			{
				pPixels[x] = static_cast<unsigned short>(dwPixel);
			}
		}
		else
		{
			unsigned int* pPixels = reinterpret_cast<unsigned int*>(pRow);
			for (int x = 0; x < desc.iWidth; x = x + 1)
			{
				pPixels[x] = dwPixel;
			}
		}
	}

	if (fOwnLock != 0)
	{
		UnlockSource();
	}
}

void Direct3D11Display::UnlockSource()
{
	fLocked = 0;
}

int Direct3D11Display::IsSourceLocked() const
{
	return fLocked;
}

void Direct3D11Display::SetFillCallback(PFN_DIRECT3D11_FILL pfnFill, void* pvContext)
{
	this->pfnFill = pfnFill;
	this->pvFillContext = pvContext;
}

void Direct3D11Display::Present()
{
	if (fOpen == FALSE)
	{
		return;
	}

	if (desc.bScanOutThread != 0)
	{
		fPresentRequest = 1;
		while (fPresentRequest != 0)
		{
			Sleep(1);
		}

		return;
	}

	ApplyPendingFullscreen();
	PresentDevice();
}

int Direct3D11Display::PumpMessages()
{
	if (fOpen == FALSE)
	{
		return FALSE;
	}

	PollFullscreenKey();

	MSG message = {};
	while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
	{
		if (message.message == WM_QUIT)
		{
			fOpen = 0;
			fStop = 1;
			break;
		}

		TranslateMessage(&message);
		DispatchMessageW(&message);
	}

	return fOpen;
}

int Direct3D11Display::SetFullscreen(int bFullscreen)
{
	int bWanted = (bFullscreen != 0) ? 1 : 0;
	if (fHeadless != 0 || window == nullptr || pDevice == nullptr)
	{
		return 0;
	}

	if (bWanted == desc.bFullscreen)
	{
		return 1;
	}

	if (desc.bScanOutThread != 0)
	{
		fFullscreenResult = 0;
		fFullscreenPending = bWanted;
		fFullscreenRequest = 1;
		while (fFullscreenRequest != 0 && fStop == 0 && fOpen != 0)
		{
			Sleep(1);
		}

		fFullscreenRequest = 0;
		return fFullscreenResult != 0 ? 1 : 0;
	}

	return ApplyFullscreen(bWanted);
}

int Direct3D11Display::ApplyFullscreen(int bFullscreen)
{
	int bWanted = (bFullscreen != 0) ? 1 : 0;
	if (bWanted == desc.bFullscreen)
	{
		return 1;
	}

	desc.bFullscreen = bWanted;
	fFullscreenSwitchRunning = 1;
	if (!RebuildSwapChain())
	{
		desc.bFullscreen = !bWanted;
		if (!RebuildSwapChain())
		{
			fFullscreenSwitchRunning = 0;
			return 0;
		}
	}

	fFullscreenSwitchRunning = 0;
	return 1;
}

void Direct3D11Display::ApplyPendingFullscreen()
{
	if (fFullscreenPending < 0)
	{
		return;
	}

	const int bWanted = (int) fFullscreenPending;
	fFullscreenPending = -1;
	const int fResult = ApplyFullscreen(bWanted);

	if (fFullscreenRequest != 0)
	{
		fFullscreenResult = fResult;
		fFullscreenRequest = 0;
	}
}

void Direct3D11Display::PollFullscreenKey()
{
	if (fHeadless != 0 || window == nullptr)
	{
		return;
	}

	const int fReturnDown = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0 ? 1 : 0;
	const int fAltDown = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0 ? 1 : 0;

	if (fReturnDown != 0 && fAltDown != 0 && fReturnKeyDown == 0 && fFullscreenPending < 0)
	{
		fFullscreenPending = (desc.bFullscreen == 0) ? 1 : 0;
	}

	fReturnKeyDown = fReturnDown;
}

void Direct3D11Display::UpdateCursorVisibility()
{
	int fWantHidden = FALSE;
	if (fHeadless == FALSE && window != nullptr && desc.bFullscreen != FALSE)
	{
		POINT cursor = {};
		RECT bounds = {};
		if (GetCursorPos(&cursor) && GetWindowRect(window, &bounds))
		{
			fWantHidden = PtInRect(&bounds, cursor) ? TRUE : FALSE;
		}
	}

	if (fWantHidden == fCursorHidden)
	{
		return;
	}

	if (fWantHidden != FALSE)
	{
		while (ShowCursor(FALSE) >= 0)
		{
		}
	}
	else
	{
		while (ShowCursor(TRUE) < 0)
		{
		}
	}

	fCursorHidden = fWantHidden;
}

int Direct3D11Display::IsFullscreen() const
{
	return desc.bFullscreen != 0 ? 1 : 0;
}

void Direct3D11Display::ToggleFullscreen()
{
	SetFullscreen(desc.bFullscreen == 0);
}

int Direct3D11Display::RegisterWindowClass(HINSTANCE hInstance)
{
	if (g_windowClassRegistered)
	{
		return 1;
	}

	WNDCLASSW windowClass = {};
	windowClass.lpfnWndProc = WindowProc;
	windowClass.hInstance = hInstance;
	windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	windowClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
	windowClass.lpszClassName = ciWindowClassName;
	if (RegisterClassW(&windowClass) == 0)
	{
		return GetLastError() == ERROR_CLASS_ALREADY_EXISTS ? 1 : 0;
	}

	g_windowClassRegistered = true;
	return 1;
}

Direct3D11Display* Direct3D11Display::DisplayFromWindow(HWND window)
{
	return reinterpret_cast<Direct3D11Display*>(GetWindowLongPtrW(window, GWLP_USERDATA));
}

LRESULT CALLBACK Direct3D11Display::WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (message == WM_CREATE)
	{
		CREATESTRUCTW* pCreate = reinterpret_cast<CREATESTRUCTW*>(lParam);
		SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pCreate->lpCreateParams));
		return 0;
	}

	Direct3D11Display* pDisplay = DisplayFromWindow(window);
	if (pDisplay == nullptr)
	{
		return DefWindowProcW(window, message, wParam, lParam);
	}

	if (message == WM_DESTROY)
	{
		if (pDisplay->fCursorHidden != FALSE)
		{
			while (ShowCursor(TRUE) < 0)
			{
			}

			pDisplay->fCursorHidden = 0;
		}

		pDisplay->fOpen = FALSE;
		pDisplay->fStop = 1;
		if (pDisplay->fClosingWindow == FALSE)
		{
			PostQuitMessage(0);
		}
		return FALSE;
	}

	if ((wParam == VK_RETURN) && (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) &&
		((lParam & ciKeyMessageMenuMode) == 0) &&
		((lParam & ciKeyMessageAltDown) != 0 || (GetKeyState(VK_MENU) & 0x8000) != 0))
	{
		pDisplay->fFullscreenPending = (pDisplay->desc.bFullscreen == 0) ? 1 : 0;
		return FALSE;
	}

	if (message == ciSetModeMessage)
	{
		pDisplay->desc.iWidth = pDisplay->iSetModeWidth;
		pDisplay->desc.iHeight = pDisplay->iSetModeHeight;
		pDisplay->desc.format = pDisplay->eSetModeFormat;
		pDisplay->fSetModeResult = pDisplay->ApplySetMode();
		pDisplay->fSetModeRequest = 0;
		return FALSE;
	}

	if (message == WM_SIZE)
	{
		if (pDisplay->desc.bFullscreen == FALSE && pDisplay->pSwapChain != nullptr)
		{
			pDisplay->fResizePending = 1;

			if (pDisplay->fFullscreenSwitchRunning != 0)
			{
				return FALSE;
			}

			if (pDisplay->RebuildSwapChain() != FALSE && wParam != SIZE_MINIMIZED)
			{
				pDisplay->PresentDevice();
			}
		}

		return FALSE;
	}

	if (message == WM_ERASEBKGND)
	{
		return TRUE;
	}

	if (message == WM_PAINT)
	{
		PAINTSTRUCT paint = {};
		BeginPaint(window, &paint);
		EndPaint(window, &paint);
		return FALSE;
	}

#if defined(_DEBUG)
	if (message == DIRECT3D11_WM_CAPTURE)
	{
		wchar_t strPath[512] = {};
		swprintf_s(strPath, L"%sd3d11_%06d.png", pDisplay->strCaptureFolder.c_str(), pDisplay->iCaptureNumber);
		if (pDisplay->WriteCapturePng(strPath) != 0)
		{
			pDisplay->iCaptureNumber = pDisplay->iCaptureNumber + 1;
		}

		pDisplay->fCaptureDone = pDisplay->fCaptureRequest;
		return FALSE;
	}
#endif

	return DefWindowProcW(window, message, wParam, lParam);
}

int Direct3D11Display::OpenInternal()
{
	fInitFailed = FALSE;

	if (fHeadless != FALSE)
	{
		if (!CreateDevice())
		{
			fInitFailed = 1;
			return FALSE;
		}

		fOpen = TRUE;
		return TRUE;
	}

	if (!RegisterWindowClass(desc.hInstance))
	{
		fInitFailed = TRUE;
		return FALSE;
	}

	RECT frame = { 0, 0, desc.iWindowWidth, desc.iWindowHeight };
	DWORD style = WS_OVERLAPPEDWINDOW;
	AdjustWindowRect(&frame, style, FALSE);
	window = CreateWindowExW(0, ciWindowClassName, desc.strTitle, style, CW_USEDEFAULT, CW_USEDEFAULT,
		frame.right - frame.left, frame.bottom - frame.top, nullptr, nullptr, desc.hInstance, this);
	if (window == nullptr)
	{
		fInitFailed = TRUE;
		return FALSE;
	}

	ShowWindow(window, SW_SHOW);
	UpdateWindow(window);
	{
		MSG message = {};
		while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
	}

	if (!CreateDevice())
	{
		fInitFailed = TRUE;
		return FALSE;
	}

	fOpen = TRUE;
	return TRUE;
}

void Direct3D11Display::CloseInternal()
{
	ReleaseDevice();
	ReleaseSource();
	if (window != nullptr)
	{
		fClosingWindow = TRUE;
		DestroyWindow(window);
		window = nullptr;
		fClosingWindow = FALSE;
	}

	fOpen = FALSE;
}

int Direct3D11Display::CreateDevice()
{
	ReleaseDevice();

	if (fHeadless == FALSE)
	{
		if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&pFactory))))
		{
			return FALSE;
		}

		if (pFactory->QueryInterface(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&pFactory1)) != S_OK)
		{
			ReleaseDevice();
			return FALSE;
		}

		if (FAILED(pFactory1->EnumAdapters1(static_cast<UINT>(desc.iDisplay), &pAdapter)))
		{
			pAdapter = nullptr;
			if (FAILED(pFactory1->EnumAdapters1(0, &pAdapter)))
			{
				ReleaseDevice();
				return FALSE;
			}
		}
	}

	UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#if defined(_DEBUG)
	flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
	D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
	HRESULT result = E_FAIL;
	if (fHeadless != FALSE)
	{
		const D3D_DRIVER_TYPE driverType = (g_fHeadlessHardware != 0) ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP;
		result = D3D11CreateDevice(nullptr, driverType, nullptr, flags, nullptr, 0,
			D3D11_SDK_VERSION, &pDevice, &featureLevel, &pContext);
		if (FAILED(result) && driverType == D3D_DRIVER_TYPE_HARDWARE)
		{
			result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0,
				D3D11_SDK_VERSION, &pDevice, &featureLevel, &pContext);
		}
	}
	else
	{
		result = D3D11CreateDevice(pAdapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags, nullptr, 0,
			D3D11_SDK_VERSION, &pDevice, &featureLevel, &pContext);
	}
	if (FAILED(result) && (flags & D3D11_CREATE_DEVICE_DEBUG) != 0)
	{
		flags &= ~D3D11_CREATE_DEVICE_DEBUG;
		if (fHeadless != FALSE)
		{
			const D3D_DRIVER_TYPE driverType = (g_fHeadlessHardware != 0) ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP;
			result = D3D11CreateDevice(nullptr, driverType, nullptr, flags, nullptr, 0,
				D3D11_SDK_VERSION, &pDevice, &featureLevel, &pContext);
			if (FAILED(result) && driverType == D3D_DRIVER_TYPE_HARDWARE)
			{
				result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0,
					D3D11_SDK_VERSION, &pDevice, &featureLevel, &pContext);
			}
		}
		else
		{
			result = D3D11CreateDevice(pAdapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, flags, nullptr, 0,
				D3D11_SDK_VERSION, &pDevice, &featureLevel, &pContext);
		}
	}
	if (FAILED(result))
	{
		if (pAdapter != nullptr)
		{
			pAdapter->Release();
			pAdapter = nullptr;
		}
		result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, nullptr, 0,
			D3D11_SDK_VERSION, &pDevice, &featureLevel, &pContext);
	}
	if (FAILED(result))
	{
		result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0,
			D3D11_SDK_VERSION, &pDevice, &featureLevel, &pContext);
	}
	if (FAILED(result) || pDevice == nullptr || pContext == nullptr)
	{
		ReleaseDevice();
		return FALSE;
	}

	if (featureLevel < D3D_FEATURE_LEVEL_10_0)
	{
		ReleaseDevice();
		return FALSE;
	}

	D3D11_SAMPLER_DESC samplerDesc = {};
	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
	if (FAILED(pDevice->CreateSamplerState(&samplerDesc, &pSampler)))
	{
		ReleaseDevice();
		return FALSE;
	}

	ID3DBlob* pVertexShaderBlob = nullptr;
	ID3DBlob* rgPixelShaderBlob[3] = { nullptr, nullptr, nullptr };
	int fCompiled = TRUE;
	if (FAILED(D3DCompile(ciVertexShaderSource, strlen(ciVertexShaderSource), "Direct3D11Stretch", nullptr, nullptr,
		"main", "vs_4_0", 0, 0, &pVertexShaderBlob, nullptr)))
	{
		fCompiled = FALSE;
	}

	for (int i = 0; i < 3 && fCompiled != FALSE; i = i + 1)
	{
		if (FAILED(D3DCompile(ciPixelShaderSource, strlen(ciPixelShaderSource), "Direct3D11Stretch", nullptr, nullptr,
			rgPixelShaderEntry[i], "ps_4_0", 0, 0, &rgPixelShaderBlob[i], nullptr)))
		{
			fCompiled = FALSE;
		}
	}

	if (fCompiled == FALSE)
	{
		if (pVertexShaderBlob != nullptr)
		{
			pVertexShaderBlob->Release();
		}
		for (int i = 0; i < 3; i = i + 1)
		{
			if (rgPixelShaderBlob[i] != nullptr)
			{
				rgPixelShaderBlob[i]->Release();
			}
		}

		ReleaseDevice();
		return FALSE;
	}

	int fShaders = TRUE;
	if (FAILED(pDevice->CreateVertexShader(pVertexShaderBlob->GetBufferPointer(), pVertexShaderBlob->GetBufferSize(),
		nullptr, &pVertexShader)))
	{
		fShaders = FALSE;
	}

	for (int i = 0; i < 3 && fShaders != FALSE; i = i + 1)
	{
		if (FAILED(pDevice->CreatePixelShader(rgPixelShaderBlob[i]->GetBufferPointer(),
			rgPixelShaderBlob[i]->GetBufferSize(), nullptr, &rgPixelShader[i])))
		{
			fShaders = FALSE;
		}
	}

	if (fShaders != FALSE)
	{
		const D3D11_INPUT_ELEMENT_DESC layout[] =
		{
			{ "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }
		};
		if (FAILED(pDevice->CreateInputLayout(layout, 1, pVertexShaderBlob->GetBufferPointer(),
			pVertexShaderBlob->GetBufferSize(), &pInputLayout)))
		{
			fShaders = FALSE;
		}
	}

	pVertexShaderBlob->Release();
	for (int i = 0; i < 3; i = i + 1)
	{
		rgPixelShaderBlob[i]->Release();
	}

	if (fShaders == FALSE)
	{
		ReleaseDevice();
		return FALSE;
	}

	D3D11_BUFFER_DESC vertexBufferDesc = {};
	vertexBufferDesc.ByteWidth = sizeof(ciStretchVertices);
	vertexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
	vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vertexBufferDesc.StructureByteStride = sizeof(StretchVertex);
	const D3D11_SUBRESOURCE_DATA vertexData = { ciStretchVertices, 0, 0 };
	if (FAILED(pDevice->CreateBuffer(&vertexBufferDesc, &vertexData, &pVertexBuffer)))
	{
		ReleaseDevice();
		return FALSE;
	}

	D3D11_RASTERIZER_DESC rasterizerDesc = {};
	rasterizerDesc.FillMode = D3D11_FILL_SOLID;
	rasterizerDesc.CullMode = D3D11_CULL_NONE;
	rasterizerDesc.DepthClipEnable = TRUE;
	if (FAILED(pDevice->CreateRasterizerState(&rasterizerDesc, &pRasterizer)))
	{
		ReleaseDevice();
		return FALSE;
	}

	iStretchSourceWidth = desc.iWidth;
	iStretchSourceHeight = desc.iHeight;
	D3D11_BUFFER_DESC gammaBufferDesc = {};
	gammaBufferDesc.ByteWidth = 16;
	gammaBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	gammaBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	gammaBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	const float rgStretchInitial[4] = { 1.0f / fScanOutGamma, static_cast<float>(desc.iWidth),
		static_cast<float>(desc.iHeight), 0.0f };
	const D3D11_SUBRESOURCE_DATA gammaData = { rgStretchInitial, 0, 0 };
	if (FAILED(pDevice->CreateBuffer(&gammaBufferDesc, &gammaData, &pGammaBuffer)))
	{
		ReleaseDevice();
		return FALSE;
	}

	if (fHeadless != FALSE)
	{
		if (!CreateOffscreenTarget())
		{
			ReleaseDevice();
			return FALSE;
		}
	}
	else if (!CreateSwapChain())
	{
		ReleaseDevice();
		return FALSE;
	}

	return CreateSource();
}

void Direct3D11Display::ReleaseDevice()
{
	ReleaseSwapChain();
	ReleaseSource();

	if (pSampler != nullptr)
	{
		pSampler->Release();
		pSampler = nullptr;
	}
	if (pVertexBuffer != nullptr)
	{
		pVertexBuffer->Release();
		pVertexBuffer = nullptr;
	}
	if (pInputLayout != nullptr)
	{
		pInputLayout->Release();
		pInputLayout = nullptr;
	}
	for (int i = 0; i < 3; i = i + 1)
	{
		if (rgPixelShader[i] != nullptr)
		{
			rgPixelShader[i]->Release();
			rgPixelShader[i] = nullptr;
		}
	}
	if (pVertexShader != nullptr)
	{
		pVertexShader->Release();
		pVertexShader = nullptr;
	}
	if (pRasterizer != nullptr)
	{
		pRasterizer->Release();
		pRasterizer = nullptr;
	}
	if (pGammaBuffer != nullptr)
	{
		pGammaBuffer->Release();
		pGammaBuffer = nullptr;
	}
	if (pContext != nullptr)
	{
		pContext->Flush();
		pContext->Release();
		pContext = nullptr;
	}
	if (pDevice != nullptr)
	{
		pDevice->Release();
		pDevice = nullptr;
	}
	if (pAdapter != nullptr)
	{
		pAdapter->Release();
		pAdapter = nullptr;
	}
	if (pFactory != nullptr)
	{
		pFactory->Release();
		pFactory = nullptr;
	}
	if (pFactory1 != nullptr)
	{
		pFactory1->Release();
		pFactory1 = nullptr;
	}
}

int Direct3D11Display::QueryDesktopMode(int* piWidth, int* piHeight) const
{
	IDXGIOutput* pOutput = nullptr;
	if (pAdapter == nullptr || FAILED(pAdapter->EnumOutputs(0, &pOutput)))
	{
		return FALSE;
	}

	DXGI_OUTPUT_DESC outputDesc = {};
	int fMode = 0;
	if (SUCCEEDED(pOutput->GetDesc(&outputDesc)))
	{
		const int iWidth = outputDesc.DesktopCoordinates.right - outputDesc.DesktopCoordinates.left;
		const int iHeight = outputDesc.DesktopCoordinates.bottom - outputDesc.DesktopCoordinates.top;
		if (iWidth > 0 && iHeight > 0)
		{
			*piWidth = iWidth;
			*piHeight = iHeight;
			fMode = 1;
		}
	}

	pOutput->Release();
	return fMode;
}

int Direct3D11Display::SwapChainSize(int* piWidth, int* piHeight) const
{
	int iWidth = 0;
	int iHeight = 0;
	if (fHeadless != FALSE)
	{
		iWidth = desc.iWindowWidth;
		iHeight = desc.iWindowHeight;
	}
	else if (desc.bFullscreen != FALSE)
	{
		QueryDesktopMode(&iWidth, &iHeight);
	}

	if (iWidth <= 0 || iHeight <= 0)
	{
		RECT client = {};
		if (window != nullptr && GetClientRect(window, &client))
		{
			iWidth = client.right - client.left;
			iHeight = client.bottom - client.top;
		}

		if (iWidth <= 0 || iHeight <= 0)
		{
			iWidth = desc.iWindowWidth;
			iHeight = desc.iWindowHeight;
		}
	}

	*piWidth = iWidth;
	*piHeight = iHeight;
	return TRUE;
}

int Direct3D11Display::BuildRenderTarget()
{
	if (pSwapChain == nullptr || pDevice == nullptr)
	{
		return FALSE;
	}

	ID3D11Texture2D* pBackBuffer = nullptr;
	if (FAILED(pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&pBackBuffer))))
	{
		return FALSE;
	}

	D3D11_TEXTURE2D_DESC backBufferDesc = {};
	pBackBuffer->GetDesc(&backBufferDesc);
	int fTarget = FAILED(pDevice->CreateRenderTargetView(pBackBuffer, nullptr, &pRenderTarget)) ? FALSE : TRUE;
	pBackBuffer->Release();
	if (fTarget == FALSE)
	{
		return FALSE;
	}

	iSwapChainWidth = static_cast<int>(backBufferDesc.Width);
	iSwapChainHeight = static_cast<int>(backBufferDesc.Height);
	return TRUE;
}

int Direct3D11Display::CreateSwapChain()
{
	ReleaseSwapChain();
	if (pDevice == nullptr || pFactory == nullptr || window == nullptr)
	{
		return FALSE;
	}

	int iWidth = 0;
	int iHeight = 0;
	SwapChainSize(&iWidth, &iHeight);

	DXGI_SWAP_CHAIN_DESC1 chainDesc = {};
	chainDesc.Width = static_cast<UINT>(iWidth);
	chainDesc.Height = static_cast<UINT>(iHeight);
	chainDesc.Format = ciSwapChainFormat;
	chainDesc.SampleDesc.Count = 1;
	chainDesc.SampleDesc.Quality = 0;
	chainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	chainDesc.BufferCount = ciSwapChainBuffers;
	chainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
	chainDesc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
	chainDesc.Scaling = DXGI_SCALING_STRETCH;
	chainDesc.Flags = 0;
	HRESULT hr = pFactory->CreateSwapChainForHwnd(pDevice, window, &chainDesc, nullptr, nullptr, &pSwapChain);
	if (FAILED(hr))
	{
#if defined(_DEBUG)
		if (DisplayDebug())
			fprintf(stderr, "direct3d11: swap chain %ux%u failed: 0x%08x\n",
				(unsigned) chainDesc.Width, (unsigned) chainDesc.Height, (unsigned) hr);
#endif
		pSwapChain = nullptr;
		return FALSE;
	}

	pFactory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);

	if (desc.bFullscreen != FALSE)
	{
		hr = pSwapChain->SetFullscreenState(TRUE, nullptr);
		if (SUCCEEDED(hr))
			hr = pSwapChain->ResizeBuffers(0, 0, 0, DXGI_FORMAT_UNKNOWN, 0);
		if (FAILED(hr))
		{
#if defined(_DEBUG)
			if (DisplayDebug())
				fprintf(stderr, "direct3d11: full screen on the %ux%u chain failed: 0x%08x, opening windowed\n",
					(unsigned) chainDesc.Width, (unsigned) chainDesc.Height, (unsigned) hr);
#endif
			desc.bFullscreen = FALSE;
			ReleaseSwapChain();
			return CreateSwapChain();
		}
	}

	if (!BuildRenderTarget())
	{
		ReleaseSwapChain();
		return FALSE;
	}

	fResizePending = 0;
	return TRUE;
}

int Direct3D11Display::RebuildSwapChain()
{
	if (pSwapChain == nullptr)
	{
		return CreateSwapChain();
	}

	pContext->OMSetRenderTargets(0, nullptr, nullptr);
	pContext->Flush();
	if (pRenderTarget != nullptr)
	{
		pRenderTarget->Release();
		pRenderTarget = nullptr;
	}

	const HRESULT hrLeave = pSwapChain->SetFullscreenState(FALSE, nullptr);
#if defined(_DEBUG)
	if (DisplayDebug() && FAILED(hrLeave))
	{
		fprintf(stderr, "direct3d11: the leaving of full screen before the chain rebuild failed: 0x%08x\n",
			(unsigned) hrLeave);
	}
#endif

	int iWidth = 0;
	int iHeight = 0;
	SwapChainSize(&iWidth, &iHeight);
	if (iWidth <= 0 || iHeight <= 0)
	{
#if defined(_DEBUG)
		if (DisplayDebug())
			fprintf(stderr, "direct3d11: rebuild of the %s chain has no size for the %s mode\n",
				(pSwapChain != nullptr) ? "chain" : "missing",
				(desc.bFullscreen != FALSE) ? "full screen" : "windowed");
#endif
		ReleaseSwapChain();
		return FALSE;
	}

	HRESULT hr = pSwapChain->ResizeBuffers(0, static_cast<UINT>(iWidth), static_cast<UINT>(iHeight),
		ciSwapChainFormat, 0);
	if (FAILED(hr))
	{
#if defined(_DEBUG)
		if (DisplayDebug())
			fprintf(stderr, "direct3d11: resize of the chain to the %ux%u %s buffers failed: 0x%08x\n",
				(unsigned) iWidth, (unsigned) iHeight,
				(desc.bFullscreen != FALSE) ? "full screen" : "windowed", (unsigned) hr);
#endif
		ReleaseSwapChain();
		return FALSE;
	}

	if (desc.bFullscreen != 0)
	{
		hr = pSwapChain->SetFullscreenState(TRUE, nullptr);
		if (FAILED(hr))
		{
#if defined(_DEBUG)
			if (DisplayDebug())
				fprintf(stderr, "direct3d11: the %ux%u chain would not enter full screen: 0x%08x\n",
					(unsigned) iWidth, (unsigned) iHeight, (unsigned) hr);
#endif
			ReleaseSwapChain();
			return FALSE;
		}
	}

	if (desc.bFullscreen != FALSE)
	{
		hr = pSwapChain->ResizeBuffers(0, 0, 0, DXGI_FORMAT_UNKNOWN, 0);
		if (FAILED(hr))
		{
#if defined(_DEBUG)
			if (DisplayDebug())
				fprintf(stderr, "direct3d11: the close of the full screen transition of the %ux%u chain failed: 0x%08x\n",
					(unsigned) iWidth, (unsigned) iHeight, (unsigned) hr);
#endif
			ReleaseSwapChain();
			return FALSE;
		}
	}

	if (!BuildRenderTarget())
	{
#if defined(_DEBUG)
		if (DisplayDebug())
			fprintf(stderr, "direct3d11: the render target of the rebuilt %ux%u %s chain failed\n",
				(unsigned) iWidth, (unsigned) iHeight,
				(desc.bFullscreen != FALSE) ? "full screen" : "windowed");
#endif
		ReleaseSwapChain();
		return FALSE;
	}

	fResizePending = 0;
	return TRUE;
}

int Direct3D11Display::CreateOffscreenTarget()
{
	if (pDevice == nullptr)
	{
		return FALSE;
	}

	ReleaseSwapChain();

	int iWidth = 0;
	int iHeight = 0;
	SwapChainSize(&iWidth, &iHeight);
	if (iWidth <= 0 || iHeight <= 0)
	{
		return FALSE;
	}

	D3D11_TEXTURE2D_DESC targetDesc = {};
	targetDesc.Width = static_cast<UINT>(iWidth);
	targetDesc.Height = static_cast<UINT>(iHeight);
	targetDesc.MipLevels = 1;
	targetDesc.ArraySize = 1;
	targetDesc.Format = ciSwapChainFormat;
	targetDesc.SampleDesc.Count = 1;
	targetDesc.Usage = D3D11_USAGE_DEFAULT;
	targetDesc.BindFlags = D3D11_BIND_RENDER_TARGET;
	if (FAILED(pDevice->CreateTexture2D(&targetDesc, nullptr, &pOffscreen)))
	{
		pOffscreen = nullptr;
		return FALSE;
	}

	if (FAILED(pDevice->CreateRenderTargetView(pOffscreen, nullptr, &pRenderTarget)))
	{
		pOffscreen->Release();
		pOffscreen = nullptr;
		return FALSE;
	}

	iSwapChainWidth = iWidth;
	iSwapChainHeight = iHeight;
	fResizePending = 0;
	return TRUE;
}

void Direct3D11Display::ReleaseSwapChain()
{
	if (pRenderTarget != nullptr)
	{
		if (pContext != nullptr)
		{
			pContext->OMSetRenderTargets(0, nullptr, nullptr);
			pContext->Flush();
		}

		pRenderTarget->Release();
		pRenderTarget = nullptr;
	}
	if (pSwapChain != nullptr)
	{
		pSwapChain->SetFullscreenState(FALSE, nullptr);
		pSwapChain->Release();
		pSwapChain = nullptr;
	}
	if (pOffscreen != nullptr)
	{
		pOffscreen->Release();
		pOffscreen = nullptr;
	}

	iSwapChainWidth = 0;
	iSwapChainHeight = 0;
}

int Direct3D11Display::CreateSource()
{
	pvSource = nullptr;
	fLocked = FALSE;
	iPitch = desc.iWidth * BytesOfPixel(desc.format);
	iStretchSourceWidth = desc.iWidth;
	iStretchSourceHeight = desc.iHeight;
	WriteStretchConstants();

	rgSource.assign(static_cast<size_t>(iPitch) * static_cast<size_t>(desc.iHeight), 0);
	pvSource = rgSource.data();
	if (pDevice == nullptr)
	{
		return TRUE;
	}

	if (desc.bGpuSource != FALSE)
	{
		return TRUE;
	}

	D3D11_TEXTURE2D_DESC stagingDesc = {};
	stagingDesc.Width = static_cast<UINT>(desc.iWidth);
	stagingDesc.Height = static_cast<UINT>(desc.iHeight);
	stagingDesc.MipLevels = 1;
	stagingDesc.ArraySize = 1;
	stagingDesc.Format = ciSwapChainFormat;
	stagingDesc.SampleDesc.Count = 1;
	stagingDesc.Usage = D3D11_USAGE_STAGING;
	stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE | D3D11_CPU_ACCESS_READ;
	if (FAILED(pDevice->CreateTexture2D(&stagingDesc, nullptr, &pStaging)))
	{
		return FALSE;
	}

	D3D11_TEXTURE2D_DESC textureDesc = stagingDesc;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	textureDesc.CPUAccessFlags = 0;
	if (FAILED(pDevice->CreateTexture2D(&textureDesc, nullptr, &pTexture)))
	{
		return FALSE;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc = {};
	viewDesc.Format = ciSwapChainFormat;
	viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	viewDesc.Texture2D.MipLevels = 1;
	if (FAILED(pDevice->CreateShaderResourceView(pTexture, &viewDesc, &pTextureView)))
	{
		return FALSE;
	}

	return TRUE;
}

void Direct3D11Display::ReleaseSource()
{
	if (pTextureView != nullptr)
	{
		pTextureView->Release();
		pTextureView = nullptr;
	}
	if (pTexture != nullptr)
	{
		pTexture->Release();
		pTexture = nullptr;
	}
	if (pStaging != nullptr)
	{
		pStaging->Release();
		pStaging = nullptr;
	}
	if (pGpuSourceView != nullptr)
	{
		pGpuSourceView->Release();
		pGpuSourceView = nullptr;
	}
	if (pCaptureStaging != nullptr)
	{
		pCaptureStaging->Release();
		pCaptureStaging = nullptr;
	}

	pGpuSource = nullptr;
	iGpuSourceFormat = 0;
	pvSource = nullptr;
	iPitch = 0;
	fLocked = FALSE;
	rgSource.clear();
}

int Direct3D11Display::CreateGpuSourceView(ID3D11Texture2D* pTexture)
{
	D3D11_TEXTURE2D_DESC textureDesc = {};
	pTexture->GetDesc(&textureDesc);
	if (textureDesc.MipLevels != 1 || textureDesc.ArraySize != 1 || textureDesc.SampleDesc.Count != 1 ||
		(textureDesc.BindFlags & D3D11_BIND_SHADER_RESOURCE) == 0)
	{
		return FALSE;
	}

	int iPath = -1;
	if (textureDesc.Format == DXGI_FORMAT_B8G8R8A8_UNORM || textureDesc.Format == DXGI_FORMAT_R8G8B8A8_UNORM)
	{
		iPath = 0;
	}
	else if (textureDesc.Format == DXGI_FORMAT_R8G8B8A8_UINT)
	{
		iPath = 2;
	}
	if (iPath < 0)
	{
		return FALSE;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc = {};
	viewDesc.Format = textureDesc.Format;
	viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	viewDesc.Texture2D.MipLevels = 1;
	ID3D11ShaderResourceView* pView = nullptr;
	if (FAILED(pDevice->CreateShaderResourceView(pTexture, &viewDesc, &pView)))
	{
		return FALSE;
	}

	if (pGpuSourceView != nullptr)
	{
		pGpuSourceView->Release();
	}
	pGpuSourceView = pView;
	pGpuSource = pTexture;
	iGpuSourceFormat = iPath;
	iStretchSourceWidth = static_cast<int>(textureDesc.Width);
	iStretchSourceHeight = static_cast<int>(textureDesc.Height);
	WriteStretchConstants();

#if defined(_DEBUG)
	D3D11_TEXTURE2D_DESC copyDesc = {};
	if (pCaptureStaging != nullptr)
	{
		pCaptureStaging->GetDesc(&copyDesc);
		if (copyDesc.Width == textureDesc.Width && copyDesc.Height == textureDesc.Height &&
			copyDesc.Format == textureDesc.Format)
		{
			return TRUE;
		}

		pCaptureStaging->Release();
		pCaptureStaging = nullptr;
	}

	copyDesc = textureDesc;
	copyDesc.BindFlags = 0;
	copyDesc.Usage = D3D11_USAGE_STAGING;
	copyDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	if (FAILED(pDevice->CreateTexture2D(&copyDesc, nullptr, &pCaptureStaging)))
	{
		return FALSE;
	}
#endif

	return TRUE;
}

int Direct3D11Display::SetGpuSource(ID3D11Texture2D* pTexture)
{
	if (fOpen == FALSE || desc.bGpuSource == FALSE || pTexture == nullptr || pDevice == nullptr)
	{
		return FALSE;
	}

	return CreateGpuSourceView(pTexture);
}

int Direct3D11Display::PresentDevice()
{
	UpdateCursorVisibility();

	if (pDevice == nullptr || pContext == nullptr || pRenderTarget == nullptr)
	{
		return FALSE;
	}
	if (desc.bGpuSource != FALSE)
	{
		if (pGpuSourceView == nullptr)
		{
			return FALSE;
		}
	}
	else if (pStaging == nullptr || pTexture == nullptr || pvSource == nullptr)
	{
		return FALSE;
	}

#if defined(PERFORMANCE_TEST)
	PresentProfileStep tPresentTotal(&presentProfile.fTotalMs);
	++presentProfile.dwPresentCount;
	long long qwStep = PresentProfileNow();
#endif

	if (fResizePending != FALSE && desc.bFullscreen == FALSE && fFullscreenSwitchRunning == 0)
	{
#if defined(PERFORMANCE_TEST)
		PresentProfileStep tResize(&presentProfile.fResizeMs);
#endif
		fResizePending = FALSE;
		RebuildSwapChain();
		if (pRenderTarget == nullptr)
		{
			return FALSE;
		}
	}
	else if (desc.bFullscreen == FALSE && fHeadless == FALSE)
	{
		RECT client = {};
		int iClientWidth = 0;
		int iClientHeight = 0;
		if (window != nullptr && GetClientRect(window, &client))
		{
			iClientWidth = static_cast<int>(client.right - client.left);
			iClientHeight = static_cast<int>(client.bottom - client.top);
		}
		if (iClientWidth > 0 && iClientHeight > 0
			&& (iClientWidth != iSwapChainWidth || iClientHeight != iSwapChainHeight)
			&& fFullscreenSwitchRunning == 0)
		{
#if defined(PERFORMANCE_TEST)
			PresentProfileStep tResize(&presentProfile.fResizeMs);
#endif
			RebuildSwapChain();
			if (pRenderTarget == nullptr)
			{
				return FALSE;
			}
		}
	}

	if (desc.bGpuSource == FALSE)
	{
		if (pfnFill != nullptr)
		{
#if defined(PERFORMANCE_TEST)
			PresentProfileStep tFill(&presentProfile.fFillMs);
#endif
			int fOwnLock = FALSE;
			if (fLocked == FALSE)
			{
				if (LockSource(reinterpret_cast<void**>(&pvSource), &iPitch) == 0)
				{
					return FALSE;
				}

				fOwnLock = TRUE;
			}

			pfnFill(pvSource, iPitch, pvFillContext);

			if (fOwnLock != FALSE)
			{
				UnlockSource();
			}
		}

#if defined(PERFORMANCE_TEST)
		qwStep = PresentProfileNow();
#endif

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		if (FAILED(pContext->Map(pStaging, 0, D3D11_MAP_WRITE, 0, &mapped)))
		{
			return FALSE;
		}

		PushSource(desc.format, pvSource, iPitch, static_cast<unsigned char*>(mapped.pData),
			static_cast<int>(mapped.RowPitch), desc.iWidth, desc.iHeight);
		pContext->Unmap(pStaging, 0);

#if defined(PERFORMANCE_TEST)
		presentProfile.fPushSourceMs += PresentProfileElapsedMs(qwStep);
		qwStep = PresentProfileNow();
#endif

		pContext->CopyResource(pTexture, pStaging);

#if defined(PERFORMANCE_TEST)
		presentProfile.fCopyStretchMs += PresentProfileElapsedMs(qwStep);
		qwStep = PresentProfileNow();
#endif
	}

	int areaWidth = iSwapChainWidth;
	int areaHeight = iSwapChainHeight;
	if (areaWidth <= 0 || areaHeight <= 0)
	{
		return FALSE;
	}
	int destWidth = areaWidth;
	int destHeight = destWidth * ciScreenAspectHeight / ciScreenAspectWidth;
	if (destHeight > areaHeight)
	{
		destHeight = areaHeight;
		destWidth = areaHeight * ciScreenAspectWidth / ciScreenAspectHeight;
	}

	int left = (areaWidth - destWidth) / 2;
	int top = (areaHeight - destHeight) / 2;
	D3D11_VIEWPORT viewport;
	viewport.TopLeftX = static_cast<float>(left);
	viewport.TopLeftY = static_cast<float>(top);
	viewport.Width = static_cast<float>(destWidth);
	viewport.Height = static_cast<float>(destHeight);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	const float rgBackground[4] = {
		static_cast<float>((dwBackgroundColor >> 16) & 0xFFu) / 255.0f,
		static_cast<float>((dwBackgroundColor >> 8) & 0xFFu) / 255.0f,
		static_cast<float>(dwBackgroundColor & 0xFFu) / 255.0f,
		0.0f };
	pContext->ClearRenderTargetView(pRenderTarget, rgBackground);

#if defined(PERFORMANCE_TEST)
	presentProfile.fClearBackBufferMs += PresentProfileElapsedMs(qwStep);
	qwStep = PresentProfileNow();
#endif

	pContext->OMSetRenderTargets(1, &pRenderTarget, nullptr);
	pContext->RSSetViewports(1, &viewport);

	const UINT stride = sizeof(StretchVertex);
	const UINT offset = 0;
	pContext->IASetVertexBuffers(0, 1, &pVertexBuffer, &stride, &offset);
	pContext->IASetInputLayout(pInputLayout);
	pContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ID3D11ShaderResourceView* pSourceView = (desc.bGpuSource != FALSE) ? pGpuSourceView : pTextureView;
	ID3D11PixelShader* pSourceShader = rgPixelShader[iGpuSourceFormat];
	pContext->PSSetShaderResources(0, 1, &pSourceView);
	pContext->PSSetSamplers(0, 1, &pSampler);
	pContext->PSSetConstantBuffers(0, 1, &pGammaBuffer);
	pContext->PSSetShader(pSourceShader, nullptr, 0);
	pContext->VSSetShader(pVertexShader, nullptr, 0);
	pContext->RSSetState(pRasterizer);
	pContext->Draw(3, 0);

#if defined(PERFORMANCE_TEST)
	presentProfile.fStretchDrawMs += PresentProfileElapsedMs(qwStep);
	qwStep = PresentProfileNow();
#endif

	if (pSwapChain != nullptr)
	{
		pSwapChain->Present(1, 0);
	}

#if defined(PERFORMANCE_TEST)
	presentProfile.fSwapChainMs += PresentProfileElapsedMs(qwStep);
#endif

	return TRUE;
}

#if defined(PERFORMANCE_TEST)
void Direct3D11Display::ReadPresentProfile(Direct3D11PresentProfile* ptrProfile)
{
	if (ptrProfile == nullptr)
	{
		return;
	}

	*ptrProfile = presentProfile;
	memset(&presentProfile, 0, sizeof(presentProfile));
}
#endif

int Direct3D11Display::StartScanOutThread()
{
	fStop = FALSE;
	fInitFailed = FALSE;
	readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (readyEvent == nullptr || stopEvent == nullptr)
	{
		fInitFailed = TRUE;
		return FALSE;
	}

	thread = CreateThread(nullptr, 0, ScanOutThreadProc, this, 0, nullptr);
	if (thread == nullptr)
	{
		fInitFailed = TRUE;
		return FALSE;
	}

	if (WaitForSingleObject(readyEvent, 10000) == WAIT_TIMEOUT)
	{
		fInitFailed = TRUE;
		return FALSE;
	}

	return fInitFailed != FALSE ? FALSE : TRUE;
}

void Direct3D11Display::StopScanOutThread()
{
	if (thread == nullptr)
	{
		return;
	}

	fStop = TRUE;
	PostThreadMessageW(GetThreadId(thread), WM_QUIT, 0, 0);
	WaitForSingleObject(stopEvent, 10000);
	CloseHandle(thread);
	thread = nullptr;

	if (readyEvent != nullptr)
	{
		CloseHandle(readyEvent);
		readyEvent = nullptr;
	}
	if (stopEvent != nullptr)
	{
		CloseHandle(stopEvent);
		stopEvent = nullptr;
	}
}

unsigned long WINAPI Direct3D11Display::ScanOutThreadProc(void* pParameter)
{
	Direct3D11Display* pDisplay = static_cast<Direct3D11Display*>(pParameter);

	if (!pDisplay->OpenInternal())
	{
		pDisplay->fInitFailed = TRUE;
		SetEvent(pDisplay->readyEvent);
		return FALSE;
	}

	SetEvent(pDisplay->readyEvent);

	MSG message = {};
	while (true)
	{
		while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
		{
			if (message.message == WM_QUIT)
			{
				pDisplay->fStop = TRUE;
				break;
			}

			TranslateMessage(&message);
			DispatchMessageW(&message);
		}

		if (pDisplay->fStop != FALSE)
		{
			break;
		}

		pDisplay->PollFullscreenKey();
		pDisplay->ApplyPendingFullscreen();

		if (pDisplay->fHeadless != FALSE)
		{
			pDisplay->PresentDevice();
			if (pDisplay->fPresentRequest != 0)
			{
				pDisplay->fPresentRequest = 0;
			}

			Sleep(1);
			continue;
		}

		pDisplay->PresentDevice();
		if (pDisplay->fPresentRequest != 0)
		{
			pDisplay->fPresentRequest = 0;
		}
	}

	pDisplay->fOpen = FALSE;
	pDisplay->CloseInternal();
	SetEvent(pDisplay->stopEvent);
	return FALSE;
}

#if defined(_DEBUG)
int Direct3D11Display::Capture(const wchar_t* strFolder)
{
	if (fOpen == FALSE)
	{
		return FALSE;
	}

	strCaptureFolder = (strFolder != nullptr) ? strFolder : ciDefaultCaptureFolder;

	if (desc.bScanOutThread != 0 && window != nullptr)
	{
		fCaptureRequest = fCaptureRequest + 1;
		PostMessageW(window, DIRECT3D11_WM_CAPTURE, 0, 0);
		while (fCaptureDone < fCaptureRequest)
		{
			Sleep(1);
		}

		return TRUE;
	}

	wchar_t strPath[512] = {};
	swprintf_s(strPath, L"%sd3d11_%06d.png", strCaptureFolder.c_str(), iCaptureNumber);
	if (WriteCapturePng(strPath) == 0)
	{
		return FALSE;
	}

	iCaptureNumber = iCaptureNumber + 1;
	return TRUE;
}

int Direct3D11Display::WriteCapturePng(const wchar_t* strPath) const
{
	if (desc.bGpuSource != FALSE)
	{
		if (pGpuSource == nullptr || pCaptureStaging == nullptr || pContext == nullptr)
		{
			return FALSE;
		}

		pContext->CopyResource(pCaptureStaging, pGpuSource);
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		if (FAILED(pContext->Map(pCaptureStaging, 0, D3D11_MAP_READ, 0, &mapped)))
		{
			return FALSE;
		}

		D3D11_TEXTURE2D_DESC sourceDesc = {};
		pGpuSource->GetDesc(&sourceDesc);
		const int fRedFirst = (sourceDesc.Format == DXGI_FORMAT_R8G8B8A8_UINT ||
			sourceDesc.Format == DXGI_FORMAT_R8G8B8A8_UNORM) ? 1 : 0;
		const int iWritten = WritePngFile(strPath, static_cast<const unsigned char*>(mapped.pData),
			static_cast<int>(mapped.RowPitch), static_cast<int>(sourceDesc.Width),
			static_cast<int>(sourceDesc.Height), Direct3D11Format_A8R8G8B8, fRedFirst);
		pContext->Unmap(pCaptureStaging, 0);
		return iWritten;
	}

	if (pvSource == nullptr)
	{
		return FALSE;
	}

	return WritePngFile(strPath, pvSource, iPitch, desc.iWidth, desc.iHeight, desc.format, 0);
}

int Direct3D11Display::ReadScanOutPixels(unsigned char* pbPixels, int iMaxBytes, int* piWidth, int* piHeight, int* piPitch) const
{
	if (pbPixels == nullptr || piWidth == nullptr || piHeight == nullptr || piPitch == nullptr ||
		pDevice == nullptr || pContext == nullptr || pRenderTarget == nullptr)
	{
		return FALSE;
	}

	ID3D11Resource* pResource = nullptr;
	pRenderTarget->GetResource(&pResource);
	if (pResource == nullptr)
	{
		return FALSE;
	}

	ID3D11Texture2D* pTarget = nullptr;
	if (FAILED(pResource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&pTarget))) ||
		pTarget == nullptr)
	{
		pResource->Release();
		return FALSE;
	}

	D3D11_TEXTURE2D_DESC targetDesc = {};
	pTarget->GetDesc(&targetDesc);
	const int iBytesPerPixel = 4;
	const int iBytes = static_cast<int>(static_cast<size_t>(targetDesc.Width) * static_cast<size_t>(targetDesc.Height) * iBytesPerPixel);
	if (iBytes > iMaxBytes)
	{
		pTarget->Release();
		pResource->Release();
		return FALSE;
	}

	D3D11_TEXTURE2D_DESC copyDesc = targetDesc;
	copyDesc.BindFlags = 0;
	copyDesc.Usage = D3D11_USAGE_STAGING;
	copyDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	ID3D11Texture2D* pCopy = nullptr;
	if (FAILED(pDevice->CreateTexture2D(&copyDesc, nullptr, &pCopy)) || pCopy == nullptr)
	{
		pTarget->Release();
		pResource->Release();
		return FALSE;
	}

	pContext->CopyResource(pCopy, pTarget);
	D3D11_MAPPED_SUBRESOURCE mapped = {};
	if (FAILED(pContext->Map(pCopy, 0, D3D11_MAP_READ, 0, &mapped)))
	{
		pCopy->Release();
		pTarget->Release();
		pResource->Release();
		return FALSE;
	}

	const unsigned char* pbSource = static_cast<const unsigned char*>(mapped.pData);
	const int iWidth = static_cast<int>(targetDesc.Width);
	const int iHeight = static_cast<int>(targetDesc.Height);
	for (int y = 0; y < iHeight; y = y + 1)
	{
		memcpy(pbPixels + static_cast<size_t>(y) * static_cast<size_t>(iWidth * iBytesPerPixel),
			pbSource + static_cast<size_t>(y) * mapped.RowPitch, static_cast<size_t>(iWidth) * iBytesPerPixel);
	}

	pContext->Unmap(pCopy, 0);
	pCopy->Release();
	pTarget->Release();
	pResource->Release();

	*piWidth = iWidth;
	*piHeight = iHeight;
	*piPitch = static_cast<int>(mapped.RowPitch);
	return TRUE;
}
#endif


int Direct3D11_Open(const struct Direct3D11DisplayDesc* desc)
{
	return Direct3D11Display::Default().Open(desc);
}

void Direct3D11_Close()
{
	Direct3D11Display::Default().Close();
}

int Direct3D11_IsOpen()
{
	return Direct3D11Display::Default().IsOpen();
}

void Direct3D11_SetTitle(const wchar_t* strTitle)
{
	Direct3D11Display::Default().SetTitle(strTitle);
}

int Direct3D11_GetWidth()
{
	return Direct3D11Display::Default().GetWidth();
}

int Direct3D11_GetHeight()
{
	return Direct3D11Display::Default().GetHeight();
}

int Direct3D11_GetPitch()
{
	return Direct3D11Display::Default().GetPitch();
}

int Direct3D11_SetMode(int iWidth, int iHeight, enum Direct3D11Format format)
{
	return Direct3D11Display::Default().SetMode(iWidth, iHeight, format);
}

int Direct3D11_LockSource(void** ppvPixels, int* piPitch)
{
	return Direct3D11Display::Default().LockSource(ppvPixels, piPitch);
}

void Direct3D11_FillSource(unsigned int dwColor)
{
	Direct3D11Display::Default().FillSource(dwColor);
}

void Direct3D11_UnlockSource()
{
	Direct3D11Display::Default().UnlockSource();
}

int Direct3D11_IsSourceLocked()
{
	return Direct3D11Display::Default().IsSourceLocked();
}

int Direct3D11_SetGpuSource(void* pTexture)
{
	return Direct3D11Display::Default().SetGpuSource(static_cast<ID3D11Texture2D*>(pTexture));
}

void Direct3D11_Present()
{
	Direct3D11Display::Default().Present();
}

int Direct3D11_PumpMessages()
{
	return Direct3D11Display::Default().PumpMessages();
}

int Direct3D11_SetFullscreen(int bFullscreen)
{
	return Direct3D11Display::Default().SetFullscreen(bFullscreen);
}

int Direct3D11_IsFullscreen()
{
	return Direct3D11Display::Default().IsFullscreen();
}

void Direct3D11_ToggleFullscreen()
{
	Direct3D11Display::Default().ToggleFullscreen();
}

void Direct3D11_SetHeadless(int bHeadless)
{
	Direct3D11Display::SetHeadless(bHeadless);
}

int Direct3D11_IsHeadless()
{
	return Direct3D11Display::IsHeadless();
}

void Direct3D11_SetHeadlessHardware(int bHardware)
{
	Direct3D11Display::SetHeadlessHardware(bHardware);
}

int Direct3D11_IsHeadlessHardware(void)
{
	return Direct3D11Display::IsHeadlessHardware();
}

void Direct3D11_SetScanOutGamma(float fGamma)
{
	Direct3D11Display::Default().SetScanOutGamma(fGamma);
}

void Direct3D11_SetBackgroundColor(unsigned int dwColor)
{
	Direct3D11Display::Default().SetBackgroundColor(dwColor);
}

unsigned int Direct3D11_GetBackgroundColor()
{
	return Direct3D11Display::Default().GetBackgroundColor();
}

#if defined(_DEBUG)
int Direct3D11_Capture(const wchar_t* strFolder)
{
	return Direct3D11Display::Default().Capture(strFolder);
}
#endif
