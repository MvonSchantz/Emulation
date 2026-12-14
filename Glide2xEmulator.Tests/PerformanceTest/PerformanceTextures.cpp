
#include "PerformanceTextures.h"

#include <cmath>

namespace
{
	const float cifTwoPi = 6.2831853071795864769f;
	const float cifDegreesFullCircle = 360.0f;

	const size_t ciLevelTexels[9] = { 0x10000, 0x4000, 0x1000, 0x400, 0x100, 0x40, 0x10, 4, 4 };
	const int cifLevelCount = 9;

	const int cifLargestLevelWidth = 256;
	const int cifSmallestLevelLod = GR_LOD_1;
	const int cifSmallestSize = 16;
	const int cifMipBoundaryBytes = 0x200000;

	const char* const astrStyleNames[TextureStyleCount] = { "stripes", "checker", "rings", "waves", "speckle" };

	const float afPatternContrast[] = { 0.55f, 0.75f, 0.90f, 1.00f, 0.65f, 0.85f };
	const int cifPatternContrastCount = (int) (sizeof(afPatternContrast) / sizeof(afPatternContrast[0]));

	float ClampToUnit(float fValue)
	{
		if (fValue < 0.0f)
		{
			return 0.0f;
		}
		if (fValue > 1.0f)
		{
			return 1.0f;
		}
		return fValue;
	}

	int LodForSize(int iSize)
	{
		int iLod = GR_LOD_256;
		while ((cifLargestLevelWidth >> iLod) > iSize)
		{
			iLod++;
		}
		return iLod;
	}

	int SizeForLod(int iLod)
	{
		int iSize = cifLargestLevelWidth >> iLod;
		return (iSize > 0) ? iSize : 1;
	}

	int TexelBytes(GrTextureFormat_t iFormat)
	{
		return (iFormat & GR_TEXFMT_16BIT) ? 2 : 1;
	}

	int FormatCarriesAlpha(GrTextureFormat_t iFormat)
	{
		return (iFormat == GR_TEXFMT_ALPHA_INTENSITY_88)
			|| (iFormat == GR_TEXFMT_ARGB_1555)
			|| (iFormat == GR_TEXFMT_ARGB_4444);
	}

	int FormatIsPainted(GrTextureFormat_t iFormat)
	{
		return (iFormat == GR_TEXFMT_RGB_565)
			|| (iFormat == GR_TEXFMT_ARGB_1555)
			|| (iFormat == GR_TEXFMT_ARGB_4444)
			|| (iFormat == GR_TEXFMT_ALPHA_INTENSITY_88)
			|| (iFormat == GR_TEXFMT_RGB_332);
	}

	int SizeIsPainted(int iSize)
	{
		return (iSize >= cifSmallestSize) && (iSize <= cifLargestLevelWidth) && ((iSize & (iSize - 1)) == 0);
	}

	size_t ChainBytesOf(int iSize, GrTextureFormat_t iFormat)
	{
		int iLargeLod = LodForSize(iSize);
		size_t dwBytes = 0;
		for (int iLod = iLargeLod; iLod < cifLevelCount; iLod++)
		{
			dwBytes += ciLevelTexels[iLod] * (size_t) TexelBytes(iFormat);
		}
		return dwBytes;
	}

	float HashValue(uint32_t dwSeed, uint32_t dwKeyX, uint32_t dwKeyY)
	{
		uint32_t dwValue = dwSeed + dwKeyX * 0x27d4eb2du + dwKeyY * 0x165667b1u;
		dwValue ^= dwValue >> 16;
		dwValue *= 0x21f0aaadu;
		dwValue ^= dwValue >> 15;
		dwValue *= 0x735a2d97u;
		dwValue ^= dwValue >> 15;
		return (float) (dwValue & 0xffffffu) / 16777216.0f;
	}

