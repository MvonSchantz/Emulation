#pragma once

#include <stdint.h>
#include <Windows.h>

#ifdef __cplusplus
#include <string>
#include <vector>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Buffer;
struct ID3D11InputLayout;
struct ID3D11PixelShader;
struct ID3D11RasterizerState;
struct ID3D11RenderTargetView;
struct ID3D11SamplerState;
struct ID3D11ShaderResourceView;
struct ID3D11Texture2D;
struct ID3D11VertexShader;
struct IDXGIFactory1;
struct IDXGIFactory2;
struct IDXGIAdapter1;
struct IDXGISwapChain1;
#endif

#define DIRECT3D11_API

enum Direct3D11Format
{
	Direct3D11Format_A8R8G8B8 = 0,
	Direct3D11Format_X8R8G8B8 = 1,
	Direct3D11Format_R5G6B5 = 2,
	Direct3D11Format_A1R5G5B5 = 3
};

#define DIRECT3D11_FORMAT_BYTES(format) (((format) == Direct3D11Format_R5G6B5 || (format) == Direct3D11Format_A1R5G5B5) ? 2 : 4)

struct Direct3D11DisplayDesc
{
	HINSTANCE hInstance;
	const wchar_t* strTitle;
	int iWidth;
	int iHeight;
	enum Direct3D11Format format;
	int iWindowWidth;
	int iWindowHeight;
	int bFullscreen;
	int bScanOutThread;
	int bHeadless;
	int iDisplay;
	int bGpuSource;
};

#define DIRECT3D11_WM_CAPTURE (WM_APP + 1)

#if defined(PERFORMANCE_TEST)
struct Direct3D11PresentProfile
{
	unsigned int dwPresentCount;
	double fResizeMs;
	double fFillMs;
	double fPushSourceMs;
	double fCopyStretchMs;
	double fClearBackBufferMs;
	double fStretchDrawMs;
	double fSwapChainMs;
	double fTotalMs;
};
#endif

#ifdef __cplusplus

class Direct3D11Display
{
public:
	Direct3D11Display();
	~Direct3D11Display();

	static Direct3D11Display& Default();

	static void SetHeadless(int bHeadless);
	static int IsHeadless();

	static void SetHeadlessHardware(int bHardware);
	static int IsHeadlessHardware();

	typedef void (*PFN_DIRECT3D11_FILL)(void* pvPixels, int iPitch, void* pvContext);

	int Open(const struct Direct3D11DisplayDesc* pDesc);

	void Close(void);

	int IsOpen(void) const;

	HWND GetWindowHandle(void) const;
	void SetTitle(const wchar_t* strTitle);

	int GetWidth() const;
	int GetHeight() const;
	int GetPitch() const;
	enum Direct3D11Format GetFormat(void) const;

	int SetMode(int iWidth, int iHeight, enum Direct3D11Format format);

	int LockSource(void** ppvPixels, int* piPitch);

	void FillSource(unsigned int dwColor);

	void UnlockSource(void);

	int IsSourceLocked(void) const;

	void Present(void);

	int PumpMessages(void);

	int SetFullscreen(int bFullscreen);
	int IsFullscreen(void) const;
	void ToggleFullscreen(void);

	void SetFillCallback(PFN_DIRECT3D11_FILL pfnFill, void* pvContext);

	int SetGpuSource(ID3D11Texture2D* pTexture);

	ID3D11Device* GetDevice() const;
	ID3D11DeviceContext* GetDeviceContext() const;

	void SetScanOutGamma(float fGamma);

	// 0x00
	void SetBackgroundColor(unsigned int dwColor);
	unsigned int GetBackgroundColor() const;

	int Capture(const wchar_t* strFolder);

#if defined(_DEBUG)
	int ReadScanOutPixels(unsigned char* pbPixels, int iMaxBytes, int* piWidth, int* piHeight, int* piPitch) const;
#endif

#if defined(PERFORMANCE_TEST)
	void ReadPresentProfile(Direct3D11PresentProfile* ptrProfile);
#endif

private:
	int OpenInternal(void);
	void CloseInternal(void);

	static int RegisterWindowClass(HINSTANCE hInstance);

	int CreateDevice(void);

	void ReleaseDevice(void);

	int CreateSwapChain(void);

	int CreateOffscreenTarget(void);

	int RebuildSwapChain(void);

	void ReleaseSwapChain(void);

	int SwapChainSize(int* piWidth, int* piHeight) const;
	int BuildRenderTarget(void);

	int ApplyFullscreen(int bFullscreen);

	void ApplyPendingFullscreen(void);

	void PollFullscreenKey(void);

	void UpdateCursorVisibility(void);

	int ApplySetMode(void);

	int QueryDesktopMode(int* piWidth, int* piHeight) const;

	int CreateSource(void);

	void ReleaseSource(void);

	void WriteStretchConstants(void);

