#include "pch.h"
#include "glideutl.h"
#include "voodoo2.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "glidelog.h"


void GLIDE_API guAADrawTriangleWithClip(const GrVertex *a, const GrVertex *b, const GrVertex *c)
{
	GLIDE_LOG_NAME("guAADrawTriangleWithClip");

	GlideSst::Current().AADrawTriangle(a, b, c, FXTRUE, FXTRUE, FXTRUE);
}

void GLIDE_API guDrawTriangleWithClip(const GrVertex *a, const GrVertex *b, const GrVertex *c)
{
	GLIDE_LOG_NAME("guDrawTriangleWithClip");

	GlideSst::Current().DrawTriangle(a, b, c);
}

void GLIDE_API guDrawPolygonVertexListWithClip(int nverts, const GrVertex vlist[])
{
	GLIDE_LOG_NAME("guDrawPolygonVertexListWithClip");

	GlideSst::Current().DrawPolygonVertexList(nverts, vlist);
}


void GLIDE_API guAlphaSource(GrAlphaSource_t mode)
{
	GLIDE_LOG_CALL("guAlphaSource", 1, (unsigned int) mode);

	GlideSst& sst = GlideSst::Current();
	sst.iAlphaSource = mode;

	switch (mode)
	{
	case GR_ALPHASOURCE_CC_ALPHA:
		sst.AlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_NONE, FXFALSE);
		break;

	case GR_ALPHASOURCE_ITERATED_ALPHA:
		sst.AlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_NONE, FXFALSE);
		break;

	case GR_ALPHASOURCE_TEXTURE_ALPHA:
		sst.AlphaCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_ALPHASOURCE_TEXTURE_ALPHA_TIMES_ITERATED_ALPHA:
		sst.AlphaCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	default:
		if (sst.pfnErrorCallback != nullptr)
		{
			sst.pfnErrorCallback("guAlphaSource: unknown alpha source mode", FXTRUE);
		}
		break;
	}
}

void GLIDE_API guColorCombineFunction(GrColorCombineFnc_t fnc)
{
	GLIDE_LOG_CALL("guColorCombineFunction", 1, (unsigned int) fnc);

	GlideSst& sst = GlideSst::Current();
	sst.iColorCombineFunction = fnc;

	switch (fnc)
	{
	case GR_COLORCOMBINE_ZERO:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_ZERO, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_NONE, FXFALSE);
		break;

	case GR_COLORCOMBINE_CCRGB:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_NONE, FXFALSE);
		break;

	case GR_COLORCOMBINE_ITRGB_DELTA0:
		sst.ColorCombineDelta0Mode(FXTRUE);
	case GR_COLORCOMBINE_ITRGB:
		sst.ColorCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_NONE, FXFALSE);
		break;

	case GR_COLORCOMBINE_DECAL_TEXTURE:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_TEXTURE_TIMES_CCRGB:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB_DELTA0:
		sst.ColorCombineDelta0Mode(FXTRUE);
	case GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB:
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB_ADD_ALPHA:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL_ALPHA, GR_COMBINE_FACTOR_LOCAL,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_TEXTURE_TIMES_ALPHA:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL_ALPHA,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_TEXTURE_TIMES_ALPHA_ADD_ITRGB:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL, GR_COMBINE_FACTOR_LOCAL_ALPHA,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_TEXTURE_ADD_ITRGB:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_TEXTURE_SUB_ITRGB:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_CCRGB_BLEND_ITRGB_ON_TEXALPHA:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_BLEND, GR_COMBINE_FACTOR_TEXTURE_ALPHA,
			GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_ITERATED, FXFALSE);
		break;

	case GR_COLORCOMBINE_DIFF_SPEC_A:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL, GR_COMBINE_FACTOR_LOCAL_ALPHA,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_DIFF_SPEC_B:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL_ALPHA, GR_COMBINE_FACTOR_LOCAL,
			GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
		break;

	case GR_COLORCOMBINE_ONE:
		sst.ColorCombineDelta0Mode(FXFALSE);
		sst.ColorCombine(GR_COMBINE_FUNCTION_ZERO, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_NONE, FXTRUE);
		break;

	default:
		if (sst.pfnErrorCallback != nullptr)
		{
			sst.pfnErrorCallback("guColorCombineFunction: unsupported color combine function", FXTRUE);
		}
		break;
	}
}


