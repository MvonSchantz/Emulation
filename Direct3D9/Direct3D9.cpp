#include "pch.h"
#include "framework.h"
#include "Direct3D9Emulation.h"

#include <d3d9.h>
#include <string.h>
#include <wchar.h>

#ifdef _DEBUG
#include <stdio.h>
#include <setjmp.h>
#include "png.h"
#endif

#pragma comment(lib, "d3d9.lib")

namespace
{
	const wchar_t* const ciWindowClassName = L"Direct3D9EmulationDisplay";
	bool g_windowClassRegistered = false;

	const LPARAM ciKeyMessageAltDown = ((LPARAM) KF_ALTDOWN) << 16;
	const LPARAM ciKeyMessageMenuMode = ((LPARAM) KF_MENUMODE) << 16;

	int g_fHeadless = 0;

	const wchar_t* const ciDefaultTitle = L"Emulated display";
	const wchar_t* const ciDefaultCaptureFolder = L".\\";
	constexpr int ciScreenAspectWidth = 4;
	constexpr int ciScreenAspectHeight = 3;

	D3DFORMAT FormatOf(enum Direct3D9Format format)
	{
		switch (format)
		{
		case Direct3D9Format_X8R8G8B8:
			return D3DFMT_X8R8G8B8;
		case Direct3D9Format_R5G6B5:
			return D3DFMT_R5G6B5;
		case Direct3D9Format_A1R5G5B5:
			return D3DFMT_A1R5G5B5;
		case Direct3D9Format_A8R8G8B8:
			return D3DFMT_A8R8G8B8;
		}
		return D3DFMT_A8R8G8B8;
	}

	int IsShortFormat(enum Direct3D9Format format)
	{
		return (format == Direct3D9Format_R5G6B5) || (format == Direct3D9Format_A1R5G5B5);
	}

	int BytesOfPixel(enum Direct3D9Format format)
	{
		return IsShortFormat(format) != 0 ? 2 : 4;
	}

	unsigned int ColorOf(enum Direct3D9Format format, unsigned int dwColor)
	{
		unsigned int red = (dwColor >> 16) & 0xFF;
		unsigned int green = (dwColor >> 8) & 0xFF;
		unsigned int blue = dwColor & 0xFF;
		if (format == Direct3D9Format_R5G6B5)
		{
			return ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3);
		}

		if (format == Direct3D9Format_A1R5G5B5)
		{
			return 0x8000 | ((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3);
		}

		return dwColor;
	}

	void FillPresentParameters(D3DPRESENT_PARAMETERS* pParams, HWND window, int bFullscreen,
		int iBackBufferWidth, int iBackBufferHeight, const D3DDISPLAYMODE* pMode)
	{
		memset(pParams, 0, sizeof(*pParams));
		pParams->hDeviceWindow = window;
		pParams->Windowed = (bFullscreen != 0) ? FALSE : TRUE;
		pParams->SwapEffect = (bFullscreen != 0) ? D3DSWAPEFFECT_DISCARD : D3DSWAPEFFECT_COPY;
		pParams->BackBufferCount = 1;
		pParams->PresentationInterval = D3DPRESENT_INTERVAL_ONE;
		if (bFullscreen != 0)
		{
			pParams->BackBufferWidth = static_cast<UINT>(pMode->Width);
			pParams->BackBufferHeight = static_cast<UINT>(pMode->Height);
			pParams->BackBufferFormat = pMode->Format;
		}
		else
		{
			pParams->BackBufferWidth = static_cast<UINT>(iBackBufferWidth);
			pParams->BackBufferHeight = static_cast<UINT>(iBackBufferHeight);
			pParams->BackBufferFormat = D3DFMT_UNKNOWN;
		}
	}

#ifdef _DEBUG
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
#endif
}

