#include "pch.h"
#include "MCGA.h"

#include "Direct3D11Emulation.h"

#include <cstring>
#include <cwchar>

namespace
{
	const uint8_t kMode13Palette[16 * 3] = {
		0x00,0x00,0x00, 0x00,0x00,0xAA, 0x00,0xAA,0x00, 0x00,0xAA,0xAA,
		0xAA,0x00,0x00, 0xAA,0x00,0xAA, 0xAA,0x55,0x00, 0xAA,0xAA,0xAA,
		0x55,0x55,0x55, 0x55,0x55,0xFF, 0x55,0xFF,0x55, 0x55,0xFF,0xFF,
		0xFF,0x55,0x55, 0xFF,0x55,0xFF, 0xFF,0xFF,0x55, 0xFF,0xFF,0xFF,
	};

#ifdef _DEBUG
	const wchar_t* const kCaptureFolder = L"d:\\Decompilation\\Civilization\\_output\\";
#endif

	inline constexpr int kWindowScale = 2;
}

MCGAScreen::MCGAScreen()
{
	hInstance = nullptr;
	display = nullptr;
	fPaletteDirty = 1;
	iBorderColor = 0;
	fBorderColorDirty = 1;
	paletteLock = SRWLOCK_INIT;
	InstallDefaultPalette();
}

MCGAScreen::~MCGAScreen()
{
	Shutdown();
	delete display;
	display = nullptr;
}

MCGAScreen& MCGAScreen::Default()
{
	static MCGAScreen screen;
	return screen;
}

int MCGAScreen::Init(HINSTANCE hInstance, const wchar_t* strTitle)
{
	this->hInstance = hInstance;
	if (strTitle != nullptr)
	{
		this->strTitle = strTitle;
	}
	InstallDefaultPalette();

	if (display == nullptr)
	{
		display = new Direct3D11Display();
		if (display == nullptr)
		{
			return FALSE;
		}
	}

	Direct3D11DisplayDesc desc = {};
	desc.hInstance = hInstance;
	desc.strTitle = this->strTitle.c_str();
	desc.iWidth = MCGA_WIDTH;
	desc.iHeight = MCGA_HEIGHT;
	desc.format = Direct3D11Format_A8R8G8B8;
	desc.iWindowWidth = MCGA_WIDTH * kWindowScale;
	desc.iWindowHeight = MCGA_HEIGHT * kWindowScale;
	desc.bScanOutThread = TRUE;

	if (!display->Open(&desc))
	{
		return FALSE;
	}

	display->SetFillCallback(FillSource, this);
	return TRUE;
}

void MCGAScreen::Shutdown(void) const
{
	if (display != nullptr)
	{
		display->Close();
	}
}

uint8_t* MCGAScreen::Framebuffer()
{
	return framebuffer;
}

int MCGAScreen::IsOpen()
{
	return (display != nullptr) ? display->IsOpen() : FALSE;
}

void MCGAScreen::WritePixel(int x, int y, uint8_t color)
{
	if ((x < 0) || (x >= MCGA_WIDTH) || (y < 0) || (y >= MCGA_HEIGHT))
	{
		return;
	}

	framebuffer[y * MCGA_WIDTH + x] = color;
}

void MCGAScreen::SetPaletteEntry(int index, uint8_t red, uint8_t green, uint8_t blue)
{
	if ((index < 0) || (index > 255))
	{
		return;
	}

	AcquireSRWLockExclusive(&paletteLock);
	palette[index * 3 + 0] = red;
	palette[index * 3 + 1] = green;
	palette[index * 3 + 2] = blue;
	fPaletteDirty = TRUE;
	ReleaseSRWLockExclusive(&paletteLock);
}

void MCGAScreen::SetPalette(const uint8_t* entries)
{
	if (entries == nullptr)
	{
		return;
	}

	AcquireSRWLockExclusive(&paletteLock);
	memcpy(palette, entries, 256 * 3);
	fPaletteDirty = TRUE;
	ReleaseSRWLockExclusive(&paletteLock);
}

void MCGAScreen::BlackoutPalette()
{
	AcquireSRWLockExclusive(&paletteLock);
	memset(palette, 0, sizeof(palette));
	fPaletteDirty = TRUE;
	ReleaseSRWLockExclusive(&paletteLock);
}

void MCGAScreen::GetPalette(uint8_t* entries)
{
	if (entries == nullptr)
	{
		return;
	}

	AcquireSRWLockShared(&paletteLock);
	memcpy(entries, palette, 256 * 3);
	ReleaseSRWLockShared(&paletteLock);
}