float GLIDE_API guFogTableIndexToW(int i)
{
	GLIDE_LOG_NAME("guFogTableIndexToW");

	if (i < 0 || i >= GR_FOG_TABLE_SIZE)
	{
		return 0.0f;
	}

	return static_cast<float>(pow(2.0, 3.0 + static_cast<double>(i >> 2)) / static_cast<double>(8 - (i & 3)));
}

void GLIDE_API guFogGenerateExp(GrFog_t fogtable[], float density)
{
	GLIDE_LOG_NAME("guFogGenerateExp");

	int i;
	float f;
	float scale;
	float dp;

	dp = density * guFogTableIndexToW(GR_FOG_TABLE_SIZE - 1);
	scale = 1.0F / (1.0F - static_cast<float>(exp(-dp)));

	for (i = 0; i < GR_FOG_TABLE_SIZE; i++)
	{
		dp = density * guFogTableIndexToW(i);
		f = (1.0F - static_cast<float>(exp(-dp))) * scale;

		if (f > 1.0F)
		{
			f = 1.0F;
		}
		else if (f < 0.0F)
		{
			f = 0.0F;
		}

		f *= 255.0F;
		fogtable[i] = static_cast<GrFog_t>(f);
	}
}

void GLIDE_API guFogGenerateExp2(GrFog_t fogtable[], float density)
{
	GLIDE_LOG_NAME("guFogGenerateExp2");

	int i;
	float f;
	float scale;
	float dp;

	dp = density * guFogTableIndexToW(GR_FOG_TABLE_SIZE - 1);
	scale = 1.0F / (1.0F - static_cast<float>(exp(-(dp * dp))));

	for (i = 0; i < GR_FOG_TABLE_SIZE; i++)
	{
		dp = density * guFogTableIndexToW(i);
		f = (1.0F - static_cast<float>(exp(-(dp * dp)))) * scale;

		if (f > 1.0F)
		{
			f = 1.0F;
		}
		else if (f < 0.0F)
		{
			f = 0.0F;
		}

		f *= 255.0F;
		fogtable[i] = static_cast<GrFog_t>(f);
	}
}

void GLIDE_API guFogGenerateLinear(GrFog_t fogtable[], float nearZ, float farZ)
{
	GLIDE_LOG_NAME("guFogGenerateLinear");

	int i;
	float world_w;
	float f;

	for (i = 0; i < GR_FOG_TABLE_SIZE; i++)
	{
		world_w = guFogTableIndexToW(i);
		if (world_w > 65535.0F)
		{
			world_w = 65535.0F;
		}

		f = (world_w - nearZ) / (farZ - nearZ);
		if (f > 1.0F)
		{
			f = 1.0F;
		}
		else if (f < 0.0F)
		{
			f = 0.0F;
		}

		f *= 255.0F;
		fogtable[i] = static_cast<GrFog_t>(f);
	}
}


FxU32 GLIDE_API guEndianSwapWords(FxU32 value)
{
	GLIDE_LOG_NAME("guEndianSwapWords");

	return (value << 16) | (value >> 16);
}

FxU16 GLIDE_API guEndianSwapBytes(FxU16 value)
{
	GLIDE_LOG_NAME("guEndianSwapBytes");

	return static_cast<FxU16>(static_cast<FxU16>(value << 8) | static_cast<FxU16>(value >> 8));
}


int GLIDE_API guEncodeRLE16(void *dst, void *src, FxU32 width, FxU32 height)
{
	GLIDE_LOG_NAME("guEncodeRLE16");

	(void)dst;
	(void)src;
	(void)width;
	(void)height;

	return 0;
}