Direct3D9Display::Direct3D9Display()
{
	memset(&desc, 0, sizeof(desc));
	fOpen = 0;
	fHeadless = 0;
	window = nullptr;
	pDirect3D9 = nullptr;
	pDevice = nullptr;
	pStaging = nullptr;
	pTexture = nullptr;
	pTextureSurface = nullptr;
	pStretch32 = nullptr;
	pStretch32Surface = nullptr;
	pBlack = nullptr;
	pBlackSurface = nullptr;
	dwBackBufferFormat = 0;
	iBackBufferWidth = 0;
	iBackBufferHeight = 0;
	fResizePending = 0;
	pvSource = nullptr;
	iPitch = 0;
	fLocked = 0;
	pfnFill = nullptr;
	pvFillContext = nullptr;
	thread = nullptr;
	readyEvent = nullptr;
	stopEvent = nullptr;
	fStop = 0;
	fInitFailed = 0;
	fPresentRequest = 0;
	fCaptureRequest = 0;
	fCaptureDone = 0;
	iCaptureNumber = 0;
}

Direct3D9Display::~Direct3D9Display()
{
	Close();
}

Direct3D9Display& Direct3D9Display::Default()
{
	static Direct3D9Display display;
	return display;
}

void Direct3D9Display::SetHeadless(int bHeadless)
{
	g_fHeadless = (bHeadless != 0) ? 1 : 0;
}

int Direct3D9Display::IsHeadless()
{
	return g_fHeadless;
}