void MCGAScreen::SetBorderColor(int index)
{
	if ((index < 0) || (index > 255))
	{
		return;
	}

	AcquireSRWLockExclusive(&paletteLock);
	iBorderColor = index;
	fBorderColorDirty = TRUE;
	ReleaseSRWLockExclusive(&paletteLock);
}

int MCGAScreen::GetBorderColor()
{
	AcquireSRWLockShared(&paletteLock);
	int index = iBorderColor;
	ReleaseSRWLockShared(&paletteLock);
	return index;
}

void MCGAScreen::Present() const
{
	if (display != nullptr)
	{
		display->Present();
	}
}

int MCGAScreen::Capture(const wchar_t* strFolder) const
{
#ifdef _DEBUG
	if (display == nullptr)
	{
		return FALSE;
	}

	return display->Capture(strFolder);
#else
	(void)strFolder;
	return FALSE;
#endif
}

void MCGAScreen::FillSource(void* pvPixels, int iPitch, void* pvContext)
{
	MCGAScreen* pScreen = static_cast<MCGAScreen*>(pvContext);

	AcquireSRWLockExclusive(&pScreen->paletteLock);
	int fPaletteDirty = pScreen->fPaletteDirty;
	if (pScreen->fPaletteDirty)
	{
		for (int i = 0; i < 256; i++)
		{
			pScreen->argb[i] = static_cast<uint32_t>(pScreen->palette[i * 3 + 0]) << 16 |
				               static_cast<uint32_t>(pScreen->palette[i * 3 + 1]) << 8 |
				               static_cast<uint32_t>(pScreen->palette[i * 3 + 2]);
		}
		pScreen->fPaletteDirty = FALSE;
	}

	if (pScreen->display != nullptr && (fPaletteDirty || pScreen->fBorderColorDirty))
	{
		pScreen->display->SetBackgroundColor(pScreen->argb[pScreen->iBorderColor]);
		pScreen->fBorderColorDirty = FALSE;
	}

	for (int y = 0; y < MCGA_HEIGHT; y++)
	{
		const uint8_t* pSource = pScreen->framebuffer + y * MCGA_WIDTH;
		uint32_t* pTarget = reinterpret_cast<uint32_t*>(static_cast<unsigned char*>(pvPixels) + static_cast<size_t>(y) * static_cast<size_t>(iPitch));
		for (int x = 0; x < MCGA_WIDTH; x++)
		{
			pTarget[x] = pScreen->argb[pSource[x]];
		}
	}

	ReleaseSRWLockExclusive(&pScreen->paletteLock);
}

void MCGAScreen::InstallDefaultPalette()
{
	AcquireSRWLockExclusive(&paletteLock);
	for (int i = 0; i < 16; i++)
	{
		palette[i * 3 + 0] = kMode13Palette[i * 3 + 0];
		palette[i * 3 + 1] = kMode13Palette[i * 3 + 1];
		palette[i * 3 + 2] = kMode13Palette[i * 3 + 2];
	}
	for (int i = 16; i < 256; i++)
	{
		palette[i * 3 + 0] = 0;
		palette[i * 3 + 1] = 0;
		palette[i * 3 + 2] = 0;
	}
	fPaletteDirty = 1;
	ReleaseSRWLockExclusive(&paletteLock);
}


int MCGA_Init(HINSTANCE instance, const wchar_t* title)
{
	return MCGAScreen::Default().Init(instance, title);
}

void MCGA_Shutdown()
{
	MCGAScreen::Default().Shutdown();
}

uint8_t* MCGA_Framebuffer()
{
	return MCGAScreen::Default().Framebuffer();
}

int MCGA_IsOpen()
{
	return MCGAScreen::Default().IsOpen();
}

void MCGA_WritePixel(int x, int y, uint8_t color)
{
	MCGAScreen::Default().WritePixel(x, y, color);
}

void MCGA_SetPaletteEntry(int index, uint8_t red, uint8_t green, uint8_t blue)
{
	MCGAScreen::Default().SetPaletteEntry(index, red, green, blue);
}

void MCGA_SetPalette(const uint8_t* entries)
{
	MCGAScreen::Default().SetPalette(entries);
}

void MCGA_BlackoutPalette()
{
	MCGAScreen::Default().BlackoutPalette();
}

void MCGA_GetPalette(uint8_t* entries)
{
	MCGAScreen::Default().GetPalette(entries);
}

void MCGA_SetBorderColor(int index)
{
	MCGAScreen::Default().SetBorderColor(index);
}

int MCGA_GetBorderColor()
{
	return MCGAScreen::Default().GetBorderColor();
}

void MCGA_Present()
{
	MCGAScreen::Default().Present();
}

#ifdef _DEBUG
void MCGA_Capture()
{
	MCGAScreen::Default().Capture(kCaptureFolder);
}
#endif