FxU16* GLIDE_API guTexCreateColorMipMap()
{
	GLIDE_LOG_NAME("guTexCreateColorMipMap");

	return nullptr;
}


struct CfTableEntry
{
	const char* name;
	GrTextureFormat_t format;
	FxBool fValid;
};

static const CfTableEntry rgCfTable[] = {
	{ "I8",       GR_TEXFMT_INTENSITY_8,        FXTRUE },
	{ "A8",       GR_TEXFMT_ALPHA_8,            FXTRUE },
	{ "AI44",     GR_TEXFMT_ALPHA_INTENSITY_44, FXTRUE },
	{ "YIQ",      GR_TEXFMT_YIQ_422,            FXTRUE },
	{ "RGB332",   GR_TEXFMT_RGB_332,            FXTRUE },
	{ "RGB565",   GR_TEXFMT_RGB_565,            FXTRUE },
	{ "ARGB8332", GR_TEXFMT_ARGB_8332,          FXTRUE },
	{ "ARGB1555", GR_TEXFMT_ARGB_1555,          FXTRUE },
	{ "AYIQ8422", GR_TEXFMT_AYIQ_8422,          FXTRUE },
	{ "ARGB4444", GR_TEXFMT_ARGB_4444,          FXTRUE },
	{ "AI88",     GR_TEXFMT_ALPHA_INTENSITY_88, FXTRUE },
	{ "P8",       GR_TEXFMT_P_8,                FXTRUE },
	{ "AP88",     GR_TEXFMT_AP_88,              FXTRUE },
	{ nullptr,    GR_TEXFMT_8BIT,               FXFALSE },
};

static FxBool Read3dfHeader(FILE* pFile, char* pbBuffer, FxU32 cbBuffer)
{
	int iLines = 0;
	FxU32 cbRead = 0;

	while (iLines < 4) {
		if (fgets(pbBuffer + cbRead, static_cast<int>(cbBuffer - cbRead), pFile) == nullptr) {
			break;
		}
		cbRead += static_cast<FxU32>(strlen(pbBuffer + cbRead));
		if (cbRead == 0) {
			break;
		}
		if (pbBuffer[cbRead - 1] != '\n') {
			break;
		}
		iLines++;
	}

	return (iLines == 4) ? FXTRUE : FXFALSE;
}

static FxBool ReadDataShort(FILE* pFile, FxU16* pwData)
{
	int b = getc(pFile);
	if (b == EOF) {
		return FXFALSE;
	}
	FxU16 w = static_cast<FxU16>((b & 0xFF) << 8);

	b = getc(pFile);
	if (b == EOF) {
		return FXFALSE;
	}
	*pwData = static_cast<FxU16>(w | (b & 0xFF));

	return FXTRUE;
}

static FxBool ReadDataLong(FILE* pFile, FxU32* pdwData)
{
	FxU8 rgByte[4];

	if (fread(rgByte, 1, 4, pFile) != 4) {
		return FXFALSE;
	}

	*pdwData = (static_cast<FxU32>(rgByte[0]) << 24) | (static_cast<FxU32>(rgByte[1]) << 16) |
		(static_cast<FxU32>(rgByte[2]) << 8) | static_cast<FxU32>(rgByte[3]);

	return FXTRUE;
}

static FxBool Read8Bit(FxU8* pbData, FILE* pFile, int iSmallLod, int iLargeLod, GrAspectRatio_t iAspectRatio)
{
	for (int iLod = iLargeLod; iLod <= iSmallLod; iLod++) {
		int w = 0, h = 0;
		Voodoo2MipMapHostWH(iAspectRatio, iLod, &w, &h);
		FxU32 dwCount = static_cast<FxU32>(w) * static_cast<FxU32>(h);

		if (fread(pbData, 1, dwCount, pFile) != dwCount) {
			return FXFALSE;
		}
		pbData += dwCount;
	}

	return FXTRUE;
}