int Direct3D9Display::Open(const struct Direct3D9DisplayDesc* pDesc)
{
	if (pDesc == nullptr)
	{
		return 0;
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

	fHeadless = (desc.bHeadless != 0 || g_fHeadless != 0) ? 1 : 0;
	desc.bHeadless = fHeadless;

	if (desc.bScanOutThread != 0)
	{
		return StartScanOutThread();
	}

	return OpenInternal();
}

void Direct3D9Display::Close()
{
	if (thread != nullptr)
	{
		StopScanOutThread();
		return;
	}

	CloseInternal();
}

int Direct3D9Display::IsOpen() const
{
	return fOpen != 0 ? 1 : 0;
}

HWND Direct3D9Display::GetWindowHandle() const
{
	return window;
}

void Direct3D9Display::SetTitle(const wchar_t* strTitle)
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

int Direct3D9Display::GetWidth() const
{
	return desc.iWidth;
}

int Direct3D9Display::GetHeight() const
{
	return desc.iHeight;
}

int Direct3D9Display::GetPitch() const
{
	return iPitch;
}

enum Direct3D9Format Direct3D9Display::GetFormat() const
{
	return desc.format;
}

int Direct3D9Display::SetMode(int iWidth, int iHeight, enum Direct3D9Format format)
{
	if (iWidth <= 0 || iHeight <= 0)
	{
		return 0;
	}

	desc.iWidth = iWidth;
	desc.iHeight = iHeight;
	desc.format = format;

	if (fOpen == 0)
	{
		return 1;
	}

	ReleaseSource();
	if (CreateSource())
	{
		return 1;
	}

	Close();
	return 0;
}

int Direct3D9Display::LockSource(void** ppvPixels, int* piPitch)
{
	if (ppvPixels == nullptr || piPitch == nullptr || fOpen == 0)
	{
		return 0;
	}

	if (pStaging != nullptr)
	{
		D3DLOCKED_RECT locked = {};
		if (FAILED(pStaging->LockRect(&locked, nullptr, 0)))
		{
			return 0;
		}

		pvSource = static_cast<unsigned char*>(locked.pBits);
		iPitch = (int)locked.Pitch;
	}

	if (pvSource == nullptr)
	{
		return 0;
	}

	fLocked = 1;
	*ppvPixels = pvSource;
	*piPitch = iPitch;
	return 1;
}

void Direct3D9Display::FillSource(unsigned int dwColor)
{
	if (fOpen == 0)
	{
		return;
	}

	int fOwnLock = 0;
	if (fLocked == 0)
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

void Direct3D9Display::UnlockSource()
{
	if (pStaging != nullptr && fLocked != 0)
	{
		pStaging->UnlockRect();
	}

	fLocked = 0;
}

int Direct3D9Display::IsSourceLocked() const
{
	return fLocked;
}

void Direct3D9Display::SetFillCallback(PFN_DIRECT3D9_FILL pfnFill, void* pvContext)
{
	this->pfnFill = pfnFill;
	this->pvFillContext = pvContext;
}

void Direct3D9Display::Present()
{
	if (fOpen == 0 || fHeadless != 0)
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

	PresentDevice();
}

int Direct3D9Display::PumpMessages()
{
	if (fOpen == 0)
	{
		return 0;
	}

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

int Direct3D9Display::SetFullscreen(int bFullscreen)
{
	int bWanted = (bFullscreen != 0) ? 1 : 0;
	if (fHeadless != 0 || window == nullptr || pDirect3D9 == nullptr)
	{
		return 0;
	}

	if (bWanted == desc.bFullscreen)
	{
		return 1;
	}

	desc.bFullscreen = bWanted;
	if (!CreateDevice())
	{
		desc.bFullscreen = !bWanted;
		if (!CreateDevice())
		{
			return 0;
		}
	}

	return 1;
}

int Direct3D9Display::IsFullscreen() const
{
	return desc.bFullscreen != 0 ? 1 : 0;
}

void Direct3D9Display::ToggleFullscreen()
{
	SetFullscreen(desc.bFullscreen == 0);
}

int Direct3D9Display::RegisterWindowClass(HINSTANCE hInstance)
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

Direct3D9Display* Direct3D9Display::DisplayFromWindow(HWND window)
{
	return reinterpret_cast<Direct3D9Display*>(GetWindowLongPtrW(window, GWLP_USERDATA));
}

LRESULT CALLBACK Direct3D9Display::WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (message == WM_CREATE)
	{
		CREATESTRUCTW* pCreate = reinterpret_cast<CREATESTRUCTW*>(lParam);
		SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pCreate->lpCreateParams));
		return 0;
	}

	Direct3D9Display* pDisplay = DisplayFromWindow(window);
	if (pDisplay == nullptr)
	{
		return DefWindowProcW(window, message, wParam, lParam);
	}

	if (message == WM_DESTROY)
	{
		pDisplay->fOpen = 0;
		pDisplay->fStop = 1;
		PostQuitMessage(0);
		return 0;
	}

	if ((wParam == VK_RETURN) && (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) &&
		((lParam & ciKeyMessageMenuMode) == 0) &&
		((lParam & ciKeyMessageAltDown) != 0 || (GetKeyState(VK_MENU) & 0x8000) != 0))
	{
		pDisplay->ToggleFullscreen();
		return 0;
	}

	if (message == WM_SIZE)
	{
		if (pDisplay->desc.bFullscreen == 0 && pDisplay->pDevice != nullptr)
		{
			pDisplay->fResizePending = 1;
			if (pDisplay->RebuildDevice() != 0 && wParam != SIZE_MINIMIZED)
			{
				pDisplay->PresentDevice();
			}
		}

		return 0;
	}

	if (message == WM_ERASEBKGND)
	{
		return 1;
	}

	if (message == WM_PAINT)
	{
		PAINTSTRUCT paint = {};
		BeginPaint(window, &paint);
		EndPaint(window, &paint);
		return 0;
	}

#ifdef _DEBUG
	if (message == DIRECT3D9_WM_CAPTURE)
	{
		wchar_t strPath[512] = {};
		swprintf_s(strPath, L"%sd3d9_%06d.png", pDisplay->strCaptureFolder.c_str(), pDisplay->iCaptureNumber);
		if (pDisplay->WriteCapturePng(strPath) != 0)
		{
			pDisplay->iCaptureNumber = pDisplay->iCaptureNumber + 1;
		}

		pDisplay->fCaptureDone = pDisplay->fCaptureRequest;
		return 0;
	}
#endif

	return DefWindowProcW(window, message, wParam, lParam);
}

