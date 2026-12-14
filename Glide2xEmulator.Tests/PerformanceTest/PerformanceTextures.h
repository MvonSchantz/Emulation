#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "glide.h"

enum TextureStyle
{
	TextureStyleStripes = 0,
	TextureStyleChecker = 1,
	TextureStyleRings = 2,
	TextureStyleWaves = 3,
	TextureStyleSpeckle = 4,
	TextureStyleCount = 5
};

struct TexturePattern
{
	int iFrequency;
	int iHue;
	int iStyle;
	float fHueDegrees;
	float fPhase;
	uint32_t dwSeed;
	float fContrast;
	float fNoise;
	float fAlpha;
	const char* strStyle;
};

class PerformanceTextures
{
public:
	PerformanceTextures(int iBaseCount, int iBaseSize, GrTextureFormat_t iBaseFormat,
		int iAlphaCount, int iAlphaSize, GrTextureFormat_t iAlphaFormat);

	void GenerateAll();

	void DownloadAll(GrChipID_t iChip);

	const TexturePattern& Pattern(int iTexture) const;
	const GrTexInfo& Info(int iTexture) const;
	FxU32 Address(int iTexture) const;
	int SizeOf(int iTexture) const;
	int IsAlpha(int iTexture) const;

	int Count() const;
	int BaseCount() const;
	int AlphaCount() const;
	int BaseSize() const;
	int AlphaSize() const;
	GrTextureFormat_t BaseFormat() const;
	GrTextureFormat_t AlphaFormat() const;

	size_t ChainBytes(int iTexture) const;
	size_t TotalBytes() const;

	FxU32 UsedBytes() const;

	FxBool IsValid() const;
	FxBool IsGenerated() const;
	FxBool IsDownloaded() const;

private:
	struct TextureEntry
	{
		int iSize;
		GrTextureFormat_t iFormat;
		int iAlphaTexture;
		size_t dwChainBytes;
		std::vector<uint8_t> rgbChain;
		GrTexInfo info;
		FxU32 dwAddress;
	};

	void PaintEntry(TextureEntry& entry, const TexturePattern& pattern);

	int baseCount;
	int alphaCount;
	int baseSize;
	int alphaSize;
	GrTextureFormat_t baseFormat;
	GrTextureFormat_t alphaFormat;
	int fValid;
	int fGenerated;
	int fDownloaded;
	std::vector<TexturePattern> patterns;
	std::vector<TextureEntry> entries;
	FxU32 dwUsedBytes;
};