static FxBool Read16Bit(FxU16* pwData, FILE* pFile, int iSmallLod, int iLargeLod, GrAspectRatio_t iAspectRatio)
{
	for (int iLod = iLargeLod; iLod <= iSmallLod; iLod++) {
		int w = 0, h = 0;
		Voodoo2MipMapHostWH(iAspectRatio, iLod, &w, &h);
		FxU32 dwCount = static_cast<FxU32>(w) * static_cast<FxU32>(h);

		for (FxU32 i = 0; i < dwCount; i++) {
			if (!ReadDataShort(pFile, pwData)) {
				return FXFALSE;
			}
			pwData++;
		}
	}

	return FXTRUE;
}

FxBool GLIDE_API gu3dfGetInfo(const char *filename, Gu3dfInfo *info)
{
	GLIDE_LOG_NAME("gu3dfGetInfo");

	FILE* pFile = nullptr;
	FxU32 i = 0;
	char rgVersion[5];
	char rgColorFormat[10];
	int iAspectWidth = 0, iAspectHeight = 0;
	char rgBuffer[100];
	int iSmallLod = 0, iLargeLod = 0;
	FxBool fRatioFound = FXFALSE;
	FxBool fFormatFound = FXFALSE;

	const GrAspectRatio_t rgWhAspectTable[] = { GR_ASPECT_1x1, GR_ASPECT_1x2, GR_ASPECT_1x4, GR_ASPECT_1x8 };
	const GrAspectRatio_t rgHwAspectTable[] = { GR_ASPECT_1x1, GR_ASPECT_2x1, GR_ASPECT_4x1, GR_ASPECT_8x1 };

	if ((pFile = fopen(filename, "rb")) == nullptr) {
		return FXFALSE;
	}
	if (!Read3dfHeader(pFile, rgBuffer, (FxU32) sizeof(rgBuffer))) {
		goto _loc1;
	}

	if (sscanf(rgBuffer, "3df v%s %s lod range: %i %i aspect ratio: %i %i\n",
		rgVersion, rgColorFormat, &iSmallLod, &iLargeLod, &iAspectWidth, &iAspectHeight) != 6) {
		goto _loc1;
	}

	while ((i < 4) && (!fRatioFound)) {
		if ((iAspectWidth << i) == iAspectHeight) {
			info->header.aspect_ratio = rgWhAspectTable[i];
			fRatioFound = FXTRUE;
		}
		i++;
	}
	i = 0;
	while ((i < 4) && (!fRatioFound)) {
		if ((iAspectHeight << i) == iAspectWidth) {
			info->header.aspect_ratio = rgHwAspectTable[i];
			fRatioFound = FXTRUE;
		}
		i++;
	}
	if (!fRatioFound) {
		goto _loc1;
	}

	if (iAspectWidth >= iAspectHeight) {
		info->header.width = static_cast<FxU32>(iLargeLod);
		info->header.height = static_cast<FxU32>(iLargeLod / iAspectWidth);
	}
	else {
		info->header.height = static_cast<FxU32>(iLargeLod);
		info->header.width = static_cast<FxU32>(iLargeLod / iAspectHeight);
	}

	switch (iSmallLod) {
		case 1:   info->header.small_lod = GR_LOD_1; break;
		case 2:   info->header.small_lod = GR_LOD_2; break;
		case 4:   info->header.small_lod = GR_LOD_4; break;
		case 8:   info->header.small_lod = GR_LOD_8; break;
		case 16:  info->header.small_lod = GR_LOD_16; break;
		case 32:  info->header.small_lod = GR_LOD_32; break;
		case 64:  info->header.small_lod = GR_LOD_64; break;
		case 128: info->header.small_lod = GR_LOD_128; break;
		case 256: info->header.small_lod = GR_LOD_256; break;
	}
	switch (iLargeLod) {
		case 1:   info->header.large_lod = GR_LOD_1; break;
		case 2:   info->header.large_lod = GR_LOD_2; break;
		case 4:   info->header.large_lod = GR_LOD_4; break;
		case 8:   info->header.large_lod = GR_LOD_8; break;
		case 16:  info->header.large_lod = GR_LOD_16; break;
		case 32:  info->header.large_lod = GR_LOD_32; break;
		case 64:  info->header.large_lod = GR_LOD_64; break;
		case 128: info->header.large_lod = GR_LOD_128; break;
		case 256: info->header.large_lod = GR_LOD_256; break;
	}

	{
		char* pbFormat = rgColorFormat;
		while (*pbFormat != '\0') {
			if (*pbFormat >= 'a' && *pbFormat <= 'z') {
				*pbFormat = static_cast<char>(*pbFormat - ('a' - 'A'));
			}
			pbFormat++;
		}
	}
	i = 0;
	while ((rgCfTable[i].name != nullptr) && (!fFormatFound)) {
		if (strcmp(rgColorFormat, rgCfTable[i].name) == 0) {
			info->header.format = rgCfTable[i].format;
			fFormatFound = FXTRUE;
		}
		i++;
	}

_loc1:
	fclose(pFile);

	if (fFormatFound) {
		info->mem_required = 0;
		for (int iLod = info->header.large_lod; iLod <= info->header.small_lod; iLod++) {
			int w = 0, h = 0;
			Voodoo2MipMapHostWH(info->header.aspect_ratio, iLod, &w, &h);
			FxU32 dwLevel = static_cast<FxU32>(w) * static_cast<FxU32>(h);
			if (info->header.format >= GR_TEXFMT_16BIT) {
				dwLevel <<= 1;
			}
			info->mem_required += dwLevel;
		}
	}

	return fFormatFound;
}