int Direct3D9Display::OpenInternal()
{
	fInitFailed = 0;

	if (fHeadless != 0)
	{
		if (!CreateSource())
		{
			fInitFailed = 1;
			return 0;
		}

		fOpen = 1;
		return 1;
	}

	if (!RegisterWindowClass(desc.hInstance))
	{
		fInitFailed = 1;
		return 0;
	}

	RECT frame = { 0, 0, desc.iWindowWidth, desc.iWindowHeight };
	DWORD style = WS_OVERLAPPEDWINDOW;
	AdjustWindowRect(&frame, style, FALSE);
	window = CreateWindowExW(0, ciWindowClassName, desc.strTitle, style, CW_USEDEFAULT, CW_USEDEFAULT,
		frame.right - frame.left, frame.bottom - frame.top, nullptr, nullptr, desc.hInstance, this);
	if (window == nullptr)
	{
		fInitFailed = 1;
		return 0;
	}

	if (FAILED(Direct3DCreate9Ex(D3D_SDK_VERSION, &pDirect3D9)))
	{
		fInitFailed = 1;
		return 0;
	}

	if (!CreateDevice())
	{
		fInitFailed = 1;
		return 0;
	}

	ShowWindow(window, SW_SHOW);
	UpdateWindow(window);
	fOpen = 1;
	return 1;
}

void Direct3D9Display::CloseInternal()
{
	ReleaseDevice();
	ReleaseSource();
	if (window != nullptr)
	{
		DestroyWindow(window);
		window = nullptr;
	}
	if (pDirect3D9 != nullptr)
	{
		pDirect3D9->Release();
		pDirect3D9 = nullptr;
	}

	fOpen = 0;
}

int Direct3D9Display::CreateDevice()
{
	ReleaseDevice();
	if (pDirect3D9 == nullptr)
	{
		return 0;
	}

	D3DDISPLAYMODE mode = {};
	if (FAILED(pDirect3D9->GetAdapterDisplayMode(static_cast<UINT>(desc.iDisplay), &mode)))
	{
		return 0;
	}

	D3DPRESENT_PARAMETERS params = {};
	FillPresentParameters(&params, window, desc.bFullscreen, 0, 0, &mode);

	DWORD flags = D3DCREATE_FPU_PRESERVE | D3DCREATE_HARDWARE_VERTEXPROCESSING;
	if (FAILED(pDirect3D9->CreateDeviceEx(static_cast<UINT>(desc.iDisplay), D3DDEVTYPE_HAL, window, flags, &params, nullptr, &pDevice)))
	{
		return 0;
	}

	if (!BuildDeviceResources())
	{
		ReleaseDevice();
		return 0;
	}

	return CreateSource();
}

int Direct3D9Display::BuildDeviceResources()
{
	IDirect3DSurface9* pBackBuffer = nullptr;
	if (FAILED(pDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer)))
	{
		return 0;
	}

	D3DSURFACE_DESC backDesc = {};
	pBackBuffer->GetDesc(&backDesc);
	pBackBuffer->Release();
	dwBackBufferFormat = static_cast<unsigned long>(backDesc.Format);
	iBackBufferWidth = static_cast<int>(backDesc.Width);
	iBackBufferHeight = static_cast<int>(backDesc.Height);

	if (FAILED(pDevice->CreateTexture(1, 1, 1, D3DUSAGE_DYNAMIC, static_cast<D3DFORMAT>(dwBackBufferFormat), D3DPOOL_DEFAULT, &pBlack, nullptr)))
	{
		return 0;
	}

	D3DLOCKED_RECT blackRect = {};
	if (SUCCEEDED(pBlack->LockRect(0, &blackRect, nullptr, 0)))
	{
		memset(blackRect.pBits, 0, 4);
		pBlack->UnlockRect(0);
	}

	if (FAILED(pBlack->GetSurfaceLevel(0, &pBlackSurface)))
	{
		return 0;
	}

	return CreateStretchSources();
}

void Direct3D9Display::ReleaseDevice()
{
	ReleaseSource();

	if (pBlackSurface != nullptr)
	{
		pBlackSurface->Release();
		pBlackSurface = nullptr;
	}
	if (pBlack != nullptr)
	{
		pBlack->Release();
		pBlack = nullptr;
	}
	if (pDevice != nullptr)
	{
		pDevice->Release();
		pDevice = nullptr;
	}
}

