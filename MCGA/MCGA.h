#pragma once

#include <Windows.h>

#ifdef __cplusplus
#include <cstdint>
#include <string>
#else
#include <stdint.h>
#endif

#define MCGA_API

#define MCGA_WIDTH  320
#define MCGA_HEIGHT 200

#ifdef __cplusplus

class Direct3D11Display;

class MCGAScreen
{
public:
	MCGAScreen();
	~MCGAScreen();

	static MCGAScreen& Default();

	int Init(HINSTANCE hInstance, const wchar_t* strTitle);

	void Shutdown() const;

	// 0x200
	uint8_t* Framebuffer();

	int IsOpen();

	void WritePixel(int x, int y, uint8_t color);

	void SetPaletteEntry(int index, uint8_t red, uint8_t green, uint8_t blue);

	void SetPalette(const uint8_t* entries);

	void BlackoutPalette();

	void GetPalette(uint8_t* entries);

	void SetBorderColor(int index);

	int GetBorderColor();

	void Present() const;

	int Capture(const wchar_t* strFolder) const;

private:
	static void FillSource(void* pvPixels, int iPitch, void* pvContext);

	void InstallDefaultPalette();

	HINSTANCE hInstance;
	std::wstring strTitle;
	Direct3D11Display* display;

	uint8_t framebuffer[MCGA_WIDTH * MCGA_HEIGHT];
	uint8_t palette[256 * 3];
	uint32_t argb[256];
	int fPaletteDirty;
	int iBorderColor;
	int fBorderColorDirty;
	SRWLOCK paletteLock;
};

extern "C" {
#endif

MCGA_API int MCGA_Init(HINSTANCE instance, const wchar_t* title);

MCGA_API void MCGA_Shutdown(void);

MCGA_API uint8_t* MCGA_Framebuffer(void);

MCGA_API int MCGA_IsOpen(void);

MCGA_API void MCGA_WritePixel(int x, int y, uint8_t color);

MCGA_API void MCGA_SetPaletteEntry(int index, uint8_t red, uint8_t green, uint8_t blue);

MCGA_API void MCGA_SetPalette(const uint8_t* entries);

MCGA_API void MCGA_BlackoutPalette(void);

MCGA_API void MCGA_GetPalette(uint8_t* entries);

MCGA_API void MCGA_SetBorderColor(int index);
MCGA_API int MCGA_GetBorderColor(void);

MCGA_API void MCGA_Present(void);

#define MCGA_WM_CAPTURE (WM_APP + 1)

#ifdef _DEBUG
MCGA_API void MCGA_Capture(void);
#endif

#ifdef __cplusplus
}
#endif
