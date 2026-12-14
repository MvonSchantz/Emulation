#pragma once

#include <stdint.h>
#include <Windows.h>

#ifdef __cplusplus
#include <string>
#include <vector>

struct IDirect3D9Ex;
struct IDirect3DDevice9Ex;
struct IDirect3DSurface9;
struct IDirect3DTexture9;
#endif

#define DIRECT3D9_API

enum Direct3D9Format
{
	Direct3D9Format_A8R8G8B8 = 0,
	Direct3D9Format_X8R8G8B8 = 1,
	Direct3D9Format_R5G6B5 = 2,
	Direct3D9Format_A1R5G5B5 = 3
};

#define DIRECT3D9_FORMAT_BYTES(format) (((format) == Direct3D9Format_R5G6B5 || (format) == Direct3D9Format_A1R5G5B5) ? 2 : 4)

struct Direct3D9DisplayDesc
{
	HINSTANCE hInstance;
	const wchar_t* strTitle;
	int iWidth;
	int iHeight;
	enum Direct3D9Format format;
	int iWindowWidth;
	int iWindowHeight;
	int bFullscreen;
	int bScanOutThread;
	int bHeadless;
	int iDisplay;
};

#define DIRECT3D9_WM_CAPTURE (WM_APP + 1)

#ifdef __cplusplus

class Direct3D9Display
{
public:
	Direct3D9Display();
	~Direct3D9Display();

	static Direct3D9Display& Default();

	static void SetHeadless(int bHeadless);
	static int IsHeadless();

	typedef void (*PFN_DIRECT3D9_FILL)(void* pvPixels, int iPitch, void* pvContext);

	int Open(const struct Direct3D9DisplayDesc* pDesc);

	void Close(void);

	int IsOpen(void) const;

	HWND GetWindowHandle(void) const;
	void SetTitle(const wchar_t* strTitle);

	int GetWidth() const;
	int GetHeight() const;
	int GetPitch() const;
	enum Direct3D9Format GetFormat(void) const;

	int SetMode(int iWidth, int iHeight, enum Direct3D9Format format);

	int LockSource(void** ppvPixels, int* piPitch);

	void FillSource(unsigned int dwColor);

	void UnlockSource(void);

	int IsSourceLocked(void) const;

	void Present(void);

	int PumpMessages(void);

	int SetFullscreen(int bFullscreen);
	int IsFullscreen(void) const;
	void ToggleFullscreen(void);

	void SetFillCallback(PFN_DIRECT3D9_FILL pfnFill, void* pvContext);

	int Capture(const wchar_t* strFolder);

private:
	int OpenInternal(void);
	void CloseInternal(void);

	static int RegisterWindowClass(HINSTANCE hInstance);

	int CreateDevice(void);

	int RebuildDevice(void);

	int BuildDeviceResources(void);

	void ClientSize(int* piWidth, int* piHeight) const;

	void ReleaseDevice(void);

	int CreateSource(void);

	int CreateStretchSources(void);

	void ReleaseSource(void);

	int PresentDevice(void);

	int WriteCapturePng(const wchar_t* strPath) const;

	static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
	static Direct3D9Display* DisplayFromWindow(HWND window);

	static unsigned long WINAPI ScanOutThreadProc(void* pParameter);
	int StartScanOutThread(void);
	void StopScanOutThread(void);

	struct Direct3D9DisplayDesc desc;
	int fOpen;
	int fHeadless;

	HWND window;
	IDirect3D9Ex* pDirect3D9;
	IDirect3DDevice9Ex* pDevice;
	IDirect3DSurface9* pStaging;
	IDirect3DTexture9* pTexture;
	IDirect3DSurface9* pTextureSurface;
	IDirect3DTexture9* pStretch32;
	IDirect3DSurface9* pStretch32Surface;
	IDirect3DTexture9* pBlack;
	IDirect3DSurface9* pBlackSurface;
	unsigned long dwBackBufferFormat;

	int iBackBufferWidth;
	int iBackBufferHeight;
	volatile long fResizePending;

	unsigned char* pvSource;
	int iPitch;
	int fLocked;
	std::vector<unsigned char> rgSource;

	PFN_DIRECT3D9_FILL pfnFill;
	void* pvFillContext;

	HANDLE thread;
	HANDLE readyEvent;
	HANDLE stopEvent;
	volatile long fStop;
	volatile long fInitFailed;
	volatile long fPresentRequest;
	volatile long fCaptureRequest;
	volatile long fCaptureDone;

	std::wstring strCaptureFolder;
	int iCaptureNumber;
};

extern "C" {
#endif


DIRECT3D9_API int Direct3D9_Open(const struct Direct3D9DisplayDesc* desc);
DIRECT3D9_API void Direct3D9_Close(void);
DIRECT3D9_API int Direct3D9_IsOpen(void);
DIRECT3D9_API void Direct3D9_SetTitle(const wchar_t* strTitle);
DIRECT3D9_API int Direct3D9_GetWidth(void);
DIRECT3D9_API int Direct3D9_GetHeight(void);
DIRECT3D9_API int Direct3D9_GetPitch(void);
DIRECT3D9_API int Direct3D9_SetMode(int iWidth, int iHeight, enum Direct3D9Format format);
DIRECT3D9_API int Direct3D9_LockSource(void** ppvPixels, int* piPitch);
DIRECT3D9_API void Direct3D9_FillSource(unsigned int dwColor);
DIRECT3D9_API void Direct3D9_UnlockSource(void);
DIRECT3D9_API int Direct3D9_IsSourceLocked(void);
DIRECT3D9_API void Direct3D9_Present(void);
DIRECT3D9_API int Direct3D9_PumpMessages(void);
DIRECT3D9_API int Direct3D9_SetFullscreen(int bFullscreen);
DIRECT3D9_API int Direct3D9_IsFullscreen(void);
DIRECT3D9_API void Direct3D9_ToggleFullscreen(void);
DIRECT3D9_API void Direct3D9_SetHeadless(int bHeadless);
DIRECT3D9_API int Direct3D9_IsHeadless(void);

#ifdef _DEBUG
DIRECT3D9_API int Direct3D9_Capture(const wchar_t* strFolder);
#endif

#ifdef __cplusplus
}
#endif