int Direct3D9Display::CreateSource()
{
	pvSource = nullptr;
	fLocked = 0;
	iPitch = desc.iWidth * BytesOfPixel(desc.format);

	if (fHeadless != 0 || pDevice == nullptr)
	{
		rgSource.assign(static_cast<size_t>(iPitch) * static_cast<size_t>(desc.iHeight), 0);
		pvSource = rgSource.data();
		return 1;
	}

	if (pStaging == nullptr &&
		FAILED(pDevice->CreateOffscreenPlainSurface(static_cast<UINT>(desc.iWidth), static_cast<UINT>(desc.iHeight), FormatOf(desc.format),
			D3DPOOL_SYSTEMMEM, &pStaging, nullptr)))
	{
		return 0;
	}

	return CreateStretchSources();
}

int Direct3D9Display::CreateStretchSources()
{
	if (pDevice == nullptr)
	{
		return 0;
	}

	if (pTexture == nullptr)
	{
		if (FAILED(pDevice->CreateTexture(static_cast<UINT>(desc.iWidth), static_cast<UINT>(desc.iHeight), 1, D3DUSAGE_DYNAMIC, FormatOf(desc.format),
			D3DPOOL_DEFAULT, &pTexture, nullptr)))
		{
			return 0;
		}

		if (FAILED(pTexture->GetSurfaceLevel(0, &pTextureSurface)))
		{
			return 0;
		}
	}

	if (IsShortFormat(desc.format) != 0 && pStretch32 == nullptr)
	{
		if (FAILED(pDevice->CreateTexture(static_cast<UINT>(desc.iWidth), static_cast<UINT>(desc.iHeight), 1, D3DUSAGE_DYNAMIC,
			static_cast<D3DFORMAT>(dwBackBufferFormat), D3DPOOL_DEFAULT, &pStretch32, nullptr)))
		{
			return 0;
		}

		if (FAILED(pStretch32->GetSurfaceLevel(0, &pStretch32Surface)))
		{
			return 0;
		}
	}

	return 1;
}