FxBool GLIDE_API gu3dfLoad(const char *filename, Gu3dfInfo *data)
{
	GLIDE_LOG_NAME("gu3dfLoad");

	FILE* pFile = nullptr;
	FxU32 index = 0;
	char rgBuffer[100] = "";

	if ((pFile = fopen(filename, "rb")) == nullptr) {
		return FXFALSE;
	}
	if (!Read3dfHeader(pFile, rgBuffer, (FxU32) sizeof(rgBuffer))) {
		goto _loc1;
	}

	if ((data->header.format == GR_TEXFMT_YIQ_422) || (data->header.format == GR_TEXFMT_AYIQ_8422)) {
		FxU16 wValue = 0;

		for (index = 0; index < 16; index++) {
			if (!ReadDataShort(pFile, &wValue)) {
				goto _loc1;
			}
			data->table.nccTable.yRGB[index] = static_cast<FxU8>(wValue & 0xFF);
		}
		for (index = 0; index < 4; index++) {
			if (!ReadDataShort(pFile, &wValue)) {
				goto _loc1;
			}
			data->table.nccTable.iRGB[index][0] = static_cast<FxI16>(wValue & 0x1FF);
			if (!ReadDataShort(pFile, &wValue)) {
				goto _loc1;
			}
			data->table.nccTable.iRGB[index][1] = static_cast<FxI16>(wValue & 0x1FF);
			if (!ReadDataShort(pFile, &wValue)) {
				goto _loc1;
			}
			data->table.nccTable.iRGB[index][2] = static_cast<FxI16>(wValue & 0x1FF);
		}
		for (index = 0; index < 4; index++) {
			if (!ReadDataShort(pFile, &wValue)) {
				goto _loc1;
			}
			data->table.nccTable.qRGB[index][0] = static_cast<FxI16>(wValue & 0x1FF);
			if (!ReadDataShort(pFile, &wValue)) {
				goto _loc1;
			}
			data->table.nccTable.qRGB[index][1] = static_cast<FxI16>(wValue & 0x1FF);
			if (!ReadDataShort(pFile, &wValue)) {
				goto _loc1;
			}
			data->table.nccTable.qRGB[index][2] = static_cast<FxI16>(wValue & 0x1FF);
		}

		for (index = 0; index < 4; index++) {
			FxU32 dwPacked = 0;

			dwPacked = static_cast<FxU32>(data->table.nccTable.yRGB[index * 4 + 0]);
			dwPacked |= static_cast<FxU32>(data->table.nccTable.yRGB[index * 4 + 1]) << 8;
			dwPacked |= static_cast<FxU32>(data->table.nccTable.yRGB[index * 4 + 2]) << 16;
			dwPacked |= static_cast<FxU32>(data->table.nccTable.yRGB[index * 4 + 3]) << 24;

			data->table.nccTable.packed_data[index] = dwPacked;
		}
		for (index = 0; index < 4; index++) {
			FxU32 dwPacked = 0;

			dwPacked = static_cast<FxU32>(data->table.nccTable.iRGB[index][0]) << 18;
			dwPacked |= static_cast<FxU32>(data->table.nccTable.iRGB[index][1]) << 9;
			dwPacked |= static_cast<FxU32>(data->table.nccTable.iRGB[index][2]) << 0;

			data->table.nccTable.packed_data[index + 4] = dwPacked;
		}
		for (index = 0; index < 4; index++) {
			FxU32 dwPacked = 0;

			dwPacked = static_cast<FxU32>(data->table.nccTable.qRGB[index][0]) << 18;
			dwPacked |= static_cast<FxU32>(data->table.nccTable.qRGB[index][1]) << 9;
			dwPacked |= static_cast<FxU32>(data->table.nccTable.qRGB[index][2]) << 0;

			data->table.nccTable.packed_data[index + 8] = dwPacked;
		}
	}

	if ((data->header.format == GR_TEXFMT_P_8) || (data->header.format == GR_TEXFMT_AP_88)) {
		for (index = 0; index < 256; index++) {
			FxU32 dwValue = 0;
			if (!ReadDataLong(pFile, &dwValue)) {
				goto _loc1;
			}
			data->table.palette.data[index] = dwValue;
		}
	}

	switch (data->header.format) {
		case GR_TEXFMT_INTENSITY_8:
		case GR_TEXFMT_ALPHA_8:
		case GR_TEXFMT_ALPHA_INTENSITY_44:
		case GR_TEXFMT_YIQ_422:
		case GR_TEXFMT_RGB_332:
		case GR_TEXFMT_P_8:
			if (!Read8Bit(static_cast<FxU8*>(data->data), pFile, data->header.small_lod, data->header.large_lod,
				data->header.aspect_ratio)) {
				goto _loc1;
			}
			break;

		case GR_TEXFMT_RGB_565:
		case GR_TEXFMT_ARGB_8332:
		case GR_TEXFMT_ARGB_1555:
		case GR_TEXFMT_AYIQ_8422:
		case GR_TEXFMT_ARGB_4444:
		case GR_TEXFMT_ALPHA_INTENSITY_88:
		case GR_TEXFMT_AP_88:
			if (!Read16Bit(static_cast<FxU16*>(data->data), pFile, data->header.small_lod, data->header.large_lod,
				data->header.aspect_ratio)) {
				goto _loc1;
			}
			break;

		default:
		_loc1:
			fclose(pFile);
			return FXFALSE;
	}

	fclose(pFile);

	return FXTRUE;
}