	float PatternBand(const TexturePattern& pattern, float fUnitU, float fUnitV)
	{
		float fFrequency = (float) pattern.iFrequency;
		float fBand = 0.5f;

		if (pattern.iStyle == TextureStyleStripes)
		{
			fBand = 0.5f + 0.5f * sinf(cifTwoPi * (fFrequency * fUnitU + pattern.fPhase));
		}
		else if (pattern.iStyle == TextureStyleChecker)
		{
			int iCellX = (int) (fUnitU * fFrequency);
			int iCellY = (int) (fUnitV * fFrequency);
			int iParity = (iCellX + iCellY) & 1;
			float fJitter = HashValue(pattern.dwSeed, (uint32_t) iCellX, (uint32_t) iCellY);
			fBand = (iParity != 0) ? (0.75f + 0.25f * fJitter) : (0.05f * fJitter);
		}
		else if (pattern.iStyle == TextureStyleRings)
		{
			float fCenterU = fUnitU - 0.5f;
			float fCenterV = fUnitV - 0.5f;
			float fDistance = sqrtf(fCenterU * fCenterU + fCenterV * fCenterV) * 2.0f;
			fBand = 0.5f + 0.5f * sinf(cifTwoPi * (fFrequency * fDistance + pattern.fPhase));
		}
		else if (pattern.iStyle == TextureStyleWaves)
		{
			fBand = 0.5f + 0.5f * sinf(cifTwoPi * (fFrequency * fUnitV
				+ 2.0f * sinf(cifTwoPi * (0.5f * fFrequency * fUnitU + pattern.fPhase))
				+ pattern.fPhase));
		}
		else if (pattern.iStyle == TextureStyleSpeckle)
		{
			int iCellX = (int) (fUnitU * fFrequency);
			int iCellY = (int) (fUnitV * fFrequency);
			float fSpeckle = HashValue(pattern.dwSeed + 0x517cc1b7u, (uint32_t) iCellX, (uint32_t) iCellY);
			fBand = fSpeckle * fSpeckle * fSpeckle;
		}

		return ClampToUnit(fBand);
	}

	void BandColor(const TexturePattern& pattern, float fBand, float fBrightness, float* pfRed, float* pfGreen, float* pfBlue)
	{
		float fHue = fmodf(pattern.fHueDegrees, cifDegreesFullCircle);
		if (fHue < 0.0f)
		{
			fHue += cifDegreesFullCircle;
		}

		float fSaturation = ClampToUnit(0.45f + 0.45f * fBand);
		float fSector = fHue / 60.0f;
		int iSector = (int) fSector % 6;
		float fFraction = fSector - (float) (int) fSector;
		float fTail = fBrightness * (1.0f - fSaturation);
		float fNear = fBrightness * (1.0f - fSaturation * fFraction);
		float fFar = fBrightness * (1.0f - fSaturation * (1.0f - fFraction));

		if (iSector == 0)
		{
			*pfRed = fBrightness;
			*pfGreen = fFar;
			*pfBlue = fTail;
		}
		else if (iSector == 1)
		{
			*pfRed = fNear;
			*pfGreen = fBrightness;
			*pfBlue = fTail;
		}
		else if (iSector == 2)
		{
			*pfRed = fTail;
			*pfGreen = fBrightness;
			*pfBlue = fFar;
		}
		else if (iSector == 3)
		{
			*pfRed = fTail;
			*pfGreen = fNear;
			*pfBlue = fBrightness;
		}
		else if (iSector == 4)
		{
			*pfRed = fFar;
			*pfGreen = fTail;
			*pfBlue = fBrightness;
		}
		else
		{
			*pfRed = fBrightness;
			*pfGreen = fTail;
			*pfBlue = fNear;
		}
	}

	void WriteTexel(uint8_t* ptrTexel, GrTextureFormat_t iFormat, float fRed, float fGreen, float fBlue, float fAlpha)
	{
		int iRed = (int) (ClampToUnit(fRed) * 255.0f);
		int iGreen = (int) (ClampToUnit(fGreen) * 255.0f);
		int iBlue = (int) (ClampToUnit(fBlue) * 255.0f);
		int iAlpha = (int) (ClampToUnit(fAlpha) * 255.0f);
		uint16_t wWord = 0;
		uint8_t bByte = 0;

		if (iFormat == GR_TEXFMT_RGB_565)
		{
			wWord = (uint16_t) (((iRed >> 3) << 11) | ((iGreen >> 2) << 5) | (iBlue >> 3));
		}
		else if (iFormat == GR_TEXFMT_ARGB_1555)
		{
			wWord = (uint16_t) (((iAlpha >> 3) << 15) | ((iRed >> 3) << 10) | ((iGreen >> 3) << 5) | (iBlue >> 3));
		}
		else if (iFormat == GR_TEXFMT_ARGB_4444)
		{
			wWord = (uint16_t) (((iAlpha >> 4) << 12) | ((iRed >> 4) << 8) | ((iGreen >> 4) << 4) | (iBlue >> 4));
		}
		else if (iFormat == GR_TEXFMT_ALPHA_INTENSITY_88)
		{
			int iIntensity = (iRed + iGreen + iBlue) / 3;
			wWord = (uint16_t) ((iAlpha << 8) | iIntensity);
		}
		else
		{
			bByte = (uint8_t) (((iRed >> 5) << 5) | ((iGreen >> 5) << 2) | (iBlue >> 5));
		}

		if (TexelBytes(iFormat) == 2)
		{
			ptrTexel[0] = (uint8_t) (wWord & 0xffu);
			ptrTexel[1] = (uint8_t) ((wWord >> 8) & 0xffu);
		}
		else
		{
			ptrTexel[0] = bByte;
		}
	}
}