void Direct3D9Display::ReleaseSource()
{
	if (pStretch32Surface != nullptr)
	{
		pStretch32Surface->Release();
		pStretch32Surface = nullptr;
	}
	if (pStretch32 != nullptr)
	{
		pStretch32->Release();
		pStretch32 = nullptr;
	}
	if (pTextureSurface != nullptr)
	{
		pTextureSurface->Release();
		pTextureSurface = nullptr;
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

	pvSource = nullptr;
	iPitch = 0;
	fLocked = 0;
	rgSource.clear();
}

int Direct3D9Display::PresentDevice()
{
	if (pDevice == nullptr || pStaging == nullptr || pTexture == nullptr)
	{
		return 0;
	}

	if (desc.bFullscreen == 0)
	{
		int iClientWidth = 0;
		int iClientHeight = 0;
		ClientSize(&iClientWidth, &iClientHeight);
		if (fResizePending != 0
			|| (iClientWidth > 0 && iClientHeight > 0
				&& (iClientWidth != iBackBufferWidth || iClientHeight != iBackBufferHeight)))
		{
			if (!RebuildDevice())
			{
				return 0;
			}
		}
	}

	if (pfnFill != nullptr)
	{
		int fOwnLock = 0;
		if (fLocked == 0)
		{
			if (LockSource(reinterpret_cast<void**>(&pvSource), &iPitch) == 0)
			{
				return 0;
			}

			fOwnLock = 1;
		}

		pfnFill(pvSource, iPitch, pvFillContext);

		if (fOwnLock != 0)
		{
			UnlockSource();
		}
	}

	constexpr POINT origin = { 0, 0 };
	if (FAILED(pDevice->UpdateSurface(pStaging, nullptr, pTextureSurface, &origin)))
	{
		return 0;
	}

	IDirect3DSurface9* pBackBuffer = nullptr;
	if (FAILED(pDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer)))
	{
		return 0;
	}

	D3DSURFACE_DESC backDesc = {};
	pBackBuffer->GetDesc(&backDesc);

	RECT dest;
	int areaWidth = static_cast<int>(backDesc.Width);
	int areaHeight = static_cast<int>(backDesc.Height);
	int destWidth = areaWidth;
	int destHeight = destWidth * ciScreenAspectHeight / ciScreenAspectWidth;
	if (destHeight > areaHeight)
	{
		destHeight = areaHeight;
		destWidth = areaHeight * ciScreenAspectWidth / ciScreenAspectHeight;
	}

	int left = (areaWidth - destWidth) / 2;
	int top = (areaHeight - destHeight) / 2;
	dest.left = left;
	dest.top = top;
	dest.right = left + destWidth;
	dest.bottom = top + destHeight;

	constexpr RECT onePixel = { 0, 0, 1, 1 };
	RECT margin = { 0, 0, static_cast<LONG>(backDesc.Width), dest.top };
	if (dest.top > 0)
	{
		pDevice->StretchRect(pBlackSurface, &onePixel, pBackBuffer, &margin, D3DTEXF_NONE);
	}

	margin.top = dest.bottom;
	margin.bottom = static_cast<LONG>(backDesc.Height);
	if (dest.bottom < areaHeight)
	{
		pDevice->StretchRect(pBlackSurface, &onePixel, pBackBuffer, &margin, D3DTEXF_NONE);
	}

	margin.top = dest.top;
	margin.bottom = dest.bottom;
	margin.left = 0;
	margin.right = dest.left;
	if (dest.left > 0)
	{
		pDevice->StretchRect(pBlackSurface, &onePixel, pBackBuffer, &margin, D3DTEXF_NONE);
	}

	margin.left = dest.right;
	margin.right = static_cast<LONG>(backDesc.Width);
	if (dest.right < areaWidth)
	{
		pDevice->StretchRect(pBlackSurface, &onePixel, pBackBuffer, &margin, D3DTEXF_NONE);
	}

	if (pStretch32Surface != nullptr)
	{
		const RECT sourceRect = { 0, 0, static_cast<LONG>(desc.iWidth), static_cast<LONG>(desc.iHeight) };
		if (SUCCEEDED(pDevice->StretchRect(pTextureSurface, &sourceRect, pStretch32Surface, &sourceRect, D3DTEXF_NONE)))
		{
			pDevice->StretchRect(pStretch32Surface, nullptr, pBackBuffer, &dest, D3DTEXF_POINT);
		}
	}
	else
	{
		pDevice->StretchRect(pTextureSurface, nullptr, pBackBuffer, &dest, D3DTEXF_POINT);
	}

	pBackBuffer->Release();

	IDirect3DSwapChain9* pSwapChain = nullptr;
	if (SUCCEEDED(pDevice->GetSwapChain(0, &pSwapChain)))
	{
		pSwapChain->Present(nullptr, nullptr, window, nullptr, 0);
		pSwapChain->Release();
	}

	return 1;
}

void Direct3D9Display::ClientSize(int* piWidth, int* piHeight) const
{
	int iWidth = 0;
	int iHeight = 0;
	RECT client = {};
	if (window != nullptr && GetClientRect(window, &client))
	{
		iWidth = static_cast<int>(client.right - client.left);
		iHeight = static_cast<int>(client.bottom - client.top);
	}

	*piWidth = iWidth;
	*piHeight = iHeight;
}

int Direct3D9Display::RebuildDevice()
{
	if (pDevice == nullptr || pDirect3D9 == nullptr || window == nullptr)
	{
		return 0;
	}

	int iWidth = 0;
	int iHeight = 0;
	ClientSize(&iWidth, &iHeight);
	if (iWidth <= 0 || iHeight <= 0)
	{
		fResizePending = 1;
		return 0;
	}

	if (iWidth == iBackBufferWidth && iHeight == iBackBufferHeight)
	{
		fResizePending = 0;
		return 1;
	}

	D3DDISPLAYMODE mode = {};
	if (FAILED(pDirect3D9->GetAdapterDisplayMode(static_cast<UINT>(desc.iDisplay), &mode)))
	{
		return 0;
	}

	if (pBlackSurface != nullptr)
	{
		pBlackSurface->Release();
		pBlackSurface = nullptr;
	}
	if (pBlack != nullptr)
	{
		pBlack->Release();
		pBlack = nullptr;
	}
	if (pStretch32Surface != nullptr)
	{
		pStretch32Surface->Release();
		pStretch32Surface = nullptr;
	}
	if (pStretch32 != nullptr)
	{
		pStretch32->Release();
		pStretch32 = nullptr;
	}
	if (pTextureSurface != nullptr)
	{
		pTextureSurface->Release();
		pTextureSurface = nullptr;
	}
	if (pTexture != nullptr)
	{
		pTexture->Release();
		pTexture = nullptr;
	}

	D3DPRESENT_PARAMETERS params = {};
	FillPresentParameters(&params, window, 0, iWidth, iHeight, &mode);
	if (FAILED(pDevice->Reset(&params)))
	{
		fResizePending = 1;
		return 0;
	}

	if (!BuildDeviceResources())
	{
		fResizePending = 1;
		return 0;
	}

	fResizePending = 0;
	return 1;
}