GrMipMapId_t GLIDE_API guTexAllocateMemory(GrChipID_t tmu, FxU8 odd_even_mask,
	int width, int height, GrTextureFormat_t fmt, GrMipMapMode_t mm_mode,
	GrLOD_t smallest_lod, GrLOD_t largest_lod, GrAspectRatio_t aspect,
	GrTextureClampMode_t s_clamp_mode, GrTextureClampMode_t t_clamp_mode,
	GrTextureFilterMode_t minfilter_mode, GrTextureFilterMode_t magfilter_mode,
	float lod_bias, FxBool trilinear)
{
	GLIDE_LOG_CALL("guTexAllocateMemory", 15, (unsigned int) tmu, (unsigned int) odd_even_mask, (unsigned int) width, (unsigned int) height, (unsigned int) fmt, (unsigned int) mm_mode, (unsigned int) smallest_lod, (unsigned int) largest_lod, (unsigned int) aspect, (unsigned int) s_clamp_mode, (unsigned int) t_clamp_mode, (unsigned int) minfilter_mode, (unsigned int) magfilter_mode, GlideLogFloatBits(lod_bias), (unsigned int) trilinear);

	return GlideSst::Current().MipMapAllocate(tmu, odd_even_mask, width, height, fmt, mm_mode,
		smallest_lod, largest_lod, aspect, s_clamp_mode, t_clamp_mode, minfilter_mode,
		magfilter_mode, lod_bias, trilinear);
}