PerformanceTextures::PerformanceTextures(int iBaseCount, int iBaseSize, GrTextureFormat_t iBaseFormat,
	int iAlphaCount, int iAlphaSize, GrTextureFormat_t iAlphaFormat)
{
	baseCount = iBaseCount;
	alphaCount = iAlphaCount;
	baseSize = iBaseSize;
	alphaSize = iAlphaSize;
	baseFormat = iBaseFormat;
	alphaFormat = iAlphaFormat;
	dwUsedBytes = 0;
	fValid = 0;
	fGenerated = 0;
	fDownloaded = 0;

	fValid = ((baseCount + alphaCount) > 0) && (baseCount >= 0) && (alphaCount >= 0)
		&& (SizeIsPainted(baseSize) || (baseCount == 0))
		&& (SizeIsPainted(alphaSize) || (alphaCount == 0))
		&& (FormatIsPainted(baseFormat) || (baseCount == 0))
		&& ((FormatIsPainted(alphaFormat) && FormatCarriesAlpha(alphaFormat)) || (alphaCount == 0));

	if (!fValid)
	{
		return;
	}

	int iChainCount = baseCount + alphaCount;
	for (int iTexture = 0; iTexture < iChainCount; iTexture++)
	{
		int iAlphaTexture = (iTexture >= baseCount) ? 1 : 0;

		TexturePattern pattern;
		pattern.iStyle = iTexture % TextureStyleCount;
		pattern.strStyle = astrStyleNames[pattern.iStyle];
		pattern.iFrequency = 2 + (iTexture % 7);
		pattern.iHue = (iTexture * 47 + 15) % 360;
		pattern.fHueDegrees = (float) pattern.iHue;
		pattern.fPhase = (float) iTexture * 0.13f;
		pattern.dwSeed = 0x9e3779b1u * (uint32_t) (iTexture + 1) + 12345u;
		pattern.fContrast = afPatternContrast[iTexture % cifPatternContrastCount];
		pattern.fNoise = 0.02f + 0.01f * (float) (iTexture % 5);
		pattern.fAlpha = iAlphaTexture ? (0.30f + 0.15f * (float) (iTexture - baseCount)) : 1.0f;
		patterns.push_back(pattern);

		TextureEntry entry;
		entry.iSize = iAlphaTexture ? alphaSize : baseSize;
		entry.iFormat = iAlphaTexture ? alphaFormat : baseFormat;
		entry.iAlphaTexture = iAlphaTexture;
		entry.dwChainBytes = ChainBytesOf(entry.iSize, entry.iFormat);
		entry.dwAddress = 0;
		entry.info.smallLod = cifSmallestLevelLod;
		entry.info.largeLod = LodForSize(entry.iSize);
		entry.info.aspectRatio = GR_ASPECT_1x1;
		entry.info.format = entry.iFormat;
		entry.info.data = NULL;
		entries.push_back(entry);
	}
}

void PerformanceTextures::GenerateAll()
{
	fGenerated = 0;
	if (!fValid)
	{
		return;
	}

	for (size_t i = 0; i < entries.size(); i++)
	{
		PaintEntry(entries[i], patterns[i]);
	}

	fGenerated = 1;
}

void PerformanceTextures::PaintEntry(TextureEntry& entry, const TexturePattern& pattern)
{
	int iTexelBytes = TexelBytes(entry.iFormat);
	entry.rgbChain.assign(entry.dwChainBytes, 0);
	entry.info.data = (void*) entry.rgbChain.data();

	size_t dwLevelOffset = 0;
	for (int iLod = entry.info.largeLod; iLod < cifLevelCount; iLod++)
	{
		int iLevelWidth = SizeForLod(iLod);
		size_t dwLevelBytes = ciLevelTexels[(size_t) iLod] * (size_t) iTexelBytes;
		if ((dwLevelOffset + dwLevelBytes) > entry.rgbChain.size())
		{
			break;
		}

		for (int iY = 0; iY < iLevelWidth; iY++)
		{
			for (int iX = 0; iX < iLevelWidth; iX++)
			{
				float fUnitU = ((float) iX + 0.5f) / (float) iLevelWidth;
				float fUnitV = ((float) iY + 0.5f) / (float) iLevelWidth;
				float fBand = PatternBand(pattern, fUnitU, fUnitV);

				float fNoise = HashValue(pattern.dwSeed, (uint32_t) (iX + 1) * 4u + (uint32_t) iLod,
					(uint32_t) (iY + 1) * 71u + (uint32_t) iLod);
				float fBrightness = ClampToUnit(0.5f + (fBand - 0.5f) * pattern.fContrast
					+ pattern.fNoise * (fNoise - 0.5f));
				float fAlpha = ClampToUnit(pattern.fAlpha * (0.15f + 0.85f * fBand));

				float fRed, fGreen, fBlue;
				BandColor(pattern, fBand, fBrightness, &fRed, &fGreen, &fBlue);

				size_t dwTexel = dwLevelOffset + (size_t) (iY * iLevelWidth + iX) * (size_t) iTexelBytes;
				WriteTexel(&entry.rgbChain[dwTexel], entry.iFormat, fRed, fGreen, fBlue, fAlpha);
			}
		}

		dwLevelOffset += dwLevelBytes;
	}
}