int Direct3D9Display::StartScanOutThread()
{
	fStop = 0;
	fInitFailed = 0;
	readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (readyEvent == nullptr || stopEvent == nullptr)
	{
		fInitFailed = 1;
		return 0;
	}

	thread = CreateThread(nullptr, 0, ScanOutThreadProc, this, 0, nullptr);
	if (thread == nullptr)
	{
		fInitFailed = 1;
		return 0;
	}

	if (WaitForSingleObject(readyEvent, 10000) == WAIT_TIMEOUT)
	{
		fInitFailed = 1;
		return 0;
	}

	return fInitFailed != 0 ? 0 : 1;
}

void Direct3D9Display::StopScanOutThread()
{
	if (thread == nullptr)
	{
		return;
	}

	fStop = 1;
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

unsigned long WINAPI Direct3D9Display::ScanOutThreadProc(void* pParameter)
{
	Direct3D9Display* pDisplay = static_cast<Direct3D9Display*>(pParameter);

	if (!pDisplay->OpenInternal())
	{
		pDisplay->fInitFailed = 1;
		SetEvent(pDisplay->readyEvent);
		return 0;
	}

	SetEvent(pDisplay->readyEvent);

	MSG message = {};
	while (true)
	{
		while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
		{
			if (message.message == WM_QUIT)
			{
				pDisplay->fStop = 1;
				break;
			}

			TranslateMessage(&message);
			DispatchMessageW(&message);
		}

		if (pDisplay->fStop != 0)
		{
			break;
		}

		pDisplay->PresentDevice();
		if (pDisplay->fPresentRequest != 0)
		{
			pDisplay->fPresentRequest = 0;
		}
	}

	pDisplay->fOpen = 0;
	pDisplay->CloseInternal();
	SetEvent(pDisplay->stopEvent);
	return 0;
}

int Direct3D9Display::Capture(const wchar_t* strFolder)
{
#ifdef _DEBUG
	if (fOpen == 0)
	{
		return 0;
	}

	strCaptureFolder = (strFolder != nullptr) ? strFolder : ciDefaultCaptureFolder;

	if (desc.bScanOutThread != 0 && window != nullptr)
	{
		fCaptureRequest = fCaptureRequest + 1;
		PostMessageW(window, DIRECT3D9_WM_CAPTURE, 0, 0);
		while (fCaptureDone < fCaptureRequest)
		{
			Sleep(1);
		}

		return 1;
	}

	wchar_t strPath[512] = {};
	swprintf_s(strPath, L"%sd3d9_%06d.png", strCaptureFolder.c_str(), iCaptureNumber);
	if (WriteCapturePng(strPath) == 0)
	{
		return 0;
	}

	iCaptureNumber = iCaptureNumber + 1;
	return 1;
#else
	(void)strFolder;
	return 0;
#endif
}

#ifdef _DEBUG
int Direct3D9Display::WriteCapturePng(const wchar_t* strPath) const
{
	if (pvSource == nullptr)
	{
		return 0;
	}

	jmp_buf jump = {};
	g_captureJump = &jump;
	png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, CapturePngError, CapturePngWarning);
	if (png == nullptr)
	{
		return 0;
	}

	png_infop info = png_create_info_struct(png);
	if (info == nullptr)
	{
		png_destroy_write_struct(&png, nullptr);
		return 0;
	}

	FILE* file = nullptr;
	if (_wfopen_s(&file, strPath, L"wb") != 0 || file == nullptr)
	{
		png_destroy_write_struct(&png, &info);
		return 0;
	}

	if (setjmp(jump))
	{
		fclose(file);
		png_destroy_write_struct(&png, &info);
		return 0;
	}

	png_init_io(png, file);
	png_set_IHDR(png, info, static_cast<png_uint_32>(desc.iWidth), static_cast<png_uint_32>(desc.iHeight), 8, PNG_COLOR_TYPE_RGB,
		PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
	png_write_info(png, info);

	std::vector<unsigned char> row(static_cast<size_t>(desc.iWidth) * 3);
	for (int y = 0; y < desc.iHeight; y = y + 1)
	{
		const unsigned char* pSource = pvSource + static_cast<size_t>(y) * static_cast<size_t>(iPitch);
		for (int x = 0; x < desc.iWidth; x = x + 1)
		{
			unsigned char* pPixel = row.data() + static_cast<size_t>(x) * 3;
			if (IsShortFormat(desc.format) != 0)
			{
				unsigned short wPixel = reinterpret_cast<const unsigned short*>(pSource)[x];
				if (desc.format == Direct3D9Format_R5G6B5)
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
			}
			else
			{
				unsigned int dwPixel = reinterpret_cast<const unsigned int*>(pSource)[x];
				pPixel[0] = static_cast<unsigned char>((dwPixel >> 16) & 0xFF);
				pPixel[1] = static_cast<unsigned char>((dwPixel >> 8) & 0xFF);
				pPixel[2] = static_cast<unsigned char>(dwPixel & 0xFF);
			}
		}

		png_write_row(png, reinterpret_cast<png_bytep>(row.data()));
	}

	png_write_end(png, info);
	fclose(file);
	png_destroy_write_struct(&png, &info);
	return 1;
}
#endif


int Direct3D9_Open(const struct Direct3D9DisplayDesc* desc)
{
	return Direct3D9Display::Default().Open(desc);
}

void Direct3D9_Close()
{
	Direct3D9Display::Default().Close();
}

int Direct3D9_IsOpen()
{
	return Direct3D9Display::Default().IsOpen();
}

void Direct3D9_SetTitle(const wchar_t* strTitle)
{
	Direct3D9Display::Default().SetTitle(strTitle);
}

int Direct3D9_GetWidth()
{
	return Direct3D9Display::Default().GetWidth();
}

int Direct3D9_GetHeight()
{
	return Direct3D9Display::Default().GetHeight();
}

int Direct3D9_GetPitch()
{
	return Direct3D9Display::Default().GetPitch();
}

int Direct3D9_SetMode(int iWidth, int iHeight, enum Direct3D9Format format)
{
	return Direct3D9Display::Default().SetMode(iWidth, iHeight, format);
}

int Direct3D9_LockSource(void** ppvPixels, int* piPitch)
{
	return Direct3D9Display::Default().LockSource(ppvPixels, piPitch);
}

void Direct3D9_FillSource(unsigned int dwColor)
{
	Direct3D9Display::Default().FillSource(dwColor);
}

void Direct3D9_UnlockSource()
{
	Direct3D9Display::Default().UnlockSource();
}

int Direct3D9_IsSourceLocked()
{
	return Direct3D9Display::Default().IsSourceLocked();
}

void Direct3D9_Present()
{
	Direct3D9Display::Default().Present();
}

int Direct3D9_PumpMessages()
{
	return Direct3D9Display::Default().PumpMessages();
}

int Direct3D9_SetFullscreen(int bFullscreen)
{
	return Direct3D9Display::Default().SetFullscreen(bFullscreen);
}

int Direct3D9_IsFullscreen()
{
	return Direct3D9Display::Default().IsFullscreen();
}

void Direct3D9_ToggleFullscreen()
{
	Direct3D9Display::Default().ToggleFullscreen();
}

void Direct3D9_SetHeadless(int bHeadless)
{
	Direct3D9Display::SetHeadless(bHeadless);
}

int Direct3D9_IsHeadless()
{
	return Direct3D9Display::IsHeadless();
}

#ifdef _DEBUG
int Direct3D9_Capture(const wchar_t* strFolder)
{
	return Direct3D9Display::Default().Capture(strFolder);
}
#endif