	int CreateGpuSourceView(ID3D11Texture2D* pTexture);

	int PresentDevice(void);

	int WriteCapturePng(const wchar_t* strPath) const;

	static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
	static Direct3D11Display* DisplayFromWindow(HWND window);

	static unsigned long WINAPI ScanOutThreadProc(void* pParameter);
	int StartScanOutThread(void);
	void StopScanOutThread(void);

	struct Direct3D11DisplayDesc desc;
	int fOpen;
	int fHeadless;
	int fClosingWindow;

	HWND window;
	IDXGIFactory1* pFactory1;
	IDXGIFactory2* pFactory;
	IDXGIAdapter1* pAdapter;
	ID3D11Device* pDevice;
	ID3D11DeviceContext* pContext;
	IDXGISwapChain1* pSwapChain;
	ID3D11RenderTargetView* pRenderTarget;
	ID3D11Texture2D* pOffscreen;
	ID3D11Buffer* pVertexBuffer;
	ID3D11InputLayout* pInputLayout;
	ID3D11VertexShader* pVertexShader;
	ID3D11PixelShader* rgPixelShader[3];
	ID3D11RasterizerState* pRasterizer;
	ID3D11SamplerState* pSampler;
	ID3D11Texture2D* pStaging;
	ID3D11Texture2D* pTexture;
	ID3D11ShaderResourceView* pTextureView;
	ID3D11Texture2D* pGpuSource;
	ID3D11ShaderResourceView* pGpuSourceView;
	ID3D11Texture2D* pCaptureStaging;
	int iGpuSourceFormat;
	ID3D11Buffer* pGammaBuffer;

	unsigned char* pvSource;
	int iPitch;
	int fLocked;
	std::vector<unsigned char> rgSource;

	PFN_DIRECT3D11_FILL pfnFill;
	void* pvFillContext;

	int iSwapChainWidth;
	int iSwapChainHeight;
	volatile long fResizePending;

	float fScanOutGamma;

	int iStretchSourceWidth;
	int iStretchSourceHeight;

	unsigned int dwBackgroundColor;

	volatile long fFullscreenRequest;
	volatile long fFullscreenResult;

	volatile long fFullscreenPending;

	volatile long fReturnKeyDown;

	volatile long fFullscreenSwitchRunning;

	int fCursorHidden;
	volatile long fSetModeRequest;
	volatile long fSetModeResult;
	int iSetModeWidth;
	int iSetModeHeight;
	enum Direct3D11Format eSetModeFormat;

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

#if defined(PERFORMANCE_TEST)
	Direct3D11PresentProfile presentProfile;
#endif
};

extern "C" {
#endif


DIRECT3D11_API int Direct3D11_Open(const struct Direct3D11DisplayDesc* desc);
DIRECT3D11_API void Direct3D11_Close(void);
DIRECT3D11_API int Direct3D11_IsOpen(void);
DIRECT3D11_API void Direct3D11_SetTitle(const wchar_t* strTitle);
DIRECT3D11_API int Direct3D11_GetWidth(void);
DIRECT3D11_API int Direct3D11_GetHeight(void);
DIRECT3D11_API int Direct3D11_GetPitch(void);
DIRECT3D11_API int Direct3D11_SetMode(int iWidth, int iHeight, enum Direct3D11Format format);
DIRECT3D11_API int Direct3D11_LockSource(void** ppvPixels, int* piPitch);
DIRECT3D11_API void Direct3D11_FillSource(unsigned int dwColor);
DIRECT3D11_API void Direct3D11_UnlockSource(void);
DIRECT3D11_API int Direct3D11_IsSourceLocked(void);
DIRECT3D11_API int Direct3D11_SetGpuSource(void* pTexture);
DIRECT3D11_API void Direct3D11_Present(void);
DIRECT3D11_API int Direct3D11_PumpMessages(void);
DIRECT3D11_API int Direct3D11_SetFullscreen(int bFullscreen);
DIRECT3D11_API int Direct3D11_IsFullscreen(void);
DIRECT3D11_API void Direct3D11_ToggleFullscreen(void);
DIRECT3D11_API void Direct3D11_SetHeadless(int bHeadless);
DIRECT3D11_API int Direct3D11_IsHeadless(void);
DIRECT3D11_API void Direct3D11_SetHeadlessHardware(int bHardware);
DIRECT3D11_API int Direct3D11_IsHeadlessHardware(void);
DIRECT3D11_API void Direct3D11_SetScanOutGamma(float fGamma);

DIRECT3D11_API void Direct3D11_SetBackgroundColor(unsigned int dwColor);
DIRECT3D11_API unsigned int Direct3D11_GetBackgroundColor(void);

#if defined(_DEBUG)
DIRECT3D11_API int Direct3D11_Capture(const wchar_t* strFolder);
#endif

#ifdef __cplusplus
}
#endif