FxBool GLIDE_API guTexChangeAttributes(GrMipMapId_t mmid, int width, int height,
	GrTextureFormat_t fmt, GrMipMapMode_t mm_mode, GrLOD_t smallest_lod, GrLOD_t largest_lod,
	GrAspectRatio_t aspect, GrTextureClampMode_t s_clamp_mode, GrTextureClampMode_t t_clamp_mode,
	GrTextureFilterMode_t minFilterMode, GrTextureFilterMode_t magFilterMode)
{
	GLIDE_LOG_CALL("guTexChangeAttributes", 12, (unsigned int) mmid, (unsigned int) width, (unsigned int) height, (unsigned int) fmt, (unsigned int) mm_mode, (unsigned int) smallest_lod, (unsigned int) largest_lod, (unsigned int) aspect, (unsigned int) s_clamp_mode, (unsigned int) t_clamp_mode, (unsigned int) minFilterMode, (unsigned int) magFilterMode);

	return GlideSst::Current().MipMapChangeAttributes(mmid, width, height, fmt, mm_mode,
		smallest_lod, largest_lod, aspect, s_clamp_mode, t_clamp_mode, minFilterMode, magFilterMode);
}

GrMipMapId_t GLIDE_API guTexGetCurrentMipMap(GrChipID_t tmu)
{
	GLIDE_LOG_CALL("guTexGetCurrentMipMap", 1, (unsigned int) tmu);

	return GlideSst::Current().MipMapCurrentMipMap(tmu);
}

GrMipMapInfo* GLIDE_API guTexGetMipMapInfo(GrMipMapId_t mmid)
{
	GLIDE_LOG_CALL("guTexGetMipMapInfo", 1, (unsigned int) mmid);

	return GlideSst::Current().MipMapAttributes(mmid);
}

FxU32 GLIDE_API guTexMemQueryAvail(GrChipID_t tmu)
{
	GLIDE_LOG_CALL("guTexMemQueryAvail", 1, (unsigned int) tmu);

	return GlideSst::Current().MipMapMemQueryAvail(tmu);
}

void GLIDE_API guTexMemReset()
{
	GLIDE_LOG_NAME("guTexMemReset");

	GlideSst::Current().MipMapMemReset();
}

void GLIDE_API guTexDownloadMipMap(GrMipMapId_t mmid, const void *src, const GuNccTable *table)
{
	GLIDE_LOG_CALL("guTexDownloadMipMap", 1, (unsigned int) mmid);

	GlideSst::Current().MipMapDownload(mmid, src, table);
}

void GLIDE_API guTexDownloadMipMapLevel(GrMipMapId_t mmid, GrLOD_t lod, const void **src)
{
	GLIDE_LOG_CALL("guTexDownloadMipMapLevel", 2, (unsigned int) mmid, (unsigned int) lod);

	GlideSst::Current().MipMapDownloadLevel(mmid, lod, src);
}

void GLIDE_API guTexSource(GrMipMapId_t id)
{
	GLIDE_LOG_CALL("guTexSource", 1, (unsigned int) id);

	GlideSst::Current().MipMapSource(id);
}