void PerformanceTextures::DownloadAll(GrChipID_t iChip)
{
	fDownloaded = 0;
	dwUsedBytes = 0;
	if (!fValid || !fGenerated || entries.empty())
	{
		return;
	}

	FxU32 dwBaseAddress = grTexMinAddress(iChip);
	FxU32 dwAddress = dwBaseAddress;
	FxU32 dwTopAddress = dwBaseAddress;

	for (size_t i = 0; i < entries.size(); i++)
	{
		TextureEntry& entry = entries[i];
		entry.info.data = (void*) entry.rgbChain.data();
		FxU32 dwRequired = grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &entry.info);

		if ((dwAddress < (FxU32) cifMipBoundaryBytes) && ((dwAddress + dwRequired) > (FxU32) cifMipBoundaryBytes))
		{
			dwAddress = (FxU32) cifMipBoundaryBytes;
		}

		entry.dwAddress = dwAddress;
		grTexDownloadMipMap(iChip, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &entry.info);
		dwAddress += dwRequired;
		if (dwAddress > dwTopAddress)
		{
			dwTopAddress = dwAddress;
		}
	}

	TextureEntry& lastEntry = entries[entries.size() - 1];
	grTexSource(iChip, lastEntry.dwAddress, GR_MIPMAPLEVELMASK_BOTH, &lastEntry.info);

	dwUsedBytes = dwTopAddress - dwBaseAddress;
	fDownloaded = (dwTopAddress <= (grTexMaxAddress(iChip) + 1)) ? 1 : 0;
}

const TexturePattern& PerformanceTextures::Pattern(int iTexture) const
{
	return patterns[(size_t) iTexture];
}

const GrTexInfo& PerformanceTextures::Info(int iTexture) const
{
	return entries[(size_t) iTexture].info;
}

FxU32 PerformanceTextures::Address(int iTexture) const
{
	return entries[(size_t) iTexture].dwAddress;
}

int PerformanceTextures::SizeOf(int iTexture) const
{
	return entries[(size_t) iTexture].iSize;
}

int PerformanceTextures::IsAlpha(int iTexture) const
{
	return entries[(size_t) iTexture].iAlphaTexture;
}

int PerformanceTextures::Count() const
{
	return (int) entries.size();
}

int PerformanceTextures::BaseCount() const
{
	return baseCount;
}

int PerformanceTextures::AlphaCount() const
{
	return alphaCount;
}

int PerformanceTextures::BaseSize() const
{
	return baseSize;
}

int PerformanceTextures::AlphaSize() const
{
	return alphaSize;
}

GrTextureFormat_t PerformanceTextures::BaseFormat() const
{
	return baseFormat;
}

GrTextureFormat_t PerformanceTextures::AlphaFormat() const
{
	return alphaFormat;
}

size_t PerformanceTextures::ChainBytes(int iTexture) const
{
	return entries[(size_t) iTexture].dwChainBytes;
}

size_t PerformanceTextures::TotalBytes() const
{
	size_t dwBytes = 0;
	for (size_t i = 0; i < entries.size(); i++)
	{
		dwBytes += entries[i].dwChainBytes;
	}
	return dwBytes;
}

FxU32 PerformanceTextures::UsedBytes() const
{
	return dwUsedBytes;
}

FxBool PerformanceTextures::IsValid() const
{
	return (FxBool) fValid;
}

FxBool PerformanceTextures::IsGenerated() const
{
	return (FxBool) fGenerated;
}

FxBool PerformanceTextures::IsDownloaded() const
{
	return (FxBool) fDownloaded;
}
