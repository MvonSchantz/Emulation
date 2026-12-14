#include "pch.h"
#include "glideext.h"
#include "voodoo2.h"

#include "Direct3D11Emulation.h"

#include "glidelog.h"
#include "glideprofile.h"
#include "png.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <setjmp.h>
#include <vector>
#include <string>

#define GLIDE_EXTENSIONS

void GLIDE_API gxSetResolutionMode(FxI32 mode)
{
	GlideSst::Current().ResolutionMode((mode == GX_RESOLUTION_HIGH) ? GX_RESOLUTION_HIGH : GX_RESOLUTION_NATIVE);
}

void GLIDE_API gxSetHighResolutionScaling(FxI32 scaling)
{
	GlideSst::Current().HighResolutionScaling(scaling);
}

void GLIDE_API gxSetWindowMode(FxBool bPresentInWindow)
{
	GlideSst::Current().WindowMode(bPresentInWindow);
}

void GLIDE_API gxSetWindowTitle(const wchar_t* pWindowTitle)
{
	GlideSst::Current().WindowTitle(pWindowTitle);
}

void GLIDE_API gxSetMemoryMode(FxI32 mode, FxU32 dwTextureMemoryMegabytes)
{
	GlideSst::Current().MemoryMode((mode == GX_MEMORY_HIGH) ? GX_MEMORY_HIGH : GX_MEMORY_NATIVE,
		dwTextureMemoryMegabytes);
}

#if defined(_DEBUG)
static FILE* pGlideLogFile = nullptr;
static unsigned int dwGlideLogSequence = 0;

static FILE* pGlideDrawRecordFile = nullptr;
static unsigned int dwGlideDrawRecordSequence = 0;
static int fGlideDrawRecordLineOpen = 0;

unsigned int GlideLogFloatBits(float value)
{
	return *(unsigned int *) &value;
}

int GlideLogIsOpen(void)
{
	return (pGlideLogFile != nullptr) ? 1 : 0;
}

void GlideLogBoardLine(const char* pLine)
{
	if (pGlideLogFile == nullptr || pLine == nullptr)
		return;
	fputs(pLine, pGlideLogFile);
	fflush(pGlideLogFile);
}

void GlideLogRecord(const char* pName, unsigned int dwCount, ...)
{
	if (pGlideLogFile == nullptr && pGlideDrawRecordFile == nullptr)
	{
		return;
	}

	unsigned int rgArguments[GlideLogArgumentCap];
	va_list rgArgumentsIn;
	va_start(rgArgumentsIn, dwCount);
	unsigned int dwArgumentCount = (dwCount > GlideLogArgumentCap) ? GlideLogArgumentCap : dwCount;
	for (unsigned int iArgument = 0; iArgument < dwArgumentCount; iArgument++)
	{
		rgArguments[iArgument] = va_arg(rgArgumentsIn, unsigned int);
	}
	va_end(rgArgumentsIn);

	if (pGlideLogFile != nullptr)
	{
		dwGlideLogSequence++;
		fprintf(pGlideLogFile, "%06u %s", dwGlideLogSequence, pName);
		for (unsigned int iArgument = 0; iArgument < dwArgumentCount; iArgument++)
		{
			fprintf(pGlideLogFile, " %x", rgArguments[iArgument]);
		}
		fprintf(pGlideLogFile, "\r\n");
		fflush(pGlideLogFile);
	}

	if (pGlideDrawRecordFile == nullptr)
	{
		return;
	}

	dwGlideDrawRecordSequence++;
	fprintf(pGlideDrawRecordFile, "%06u %s", dwGlideDrawRecordSequence, pName);
	for (unsigned int iArgument = 0; iArgument < dwArgumentCount; iArgument++)
	{
		fprintf(pGlideDrawRecordFile, " %x", rgArguments[iArgument]);
	}
	fprintf(pGlideDrawRecordFile, "\r\n");
	fflush(pGlideDrawRecordFile);
}

void GlideLogRecordOpenName(const char* pName)
{
	if (pGlideLogFile != nullptr)
	{
		dwGlideLogSequence++;
		fprintf(pGlideLogFile, "%06u %s\r\n", dwGlideLogSequence, pName);
		fflush(pGlideLogFile);
	}

	if (pGlideDrawRecordFile == nullptr)
	{
		return;
	}

	dwGlideDrawRecordSequence++;
	fprintf(pGlideDrawRecordFile, "%06u %s", dwGlideDrawRecordSequence, pName);
	fGlideDrawRecordLineOpen = 1;
}

void GLIDE_API gxEnableLogging(FxBool bEnable, const char* pFileName)
{
	if (pGlideLogFile != nullptr)
	{
		fclose(pGlideLogFile);
		pGlideLogFile = nullptr;
	}
	dwGlideLogSequence = 0;
	if (bEnable == FXFALSE || pFileName == nullptr)
	{
		return;
	}
	pGlideLogFile = fopen(pFileName, "wb");
}

static unsigned int dwGlideDrawRecordVertex = 0;
static int iGlideDrawRecordCap = 0;
static int iGlideDrawRecordRequested = 0;

static char strGlideDrawRecordImageFile[260] = { 0 };


int GlideDrawRecordIsOpen()
{
	return (pGlideDrawRecordFile != nullptr) ? 1 : 0;
}

void GlideRecordDrawBegin(int iVertexCount, const int* rgiIndexList,
	int iAntialiasMask, int fWriteVertexCount)
{
	if (pGlideDrawRecordFile == nullptr || !fGlideDrawRecordLineOpen)
	{
		return;
	}

	int iRequested = (iVertexCount > 0) ? iVertexCount : 0;
	int iCap = (iRequested > GlideDrawRecordVertexCap) ? GlideDrawRecordVertexCap : iRequested;
	if (iCap == 0)
	{
		iCap = GlideDrawRecordVertexCap;
	}
	dwGlideDrawRecordVertex = 0;
	iGlideDrawRecordCap = iCap;
	iGlideDrawRecordRequested = iRequested;

	if (fWriteVertexCount)
	{
		fprintf(pGlideDrawRecordFile, " nverts %d", (iRequested > iCap) ? iCap : iRequested);
		if (rgiIndexList != nullptr)
		{
			fputs(" ilist", pGlideDrawRecordFile);
			for (int i = 0; i < iCap; i++)
			{
				fprintf(pGlideDrawRecordFile, " %d", rgiIndexList[i]);
			}
		}
	}
	if (iAntialiasMask >= 0)
	{
		fprintf(pGlideDrawRecordFile, " aa %d,%d,%d", iAntialiasMask & 1,
			(iAntialiasMask >> 1) & 1, (iAntialiasMask >> 2) & 1);
	}
}

void GlideRecordDrawVertex(const GrVertex* pVertex)
{
	if (pGlideDrawRecordFile == nullptr || !fGlideDrawRecordLineOpen)
	{
		return;
	}
	if ((int) dwGlideDrawRecordVertex >= iGlideDrawRecordCap)
	{
		return;
	}

	if (pVertex == nullptr)
	{
		fprintf(pGlideDrawRecordFile, " v%d (null)", (int) dwGlideDrawRecordVertex);
		dwGlideDrawRecordVertex++;
		return;
	}

	const GrTmuVertex* rgpTmu = pVertex->tmuvtx;
	fprintf(pGlideDrawRecordFile, " v%d %.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g",
		(int) dwGlideDrawRecordVertex,
		(double) pVertex->x, (double) pVertex->y, (double) pVertex->z,
		(double) pVertex->r, (double) pVertex->g, (double) pVertex->b,
		(double) pVertex->ooz, (double) pVertex->a, (double) pVertex->oow);
	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++)
	{
		fprintf(pGlideDrawRecordFile, ",%.9g,%.9g,%.9g", (double) rgpTmu[iUnit].sow,
			(double) rgpTmu[iUnit].tow, (double) rgpTmu[iUnit].oow);
	}
	dwGlideDrawRecordVertex++;
}

void GlideRecordDrawEnd()
{
	if (pGlideDrawRecordFile == nullptr || !fGlideDrawRecordLineOpen)
	{
		return;
	}
	if (iGlideDrawRecordRequested > iGlideDrawRecordCap)
	{
		fprintf(pGlideDrawRecordFile, " capped %d of %d", iGlideDrawRecordCap,
			iGlideDrawRecordRequested);
	}
	fprintf(pGlideDrawRecordFile, "\r\n");
	fflush(pGlideDrawRecordFile);
	fGlideDrawRecordLineOpen = 0;
}

static void WriteBoardStateTextTo(FILE* file, const char* pEntryName);

static int WriteFrontBufferImage(const char* pImageFileName);

void GLIDE_API gxBeginRecording(const char* pFileName, const char* pImageFileName)
{
	if (pGlideDrawRecordFile != nullptr)
	{
		fclose(pGlideDrawRecordFile);
		pGlideDrawRecordFile = nullptr;
	}
	fGlideDrawRecordLineOpen = 0;
	dwGlideDrawRecordSequence = 0;
	strGlideDrawRecordImageFile[0] = 0;
	if (pFileName == nullptr)
	{
		return;
	}
	pGlideDrawRecordFile = fopen(pFileName, "wb");
	if (pGlideDrawRecordFile == nullptr)
	{
		return;
	}
	if (pImageFileName != nullptr)
	{
		strcpy_s(strGlideDrawRecordImageFile, (int) sizeof(strGlideDrawRecordImageFile),
			pImageFileName);
	}
	WriteBoardStateTextTo(pGlideDrawRecordFile, "gxBeginRecording");
}

void GLIDE_API gxStopRecording()
{
	if (pGlideDrawRecordFile == nullptr)
	{
		return;
	}
	fclose(pGlideDrawRecordFile);
	pGlideDrawRecordFile = nullptr;
	if (strGlideDrawRecordImageFile[0] != 0)
	{
		WriteFrontBufferImage(strGlideDrawRecordImageFile);
		strGlideDrawRecordImageFile[0] = 0;
	}
	fGlideDrawRecordLineOpen = 0;
}

namespace
{
	struct NamedValue
	{
		int iValue;
		const char* strName;
	};

	const char* NameOfValue(const NamedValue* rgPairs, int iCount, int iValue)
	{
		for (int i = 0; i < iCount; i++) {
			if (rgPairs[i].iValue == iValue) {
				return rgPairs[i].strName;
			}
		}
		return nullptr;
	}

	template<int iTableSize>
	const char* NameOfTable(const NamedValue (&rgPairs)[iTableSize], int iValue)
	{
		return NameOfValue(rgPairs, iTableSize, iValue);
	}

	void WriteNamed(FILE* file, const char* strLabel, const NamedValue* rgPairs, int iCount, int iValue)
	{
		const char* strName = NameOfValue(rgPairs, iCount, iValue);
		if (strName != nullptr) {
			fprintf(file, "  %-40s %s (0x%x)\n", strLabel, strName, (unsigned) iValue);
		}
		else {
			fprintf(file, "  %-40s (unnamed) 0x%x\n", strLabel, (unsigned) iValue);
		}
	}

	template<int iTableSize>
	void WriteNamed(FILE* file, const char* strLabel, const NamedValue (&rgPairs)[iTableSize], int iValue)
	{
		WriteNamed(file, strLabel, (const NamedValue*) rgPairs, iTableSize, iValue);
	}

	void WriteValue(FILE* file, const char* strLabel, int iValue)
	{
		fprintf(file, "  %-40s %d\n", strLabel, iValue);
	}

	void WriteColor(FILE* file, const char* strLabel, GrColor_t dwColor)
	{
		fprintf(file, "  %-40s 0x%08x alpha %d red %d green %d blue %d\n", strLabel, (unsigned) dwColor,
			(int) ((dwColor >> 24) & 0xff), (int) ((dwColor >> 16) & 0xff), (int) ((dwColor >> 8) & 0xff),
			(int) (dwColor & 0xff));
	}

	void WriteFloat(FILE* file, const char* strLabel, float fValue)
	{
		fprintf(file, "  %-40s %.6f\n", strLabel, (double) fValue);
	}

	const NamedValue rgsCombineFunction[] = {
		{ GR_COMBINE_FUNCTION_ZERO, "GR_COMBINE_FUNCTION_ZERO" },
		{ GR_COMBINE_FUNCTION_LOCAL, "GR_COMBINE_FUNCTION_LOCAL" },
		{ GR_COMBINE_FUNCTION_LOCAL_ALPHA, "GR_COMBINE_FUNCTION_LOCAL_ALPHA" },
		{ GR_COMBINE_FUNCTION_SCALE_OTHER, "GR_COMBINE_FUNCTION_SCALE_OTHER" },
		{ GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL, "GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL" },
		{ GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL_ALPHA, "GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL_ALPHA" },
		{ GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL, "GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL" },
		{ GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL_ADD_LOCAL, "GR_COMBINE_FUNCTION_BLEND" },
		{ GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL_ADD_LOCAL_ALPHA, "GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL_ADD_LOCAL_ALPHA" },
		{ GR_COMBINE_FUNCTION_SCALE_MINUS_LOCAL_ADD_LOCAL, "GR_COMBINE_FUNCTION_BLEND_LOCAL" },
		{ GR_COMBINE_FUNCTION_SCALE_MINUS_LOCAL_ADD_LOCAL_ALPHA, "GR_COMBINE_FUNCTION_SCALE_MINUS_LOCAL_ADD_LOCAL_ALPHA" }
	};

	const NamedValue rgsCombineFactor[] = {
		{ GR_COMBINE_FACTOR_ZERO, "GR_COMBINE_FACTOR_ZERO" },
		{ GR_COMBINE_FACTOR_LOCAL, "GR_COMBINE_FACTOR_LOCAL" },
		{ GR_COMBINE_FACTOR_OTHER_ALPHA, "GR_COMBINE_FACTOR_OTHER_ALPHA" },
		{ GR_COMBINE_FACTOR_LOCAL_ALPHA, "GR_COMBINE_FACTOR_LOCAL_ALPHA" },
		{ GR_COMBINE_FACTOR_TEXTURE_ALPHA, "GR_COMBINE_FACTOR_TEXTURE_ALPHA" },
		{ GR_COMBINE_FACTOR_TEXTURE_RGB, "GR_COMBINE_FACTOR_TEXTURE_RGB" },
		{ GR_COMBINE_FACTOR_ONE, "GR_COMBINE_FACTOR_ONE" },
		{ GR_COMBINE_FACTOR_ONE_MINUS_LOCAL, "GR_COMBINE_FACTOR_ONE_MINUS_LOCAL" },
		{ GR_COMBINE_FACTOR_ONE_MINUS_OTHER_ALPHA, "GR_COMBINE_FACTOR_ONE_MINUS_OTHER_ALPHA" },
		{ GR_COMBINE_FACTOR_ONE_MINUS_LOCAL_ALPHA, "GR_COMBINE_FACTOR_ONE_MINUS_LOCAL_ALPHA" },
		{ GR_COMBINE_FACTOR_ONE_MINUS_TEXTURE_ALPHA, "GR_COMBINE_FACTOR_ONE_MINUS_TEXTURE_ALPHA" },
		{ GR_COMBINE_FACTOR_ONE_MINUS_LOD_FRACTION, "GR_COMBINE_FACTOR_ONE_MINUS_LOD_FRACTION" }
	};

	const NamedValue rgsCombineLocal[] = {
		{ GR_COMBINE_LOCAL_ITERATED, "GR_COMBINE_LOCAL_ITERATED" },
		{ GR_COMBINE_LOCAL_CONSTANT, "GR_COMBINE_LOCAL_CONSTANT" },
		{ GR_COMBINE_LOCAL_DEPTH, "GR_COMBINE_LOCAL_DEPTH" }
	};

	const NamedValue rgsCombineOther[] = {
		{ GR_COMBINE_OTHER_ITERATED, "GR_COMBINE_OTHER_ITERATED" },
		{ GR_COMBINE_OTHER_TEXTURE, "GR_COMBINE_OTHER_TEXTURE" },
		{ GR_COMBINE_OTHER_CONSTANT, "GR_COMBINE_OTHER_CONSTANT" }
	};

	const NamedValue rgsColorCombine[] = {
		{ GR_COLORCOMBINE_ZERO, "GR_COLORCOMBINE_ZERO" },
		{ GR_COLORCOMBINE_CCRGB, "GR_COLORCOMBINE_CCRGB" },
		{ GR_COLORCOMBINE_ITRGB, "GR_COLORCOMBINE_ITRGB" },
		{ GR_COLORCOMBINE_ITRGB_DELTA0, "GR_COLORCOMBINE_ITRGB_DELTA0" },
		{ GR_COLORCOMBINE_DECAL_TEXTURE, "GR_COLORCOMBINE_DECAL_TEXTURE" },
		{ GR_COLORCOMBINE_TEXTURE_TIMES_CCRGB, "GR_COLORCOMBINE_TEXTURE_TIMES_CCRGB" },
		{ GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB, "GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB" },
		{ GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB_DELTA0, "GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB_DELTA0" },
		{ GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB_ADD_ALPHA, "GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB_ADD_ALPHA" },
		{ GR_COLORCOMBINE_TEXTURE_TIMES_ALPHA, "GR_COLORCOMBINE_TEXTURE_TIMES_ALPHA" },
		{ GR_COLORCOMBINE_TEXTURE_TIMES_ALPHA_ADD_ITRGB, "GR_COLORCOMBINE_TEXTURE_TIMES_ALPHA_ADD_ITRGB" },
		{ GR_COLORCOMBINE_TEXTURE_ADD_ITRGB, "GR_COLORCOMBINE_TEXTURE_ADD_ITRGB" },
		{ GR_COLORCOMBINE_TEXTURE_SUB_ITRGB, "GR_COLORCOMBINE_TEXTURE_SUB_ITRGB" },
		{ GR_COLORCOMBINE_CCRGB_BLEND_ITRGB_ON_TEXALPHA, "GR_COLORCOMBINE_CCRGB_BLEND_ITRGB_ON_TEXALPHA" },
		{ GR_COLORCOMBINE_DIFF_SPEC_A, "GR_COLORCOMBINE_DIFF_SPEC_A" },
		{ GR_COLORCOMBINE_DIFF_SPEC_B, "GR_COLORCOMBINE_DIFF_SPEC_B" },
		{ GR_COLORCOMBINE_ONE, "GR_COLORCOMBINE_ONE" }
	};

	const NamedValue rgsAlphaSource[] = {
		{ GR_ALPHASOURCE_CC_ALPHA, "GR_ALPHASOURCE_CC_ALPHA" },
		{ GR_ALPHASOURCE_ITERATED_ALPHA, "GR_ALPHASOURCE_ITERATED_ALPHA" },
		{ GR_ALPHASOURCE_TEXTURE_ALPHA, "GR_ALPHASOURCE_TEXTURE_ALPHA" },
		{ GR_ALPHASOURCE_TEXTURE_ALPHA_TIMES_ITERATED_ALPHA, "GR_ALPHASOURCE_TEXTURE_ALPHA_TIMES_ITERATED_ALPHA" }
	};

	const NamedValue rgsBlend[] = {
		{ GR_BLEND_ZERO, "GR_BLEND_ZERO" },
		{ GR_BLEND_SRC_ALPHA, "GR_BLEND_SRC_ALPHA" },
		{ GR_BLEND_SRC_COLOR, "GR_BLEND_SRC_COLOR" },
		{ GR_BLEND_DST_ALPHA, "GR_BLEND_DST_ALPHA" },
		{ GR_BLEND_ONE, "GR_BLEND_ONE" },
		{ GR_BLEND_ONE_MINUS_SRC_ALPHA, "GR_BLEND_ONE_MINUS_SRC_ALPHA" },
		{ GR_BLEND_ONE_MINUS_SRC_COLOR, "GR_BLEND_ONE_MINUS_SRC_COLOR" },
		{ GR_BLEND_ONE_MINUS_DST_ALPHA, "GR_BLEND_ONE_MINUS_DST_ALPHA" },
		{ GR_BLEND_ALPHA_SATURATE, "GR_BLEND_ALPHA_SATURATE" }
	};

	const NamedValue rgsCmp[] = {
		{ GR_CMP_NEVER, "GR_CMP_NEVER" },
		{ GR_CMP_LESS, "GR_CMP_LESS" },
		{ GR_CMP_EQUAL, "GR_CMP_EQUAL" },
		{ GR_CMP_LEQUAL, "GR_CMP_LEQUAL" },
		{ GR_CMP_GREATER, "GR_CMP_GREATER" },
		{ GR_CMP_NOTEQUAL, "GR_CMP_NOTEQUAL" },
		{ GR_CMP_GEQUAL, "GR_CMP_GEQUAL" },
		{ GR_CMP_ALWAYS, "GR_CMP_ALWAYS" }
	};

	const NamedValue rgsDepthBufferMode[] = {
		{ GR_DEPTHBUFFER_DISABLE, "GR_DEPTHBUFFER_DISABLE" },
		{ GR_DEPTHBUFFER_ZBUFFER, "GR_DEPTHBUFFER_ZBUFFER" },
		{ GR_DEPTHBUFFER_WBUFFER, "GR_DEPTHBUFFER_WBUFFER" },
		{ GR_DEPTHBUFFER_ZBUFFER_COMPARE_TO_BIAS, "GR_DEPTHBUFFER_ZBUFFER_COMPARE_TO_BIAS" },
		{ GR_DEPTHBUFFER_WBUFFER_COMPARE_TO_BIAS, "GR_DEPTHBUFFER_WBUFFER_COMPARE_TO_BIAS" }
	};

	const NamedValue rgsCullMode[] = {
		{ GR_CULL_DISABLE, "GR_CULL_DISABLE" },
		{ GR_CULL_NEGATIVE, "GR_CULL_NEGATIVE" },
		{ GR_CULL_POSITIVE, "GR_CULL_POSITIVE" }
	};

	const NamedValue rgsDitherMode[] = {
		{ GR_DITHER_DISABLE, "GR_DITHER_DISABLE" },
		{ GR_DITHER_2x2, "GR_DITHER_2x2" },
		{ GR_DITHER_4x4, "GR_DITHER_4x4" }
	};

	const NamedValue rgsFogMode[] = {
		{ GR_FOG_DISABLE, "GR_FOG_DISABLE" },
		{ GR_FOG_WITH_ITERATED_ALPHA, "GR_FOG_WITH_ITERATED_ALPHA" },
		{ GR_FOG_WITH_TABLE, "GR_FOG_WITH_TABLE" },
		{ GR_FOG_WITH_ITERATED_Z, "GR_FOG_WITH_ITERATED_Z" }
	};

	const NamedValue rgsChromakeyMode[] = {
		{ GR_CHROMAKEY_DISABLE, "GR_CHROMAKEY_DISABLE" },
		{ GR_CHROMAKEY_ENABLE, "GR_CHROMAKEY_ENABLE" }
	};

	const NamedValue rgsBuffer[] = {
		{ GR_BUFFER_FRONTBUFFER, "GR_BUFFER_FRONTBUFFER" },
		{ GR_BUFFER_BACKBUFFER, "GR_BUFFER_BACKBUFFER" },
		{ GR_BUFFER_AUXBUFFER, "GR_BUFFER_AUXBUFFER" },
		{ GR_BUFFER_DEPTHBUFFER, "GR_BUFFER_DEPTHBUFFER" },
		{ GR_BUFFER_ALPHABUFFER, "GR_BUFFER_ALPHABUFFER" },
		{ GR_BUFFER_TRIPLEBUFFER, "GR_BUFFER_TRIPLEBUFFER" }
	};

	const NamedValue rgsColorFormat[] = {
		{ GR_COLORFORMAT_ARGB, "GR_COLORFORMAT_ARGB" },
		{ GR_COLORFORMAT_ABGR, "GR_COLORFORMAT_ABGR" },
		{ GR_COLORFORMAT_RGBA, "GR_COLORFORMAT_RGBA" },
		{ GR_COLORFORMAT_BGRA, "GR_COLORFORMAT_BGRA" }
	};

	const NamedValue rgsOrigin[] = {
		{ GR_ORIGIN_UPPER_LEFT, "GR_ORIGIN_UPPER_LEFT" },
		{ GR_ORIGIN_LOWER_LEFT, "GR_ORIGIN_LOWER_LEFT" }
	};

	const NamedValue rgsResolution[] = {
		{ GR_RESOLUTION_320x200, "GR_RESOLUTION_320x200" },
		{ GR_RESOLUTION_320x240, "GR_RESOLUTION_320x240" },
		{ GR_RESOLUTION_400x256, "GR_RESOLUTION_400x256" },
		{ GR_RESOLUTION_512x384, "GR_RESOLUTION_512x384" },
		{ GR_RESOLUTION_640x200, "GR_RESOLUTION_640x200" },
		{ GR_RESOLUTION_640x350, "GR_RESOLUTION_640x350" },
		{ GR_RESOLUTION_640x400, "GR_RESOLUTION_640x400" },
		{ GR_RESOLUTION_640x480, "GR_RESOLUTION_640x480" },
		{ GR_RESOLUTION_800x600, "GR_RESOLUTION_800x600" },
		{ GR_RESOLUTION_960x720, "GR_RESOLUTION_960x720" },
		{ GR_RESOLUTION_856x480, "GR_RESOLUTION_856x480" },
		{ GR_RESOLUTION_512x256, "GR_RESOLUTION_512x256" },
		{ GR_RESOLUTION_1024x768, "GR_RESOLUTION_1024x768" },
		{ GR_RESOLUTION_1280x1024, "GR_RESOLUTION_1280x1024" },
		{ GR_RESOLUTION_1600x1200, "GR_RESOLUTION_1600x1200" },
		{ GR_RESOLUTION_400x300, "GR_RESOLUTION_400x300" },
		{ GR_RESOLUTION_NONE, "GR_RESOLUTION_NONE" }
	};

	const NamedValue rgsRefresh[] = {
		{ GR_REFRESH_60Hz, "GR_REFRESH_60Hz" },
		{ GR_REFRESH_70Hz, "GR_REFRESH_70Hz" },
		{ GR_REFRESH_72Hz, "GR_REFRESH_72Hz" },
		{ GR_REFRESH_75Hz, "GR_REFRESH_75Hz" },
		{ GR_REFRESH_80Hz, "GR_REFRESH_80Hz" },
		{ GR_REFRESH_90Hz, "GR_REFRESH_90Hz" },
		{ GR_REFRESH_100Hz, "GR_REFRESH_100Hz" },
		{ GR_REFRESH_85Hz, "GR_REFRESH_85Hz" },
		{ GR_REFRESH_120Hz, "GR_REFRESH_120Hz" },
		{ GR_REFRESH_NONE, "GR_REFRESH_NONE" }
	};

	const NamedValue rgsHint[] = {
		{ GR_HINT_STWHINT, "GR_HINT_STWHINT" },
		{ GR_HINT_FIFOCHECKHINT, "GR_HINT_FIFOCHECKHINT" },
		{ GR_HINT_FPUPRECISION, "GR_HINT_FPUPRECISION" },
		{ GR_HINT_ALLOW_MIPMAP_DITHER, "GR_HINT_ALLOW_MIPMAP_DITHER" },
		{ GR_HINT_LFB_WRITE, "GR_HINT_LFB_WRITE" },
		{ GR_HINT_LFB_PROTECT, "GR_HINT_LFB_PROTECT" },
		{ GR_HINT_LFB_RESET, "GR_HINT_LFB_RESET" }
	};

	const NamedValue rgsTextureFormat[] = {
		{ GR_TEXFMT_8BIT, "GR_TEXFMT_8BIT (RGB 332)" },
		{ GR_TEXFMT_YIQ_422, "GR_TEXFMT_YIQ_422" },
		{ GR_TEXFMT_ALPHA_8, "GR_TEXFMT_ALPHA_8" },
		{ GR_TEXFMT_INTENSITY_8, "GR_TEXFMT_INTENSITY_8" },
		{ GR_TEXFMT_ALPHA_INTENSITY_44, "GR_TEXFMT_ALPHA_INTENSITY_44" },
		{ GR_TEXFMT_P_8, "GR_TEXFMT_P_8 (palette index)" },
		{ GR_TEXFMT_16BIT, "GR_TEXFMT_16BIT (ARGB 8332)" },
		{ GR_TEXFMT_AYIQ_8422, "GR_TEXFMT_AYIQ_8422" },
		{ GR_TEXFMT_RGB_565, "GR_TEXFMT_RGB_565" },
		{ GR_TEXFMT_ARGB_1555, "GR_TEXFMT_ARGB_1555" },
		{ GR_TEXFMT_ARGB_4444, "GR_TEXFMT_ARGB_4444" },
		{ GR_TEXFMT_ALPHA_INTENSITY_88, "GR_TEXFMT_ALPHA_INTENSITY_88" },
		{ GR_TEXFMT_AP_88, "GR_TEXFMT_AP_88 (alpha, palette index)" }
	};

	const NamedValue rgsLod[] = {
		{ GR_LOD_256, "GR_LOD_256" },
		{ GR_LOD_128, "GR_LOD_128" },
		{ GR_LOD_64, "GR_LOD_64" },
		{ GR_LOD_32, "GR_LOD_32" },
		{ GR_LOD_16, "GR_LOD_16" },
		{ GR_LOD_8, "GR_LOD_8" },
		{ GR_LOD_4, "GR_LOD_4" },
		{ GR_LOD_2, "GR_LOD_2" },
		{ GR_LOD_1, "GR_LOD_1" }
	};

	const NamedValue rgsAspect[] = {
		{ GR_ASPECT_8x1, "GR_ASPECT_8x1" },
		{ GR_ASPECT_4x1, "GR_ASPECT_4x1" },
		{ GR_ASPECT_2x1, "GR_ASPECT_2x1" },
		{ GR_ASPECT_1x1, "GR_ASPECT_1x1" },
		{ GR_ASPECT_1x2, "GR_ASPECT_1x2" },
		{ GR_ASPECT_1x4, "GR_ASPECT_1x4" },
		{ GR_ASPECT_1x8, "GR_ASPECT_1x8" }
	};

	const NamedValue rgsEvenOdd[] = {
		{ GR_MIPMAPLEVELMASK_EVEN, "GR_MIPMAPLEVELMASK_EVEN" },
		{ GR_MIPMAPLEVELMASK_ODD, "GR_MIPMAPLEVELMASK_ODD" },
		{ GR_MIPMAPLEVELMASK_BOTH, "GR_MIPMAPLEVELMASK_BOTH" }
	};

	const NamedValue rgsMipMapMode[] = {
		{ GR_MIPMAP_DISABLE, "GR_MIPMAP_DISABLE" },
		{ GR_MIPMAP_NEAREST, "GR_MIPMAP_NEAREST" },
		{ GR_MIPMAP_NEAREST_DITHER, "GR_MIPMAP_NEAREST_DITHER" }
	};

	const NamedValue rgsFilterMode[] = {
		{ GR_TEXTUREFILTER_POINT_SAMPLED, "GR_TEXTUREFILTER_POINT_SAMPLED" },
		{ GR_TEXTUREFILTER_BILINEAR, "GR_TEXTUREFILTER_BILINEAR" }
	};

	const NamedValue rgsClampMode[] = {
		{ GR_TEXTURECLAMP_WRAP, "GR_TEXTURECLAMP_WRAP" },
		{ GR_TEXTURECLAMP_CLAMP, "GR_TEXTURECLAMP_CLAMP" }
	};

	const NamedValue rgsTexCombine[] = {
		{ GR_TEXTURECOMBINE_ZERO, "GR_TEXTURECOMBINE_ZERO" },
		{ GR_TEXTURECOMBINE_DECAL, "GR_TEXTURECOMBINE_DECAL" },
		{ GR_TEXTURECOMBINE_OTHER, "GR_TEXTURECOMBINE_OTHER" },
		{ GR_TEXTURECOMBINE_ADD, "GR_TEXTURECOMBINE_ADD" },
		{ GR_TEXTURECOMBINE_MULTIPLY, "GR_TEXTURECOMBINE_MULTIPLY" },
		{ GR_TEXTURECOMBINE_SUBTRACT, "GR_TEXTURECOMBINE_SUBTRACT" },
		{ GR_TEXTURECOMBINE_DETAIL, "GR_TEXTURECOMBINE_DETAIL" },
		{ GR_TEXTURECOMBINE_DETAIL_OTHER, "GR_TEXTURECOMBINE_DETAIL_OTHER" },
		{ GR_TEXTURECOMBINE_TRILINEAR_ODD, "GR_TEXTURECOMBINE_TRILINEAR_ODD" },
		{ GR_TEXTURECOMBINE_TRILINEAR_EVEN, "GR_TEXTURECOMBINE_TRILINEAR_EVEN" },
		{ GR_TEXTURECOMBINE_ONE, "GR_TEXTURECOMBINE_ONE" }
	};

	const NamedValue rgsTexTable[] = {
		{ GR_TEXTABLE_NCC0, "GR_TEXTABLE_NCC0" },
		{ GR_TEXTABLE_NCC1, "GR_TEXTABLE_NCC1" },
		{ GR_TEXTABLE_PALETTE, "GR_TEXTABLE_PALETTE" }
	};

	const NamedValue rgsLfbWriteMode[] = {
		{ GR_LFBWRITEMODE_565, "GR_LFBWRITEMODE_565" },
		{ GR_LFBWRITEMODE_555, "GR_LFBWRITEMODE_555" },
		{ GR_LFBWRITEMODE_1555, "GR_LFBWRITEMODE_1555" },
		{ GR_LFBWRITEMODE_888, "GR_LFBWRITEMODE_888" },
		{ GR_LFBWRITEMODE_8888, "GR_LFBWRITEMODE_8888" },
		{ GR_LFBWRITEMODE_565_DEPTH, "GR_LFBWRITEMODE_565_DEPTH" },
		{ GR_LFBWRITEMODE_555_DEPTH, "GR_LFBWRITEMODE_555_DEPTH" },
		{ GR_LFBWRITEMODE_1555_DEPTH, "GR_LFBWRITEMODE_1555_DEPTH" },
		{ GR_LFBWRITEMODE_ZA16, "GR_LFBWRITEMODE_ZA16" },
		{ GR_LFBWRITEMODE_ANY, "GR_LFBWRITEMODE_ANY" }
	};

	const char* NameOfLod(int iLod)
	{
		static const char* const rgNames[] = { "256", "128", "64", "32", "16", "8", "4", "2", "1" };
		if (iLod < 0 || iLod >= (int) (sizeof(rgNames) / sizeof(rgNames[0]))) {
			return "?";
		}
		return rgNames[iLod];
	}

	struct ExportedTexture
	{
		const char* pFileName;
		int fSourceNamesChain;
		int fFileWritten;
		int fImageRead;
		int iChain;
		int iLevel;
		int iRange;
		int iMip;
		FxU32 dwLevelAddress;
		int iWidth;
		int iHeight;
		int iFormat;
		int iBytesPerTexel;
		FxU32 dwBytes;
		FxU32 dwMemoryBytes;
	};

	jmp_buf* g_pngJump = nullptr;

	void ExportPngError(png_structp png, png_const_charp message)
	{
		(void)png;
		(void)message;
		longjmp(*g_pngJump, 1);
	}

	void ExportPngWarning(png_structp png, png_const_charp message)
	{
		(void)png;
		(void)message;
	}

	int WritePngRgba(const char* pFileName, const FxU8* pbImage, int iWidth, int iHeight)
	{
		if (pFileName == nullptr || pbImage == nullptr || iWidth <= 0 || iHeight <= 0) {
			return 0;
		}

		jmp_buf jump = {};
		g_pngJump = &jump;

		png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, ExportPngError, ExportPngWarning);
		if (png == nullptr) {
			return 0;
		}

		png_infop info = png_create_info_struct(png);
		if (info == nullptr) {
			png_destroy_write_struct(&png, nullptr);
			return 0;
		}

		FILE* file = nullptr;
		if (fopen_s(&file, pFileName, "wb") != 0 || file == nullptr) {
			png_destroy_write_struct(&png, &info);
			return 0;
		}

		if (setjmp(jump)) {
			fclose(file);
			png_destroy_write_struct(&png, &info);
			return 0;
		}

		png_init_io(png, file);
		png_set_IHDR(png, info, (png_uint_32) iWidth, (png_uint_32) iHeight, 8, PNG_COLOR_TYPE_RGB_ALPHA,
			PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
		png_write_info(png, info);

		for (int iRow = 0; iRow < iHeight; iRow++) {
			png_write_row(png, (png_bytep) (pbImage + (size_t) iRow * (size_t) iWidth * 4));
		}

		png_write_end(png, info);
		fclose(file);
		png_destroy_write_struct(&png, &info);
		return 1;
	}

	void SuffixFileName(char* strName, int iNameBytes, const char* strBaseName, const char* strSuffix)
	{
		int iBase = (int) strlen(strBaseName);
		while (iBase > 0 && strBaseName[iBase] != '.') {
			iBase--;
		}
		if (iBase <= 0) {
			iBase = (int) strlen(strBaseName);
		}
		if (iBase + (int) strlen(strSuffix) + 1 > iNameBytes) {
			iBase = iNameBytes - (int) strlen(strSuffix) - 1;
		}
		if (iBase < 0) {
			iBase = 0;
		}
		snprintf(strName, iNameBytes, "%.*s%s", iBase, strBaseName, strSuffix);
	}

	void PlaneImageName(char* strName, int iNameBytes, const char* strStateName, int iPlane)
	{
		char strSuffix[32];
		sprintf(strSuffix, ".plane%d.png", iPlane);

		SuffixFileName(strName, iNameBytes, strStateName, strSuffix);
	}

	int WriteFrameBufferImagePng(const char* pFileName, const FxU16* pwImage, int iWidth, int iHeight)
	{
		const int iPixelCount = iWidth * iHeight;
		if (pFileName == nullptr || pwImage == nullptr || iPixelCount <= 0) {
			return 0;
		}

		std::vector<FxU8> rgPlaneImage((size_t) iPixelCount * 4, 0);
		for (int iPixel = 0; iPixel < iPixelCount; iPixel++) {
			FxU16 wColor = pwImage[iPixel];
			int iRed = (int) ((wColor >> 11) & 0x1f);
			int iGreen = (int) ((wColor >> 5) & 0x3f);
			int iBlue = (int) (wColor & 0x1f);
			rgPlaneImage[(size_t) iPixel * 4 + 0] = (FxU8) ((iRed << 3) | (iRed >> 2));
			rgPlaneImage[(size_t) iPixel * 4 + 1] = (FxU8) ((iGreen << 2) | (iGreen >> 4));
			rgPlaneImage[(size_t) iPixel * 4 + 2] = (FxU8) ((iBlue << 3) | (iBlue >> 2));
			rgPlaneImage[(size_t) iPixel * 4 + 3] = 255;
		}
		return WritePngRgba(pFileName, rgPlaneImage.data(), iWidth, iHeight);
	}

	void ExportTexture(GlideSst& sst, Voodoo2Board* board, int iUnit, const char* pFileName,
		FxBool bRawTextures, ExportedTexture* ptrExport)
	{
		memset(ptrExport, 0, sizeof(ExportedTexture));
		ptrExport->pFileName = pFileName;
		ptrExport->iChain = -1;
		ptrExport->iMip = -1;

		if (pFileName == nullptr || board == nullptr) {
			return;
		}

		const Voodoo2Tmu* tmu = board->Tmu(iUnit);
		if (tmu == nullptr) {
			return;
		}

		const GlideTmuState& tmuState = sst.tmuState[iUnit];
		int iChain = board->FindChain(iUnit, tmuState.dwStartAddress);
		if (iChain < 0 || iChain >= (int) tmu->rgChains.size()) {
			FILE* file = fopen(pFileName, "wb");
			if (file != nullptr) {
				fclose(file);
				ptrExport->fFileWritten = 1;
			}
			return;
		}

		const Voodoo2Tmu::Chain& chain = tmu->rgChains[(size_t) iChain];
		int iLevel = chain.iLargeLod;

		ptrExport->fSourceNamesChain = 1;
		ptrExport->iChain = iChain;
		ptrExport->iLevel = iLevel;
		ptrExport->iRange = board->ChainRangeOf(chain);
		ptrExport->iFormat = chain.iFormat;
		ptrExport->iBytesPerTexel = Voodoo2FormatBytes(chain.iFormat);
		ptrExport->dwMemoryBytes = (FxU32) tmu->rgMemory.size();
		if (chain.iMipCount > 0) {
			ptrExport->iMip = iLevel - chain.iLargeLod;
		}

		int iWidth = 0;
		int iHeight = 0;
		Voodoo2MipMapHostWH(chain.iAspectRatio, iLevel, &iWidth, &iHeight);
		ptrExport->iWidth = iWidth;
		ptrExport->iHeight = iHeight;
		ptrExport->dwLevelAddress = Voodoo2TexLevelAddress(chain.dwStartAddress, iLevel, chain.iLargeLod,
			chain.iAspectRatio, chain.iFormat, chain.dwEvenOdd);

		size_t cbLevel = (size_t) iWidth * (size_t) iHeight * (size_t) ptrExport->iBytesPerTexel;
		if (ptrExport->dwLevelAddress + cbLevel > tmu->rgMemory.size()) {
			cbLevel = (tmu->rgMemory.size() > ptrExport->dwLevelAddress)
				? tmu->rgMemory.size() - ptrExport->dwLevelAddress : 0;
		}
		ptrExport->dwBytes = (FxU32) cbLevel;

		if (bRawTextures != FXFALSE) {
			FILE* file = fopen(pFileName, "wb");
			if (file == nullptr) {
				return;
			}
			if (cbLevel > 0) {
				fwrite(&tmu->rgMemory[(size_t) ptrExport->dwLevelAddress], 1, cbLevel, file);
			}
			fclose(file);
			ptrExport->fFileWritten = 1;
			return;
		}

		if (ptrExport->iMip < 0 || ptrExport->iWidth <= 0 || ptrExport->iHeight <= 0) {
			return;
		}
		std::vector<FxU8> rgImage((size_t) ptrExport->iWidth * (size_t) ptrExport->iHeight * 4, 0);
		if (board->ReadChainLevel(iUnit, iChain, iLevel, rgImage.data(), (int) rgImage.size(),
			&ptrExport->iWidth, &ptrExport->iHeight) == 0) {
			return;
		}
		ptrExport->fImageRead = 1;
		if (WritePngRgba(pFileName, rgImage.data(), ptrExport->iWidth, ptrExport->iHeight) == 0) {
			return;
		}
		ptrExport->fFileWritten = 1;
	}

	std::vector<std::pair<int, int>> ExportChainSelection(void)
	{
		std::vector<std::pair<int, int>> rgRanges;
		const char* p = getenv("VOODOO_EXPORT_CHAINS");
		if (p == nullptr) {
			return rgRanges;
		}
		while (*p != '\0') {
			char* pEnd = nullptr;
			const long lFirst = strtol(p, &pEnd, 10);
			if (pEnd == p) {
				break;
			}
			int iFirst = (int) lFirst;
			int iLast = iFirst;
			p = pEnd;
			while (*p == ' ') {
				p++;
			}
			if (*p == '-') {
				p++;
				pEnd = nullptr;
				const long lLast = strtol(p, &pEnd, 10);
				if (pEnd == p) {
					break;
				}
				iLast = (int) lLast;
				p = pEnd;
			}
			if (iLast >= iFirst) {
				rgRanges.push_back(std::make_pair(iFirst, iLast));
			}
			while (*p != '\0' && *p != ',') {
				p++;
			}
			if (*p == ',') {
				p++;
			}
		}
		return rgRanges;
	}

	std::vector<std::string> ExportChainImages(Voodoo2Board* board, int iUnit, const char* pNameBase,
		FxBool bRawTextures)
	{
		const int iMinSide = 64;
		const int iMaxImages = 40;

		const std::vector<std::pair<int, int>> rgSelection = ExportChainSelection();

		std::vector<std::string> rgNames;
		if (pNameBase == nullptr || board == nullptr) {
			return rgNames;
		}

		const Voodoo2Tmu* tmu = board->Tmu(iUnit);
		if (tmu == nullptr) {
			return rgNames;
		}

		for (size_t iIndex = tmu->rgChains.size(); iIndex > 0 && (int) rgNames.size() < iMaxImages; iIndex--) {
			const size_t iChain = iIndex - 1;
			const Voodoo2Tmu::Chain& chain = tmu->rgChains[iChain];

			FxBool fSelected = FXFALSE;
			for (size_t iRange = 0; iRange < rgSelection.size(); iRange++) {
				if ((int) iChain >= rgSelection[iRange].first && (int) iChain <= rgSelection[iRange].second) {
					fSelected = FXTRUE;
					break;
				}
			}

			if (rgSelection.size() > 0 && !fSelected) {
				continue;
			}

			int iWidth = 0;
			int iHeight = 0;
			Voodoo2MipMapHostWH(chain.iAspectRatio, chain.iLargeLod, &iWidth, &iHeight);
			if (!fSelected && (iWidth < iMinSide || iHeight < iMinSide)) {
				continue;
			}

			char strName[512];
			char strSuffix[32];
			sprintf(strSuffix, ".chain%03d.%s", (int) iChain, (bRawTextures != FXFALSE) ? "raw" : "png");
			SuffixFileName(strName, (int) sizeof(strName), pNameBase, strSuffix);

			int iLevel = chain.iLargeLod;

			if (bRawTextures != FXFALSE) {
				size_t cbLevel = (size_t) iWidth * (size_t) iHeight * (size_t) Voodoo2FormatBytes(chain.iFormat);
				FxU32 dwLevelAddress = Voodoo2TexLevelAddress(chain.dwStartAddress, iLevel, chain.iLargeLod,
					chain.iAspectRatio, chain.iFormat, chain.dwEvenOdd);
				if (dwLevelAddress + cbLevel > tmu->rgMemory.size()) {
					cbLevel = (tmu->rgMemory.size() > dwLevelAddress) ? tmu->rgMemory.size() - dwLevelAddress : 0;
				}
				FILE* file = fopen(strName, "wb");
				if (file == nullptr) {
					continue;
				}
				if (cbLevel > 0) {
					fwrite(&tmu->rgMemory[(size_t) dwLevelAddress], 1, cbLevel, file);
				}
				fclose(file);
				rgNames.push_back(std::string(strName));
				continue;
			}

			std::vector<FxU8> rgImage((size_t) iWidth * (size_t) iHeight * 4, 0);
			if (board->ReadChainLevel(iUnit, (int) iChain, iLevel, rgImage.data(), (int) rgImage.size(),
				&iWidth, &iHeight) == 0) {
				continue;
			}
			if (WritePngRgba(strName, rgImage.data(), iWidth, iHeight) == 0) {
				continue;
			}
			rgNames.push_back(std::string(strName));
		}

		return rgNames;
	}

	void WriteTmuState(FILE* file, const Voodoo2Tmu* tmu, const GlideTmuState& tmuState,
		const ExportedTexture& exportInfo, int iSourceRange, const std::vector<std::string>& rgChainImages)
	{
		fprintf(file, "  %-40s 0x%08x\n", "source start address", (unsigned) tmuState.dwStartAddress);
		WriteValue(file, "lod set the source address sits on", iSourceRange);
		WriteNamed(file, "source even/odd mask", rgsEvenOdd, (int) tmuState.dwEvenOdd);
		fprintf(file, "  %-40s %s (%d) .. %s (%d)\n", "source level range",
			NameOfLod(tmuState.tSourceInfo.largeLod), (int) tmuState.tSourceInfo.largeLod,
			NameOfLod(tmuState.tSourceInfo.smallLod), (int) tmuState.tSourceInfo.smallLod);
		WriteNamed(file, "source aspect ratio", rgsAspect, (int) tmuState.tSourceInfo.aspectRatio);
		WriteNamed(file, "source format", rgsTextureFormat, (int) tmuState.tSourceInfo.format);
		fprintf(file, "  %-40s %p\n", "source data pointer", tmuState.tSourceInfo.data);
		fprintf(file, "  %-40s %d\n", "mip map the guTex source last named", (int) tmuState.mMipMapId);
		fprintf(file, "  %-40s %d and %d\n", "mip maps whose NCC table is in table 0 and table 1",
			(int) tmuState.rgNccMipMapId[0], (int) tmuState.rgNccMipMapId[1]);
		WriteValue(file, "the NCC table the next table download goes to", tmuState.iNextNccTable);

		WriteNamed(file, "s clamp mode", rgsClampMode, (int) tmuState.sClampMode);
		WriteNamed(file, "t clamp mode", rgsClampMode, (int) tmuState.tClampMode);
		WriteNamed(file, "mip map mode", rgsMipMapMode, (int) tmuState.mipMapMode);
		WriteValue(file, "level of detail blending", (int) tmuState.fLodBlend);
		WriteNamed(file, "minification filter", rgsFilterMode, (int) tmuState.minFilterMode);
		WriteNamed(file, "magnification filter", rgsFilterMode, (int) tmuState.magFilterMode);
		WriteNamed(file, "texture combine function", rgsTexCombine, (int) tmuState.combineFunction);
		WriteNamed(file, "texture rgb combine", rgsCombineFunction, (int) tmuState.rgbCombineFunction);
		WriteNamed(file, "texture rgb combine factor", rgsCombineFactor, (int) tmuState.rgbCombineFactor);
		WriteNamed(file, "texture alpha combine", rgsCombineFunction, (int) tmuState.alphaCombineFunction);
		WriteNamed(file, "texture alpha combine factor", rgsCombineFactor, (int) tmuState.alphaCombineFactor);
		WriteValue(file, "texture rgb combine invert", (int) tmuState.fRgbCombineInvert);
		WriteValue(file, "texture alpha combine invert", (int) tmuState.fAlphaCombineInvert);
		WriteValue(file, "detail bias", tmuState.iDetailBias);
		WriteValue(file, "detail scale", (int) tmuState.bDetailScale);
		WriteFloat(file, "detail maximum", tmuState.fDetailMax);
		WriteFloat(file, "level of detail bias", tmuState.fLodBias);
		WriteValue(file, "multibase enabled", (int) tmuState.fMultibase);
		WriteValue(file, "NCC table the unit's source names", tmuState.iNccTable);
		WriteValue(file, "NCC table the unit decodes with", tmu->iNccSelect);
		fprintf(file, "  %-40s %u of %u\n", "texture memory allocated by guTex",
			(unsigned) tmuState.dwFreeMemBase, (unsigned) exportInfo.dwMemoryBytes);

		fprintf(file, "\n  texture memory of the unit: %u chains\n", (unsigned) tmu->rgChains.size());
		for (size_t iChain = 0; iChain < tmu->rgChains.size(); iChain++) {
			const Voodoo2Tmu::Chain& chain = tmu->rgChains[iChain];
			int iLargeW = 0;
			int iLargeH = 0;
			Voodoo2MipMapHostWH(chain.iAspectRatio, chain.iLargeLod, &iLargeW, &iLargeH);
			int iDecoded = 0;
			for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
				if (chain.fLevelUsed[iLevel] != 0) {
					iDecoded++;
				}
			}
			fprintf(file, "    chain %d: start 0x%08x levels %s (%d)..%s (%d) aspect %s (%d) format %s (%d)"
				" mask 0x%x texture %dx%d of %d mip levels, %d levels decoded, registered lod set %d,"
				" region of its address %d\n",
				(int) iChain, (unsigned) chain.dwStartAddress,
				NameOfLod(chain.iLargeLod), (int) chain.iLargeLod, NameOfLod(chain.iSmallLod), (int) chain.iSmallLod,
				NameOfTable(rgsAspect, (int) chain.iAspectRatio), (int) chain.iAspectRatio,
				NameOfTable(rgsTextureFormat, (int) chain.iFormat), (int) chain.iFormat,
				(unsigned) chain.dwEvenOdd, iLargeW, iLargeH, chain.iMipCount, iDecoded, chain.iBaseRange,
				(int) (chain.dwStartAddress >> 20));
		}

		if (!rgChainImages.empty()) {
			fprintf(file, "    the largest level of every chain of the unit over %d wide, written as:\n", 64);
			for (size_t iName = 0; iName < rgChainImages.size(); iName++) {
				fprintf(file, "      %s\n", rgChainImages[iName].c_str());
			}
		}

		fprintf(file, "    the lod sets, the level of the chain each range has texels to sample"
			" ('-' for a level it has nothing to sample, which the shader reads as nothing):\n");
		for (int iRange = 0; iRange < 4; iRange++) {
			int iChain = tmu->rgRangeChain[iRange];
			const Voodoo2Tmu::Chain* ptrChain = (iChain >= 0 && iChain < (int) tmu->rgChains.size())
				? &tmu->rgChains[(size_t) iChain] : nullptr;
			fprintf(file, "    lod set %d: chain %d, levels %s..%s:", iRange, iChain,
				NameOfLod(0), NameOfLod(Voodoo2Tmu::ciLevelCount - 1));
			for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
				if (ptrChain != nullptr && ptrChain->fLevelUsed[iLevel] != 0) {
					fprintf(file, " %d", iLevel);
				}
				else {
					fprintf(file, " -");
				}
			}
			fprintf(file, "\n");
		}

		fprintf(file, "\n    the decoded levels:\n");
		for (size_t iChain = 0; iChain < tmu->rgChains.size(); iChain++) {
			const Voodoo2Tmu::Chain& chain = tmu->rgChains[iChain];
			for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
				if (chain.fLevelUsed[iLevel] == 0) {
					continue;
				}
				fprintf(file, "      chain %d level %d: level region 0x%08x %dx%d format %d\n", (int) iChain,
					iLevel, (unsigned) chain.dwLevelAddress[iLevel], chain.rgLevelWidth[iLevel],
					chain.rgLevelHeight[iLevel], chain.iLevelFormat[iLevel]);
			}
		}

		fprintf(file, "\n    the palette the paletted formats decode with (256 entries, 0x00RRGGBB):\n");
		for (int i = 0; i < 256; i++) {
			fprintf(file, "      %3d 0x%08x", i, (unsigned) tmu->tPalette.data[i]);
			if ((i % 4) == 3) {
				fprintf(file, "\n");
			}
		}

		for (int iTable = 0; iTable < 2; iTable++) {
			const GuNccTable& ncc = tmu->tNcc[iTable];
			fprintf(file, "\n    NCC table %d: yRGB", iTable);
			for (int i = 0; i < 16; i++) {
				fprintf(file, " %d", (int) ncc.yRGB[i]);
			}
			fprintf(file, "\n      iRGB");
			for (int i = 0; i < 4; i++) {
				for (int j = 0; j < 3; j++) {
					fprintf(file, " %d", (int) ncc.iRGB[i][j]);
				}
			}
			fprintf(file, "\n      qRGB");
			for (int i = 0; i < 4; i++) {
				for (int j = 0; j < 3; j++) {
					fprintf(file, " %d", (int) ncc.qRGB[i][j]);
				}
			}
			fprintf(file, "\n      packed");
			for (int i = 0; i < 12; i++) {
				fprintf(file, " 0x%08x", (unsigned) ncc.packed_data[i]);
			}
			fprintf(file, "\n");
		}

		fprintf(file, "\n  the texture file of the unit:\n");
		if (exportInfo.pFileName == nullptr) {
			fprintf(file, "    no file name was given for the unit\n");
			return;
		}
		fprintf(file, "    file %s\n", exportInfo.pFileName);
		if (exportInfo.fSourceNamesChain == 0) {
			fprintf(file, "    the unit's source address names no chain in the unit's texture memory;"
				" the file is empty\n");
			return;
		}
		fprintf(file, "    chain %d, largest level %s (%d), lod set %d, mip level %d of the chain's texture\n",
			exportInfo.iChain, NameOfLod(exportInfo.iLevel), (int) exportInfo.iLevel, exportInfo.iRange,
			exportInfo.iMip);
		fprintf(file, "    level address 0x%08x in the unit's texture memory, %dx%d texels, format %d,"
			" %d bytes per texel\n", (unsigned) exportInfo.dwLevelAddress, exportInfo.iWidth, exportInfo.iHeight,
			exportInfo.iFormat, exportInfo.iBytesPerTexel);
		if (exportInfo.fImageRead != 0) {
			fprintf(file, "    the file is the PNG of the level the unit samples, read off the chain's"
				" texture at the mip level above, %dx%d 8 bit RGBA\n", exportInfo.iWidth, exportInfo.iHeight);
		}
		else {
			fprintf(file, "    the file is the raw texels of the level: %u bytes in the format above,"
				" read with the palette above for a paletted format\n", (unsigned) exportInfo.dwBytes);
		}
		if (exportInfo.fFileWritten == 0) {
			fprintf(file, "    the file was not written\n");
		}
	}

	void WriteBoardStateText(FILE* file, GlideSst& sst, Voodoo2Board* board,
		const ExportedTexture* rgExport, const std::vector<std::string>* rgChainImages,
		FxBool bRawTextures, const char* pStateFileName, const char* pEntryName)
	{
		fprintf(file, "Glide2x board state export\n");
		fprintf(file, "==========================\n");
		fprintf(file, "The state of the board the game selected last, at the point %s\n", pEntryName);
		fprintf(file, "was called, in the groups the drawing state entry points set it by, and the\n");
		fprintf(file, "textures the two texture mapping units read at that point. The constants are\n");
		fprintf(file, "named as the SDK spells them, with their numbers after the names.\n\n");

		fprintf(file, "The library and the board:\n");
		WriteValue(file, "grGlideInit calls", sst.iGlideInitCount);
		WriteValue(file, "board the game selected", sst.iBoardSelected);
		WriteValue(file, "grSstWinOpen calls", sst.iWindowOpenCount);
		WriteNamed(file, "window resolution", rgsResolution, sst.iWindowResolution);
		WriteNamed(file, "window refresh", rgsRefresh, sst.iWindowRefresh);
		WriteNamed(file, "window color format", rgsColorFormat, sst.iWindowColorFormat);
		WriteNamed(file, "window origin", rgsOrigin, sst.iWindowOrigin);
		WriteValue(file, "color buffers", sst.iColorBuffers);
		WriteValue(file, "auxiliary buffers", sst.iAuxBuffers);
		WriteNamed(file, "drawing origin", rgsOrigin, sst.iOrigin);
		WriteValue(file, "shameless plug", sst.bShamelessPlug);
		WriteNamed(file, "last hint", rgsHint, sst.iHintType);
		fprintf(file, "  %-40s 0x%08x\n", "last hint mask", (unsigned) sst.dwHintMask);
		fprintf(file, "  %-40s %u x %u\n", "screen width x height", (unsigned) sst.ScreenWidth(),
			(unsigned) sst.ScreenHeight());
		fprintf(file, "  %-40s %d\n", "error callback installed", (sst.pfnErrorCallback != nullptr) ? 1 : 0);

		fprintf(file, "\nThe emulation extension settings:\n");
		fprintf(file, "  %-40s %s\n", "resolution mode", (sst.iResolutionMode == GX_RESOLUTION_HIGH)
			? "GX_RESOLUTION_HIGH" : "GX_RESOLUTION_NATIVE");
		WriteValue(file, "high resolution multiplier", sst.iHighScale);
		fprintf(file, "  %-40s %s\n", "presentation mode", (sst.bPresentInWindow != FXFALSE)
			? "window" : "full screen");
		fprintf(file, "  %-40s %ls\n", "window caption", sst.rgwWindowTitle);
		fprintf(file, "  %-40s %s\n", "texture memory mode", (sst.iMemoryMode == GX_MEMORY_HIGH)
			? "GX_MEMORY_HIGH" : "GX_MEMORY_NATIVE");
		fprintf(file, "  %-40s %u MiB per unit\n", "infinite mode texture memory", (unsigned) sst.dwInfiniteTextureMB);
		fprintf(file, "  %-40s %u bytes per unit\n", "texture memory the board reports",
			(unsigned) sst.TmuMemoryBytes());

		fprintf(file, "\nThe emulated board:\n");
		if (board == nullptr) {
			fprintf(file, "  the board is not open: no window was opened, so nothing is drawn\n");
		}
		else {
			fprintf(file, "  the board is open\n");
			fprintf(file, "  %-40s %d x %d\n", "native resolution", board->NativeWidth(), board->NativeHeight());
			WriteValue(file, "high resolution multiplier", board->HighScale());
			fprintf(file, "  %-40s %d x %d\n", "frame buffer", board->FrameWidth(), board->FrameHeight());
			if (board->IsOpen() == 0) {
				fprintf(file, "  %-40s %s\n", "last board open", board->LastErrorText());
			}
		}

		fprintf(file, "\nThe drawing target:\n");
		WriteNamed(file, "render buffer", rgsBuffer, sst.iRenderBuffer);
		WriteValue(file, "color mask rgb", sst.fColorMaskRgb);
		WriteValue(file, "color mask alpha", sst.fColorMaskAlpha);
		WriteNamed(file, "cull mode", rgsCullMode, sst.iCullMode);

		fprintf(file, "\nThe depth buffer:\n");
		WriteNamed(file, "depth buffer mode", rgsDepthBufferMode, sst.iDepthBufferMode);
		WriteNamed(file, "depth function", rgsCmp, sst.iDepthBufferFunction);
		WriteValue(file, "depth mask", sst.iDepthMask);
		WriteValue(file, "depth bias level", sst.iDepthBiasLevel);

		fprintf(file, "\nThe alpha:\n");
		WriteNamed(file, "alpha blend rgb source", rgsBlend, sst.iAlphaBlendRgbSource);
		WriteNamed(file, "alpha blend rgb destination", rgsBlend, sst.iAlphaBlendRgbDest);
		WriteNamed(file, "alpha blend alpha source", rgsBlend, sst.iAlphaBlendAlphaSource);
		WriteNamed(file, "alpha blend alpha destination", rgsBlend, sst.iAlphaBlendAlphaDest);
		fprintf(file, "  %-40s %s\n", "the blend writes over the destination",
			((sst.iAlphaBlendRgbSource == GR_BLEND_ONE && sst.iAlphaBlendRgbDest == GR_BLEND_ZERO
				&& sst.iAlphaBlendAlphaSource == GR_BLEND_ONE && sst.iAlphaBlendAlphaDest == GR_BLEND_ZERO)
				? "no: the blend is the board's copy" : "yes"));
		WriteNamed(file, "alpha test function", rgsCmp, sst.iAlphaTestFunction);
		WriteValue(file, "alpha test reference value", sst.iAlphaTestReferenceValue);
		WriteValue(file, "alpha controls iterated color", sst.fAlphaControlsITRGBLighting);

		fprintf(file, "\nThe chroma key and the clip window:\n");
		WriteNamed(file, "chroma key mode", rgsChromakeyMode, sst.iChromakeyMode);
		WriteColor(file, "chroma key value", sst.dwChromakeyValue);
		fprintf(file, "  %-40s %u %u .. %u %u\n", "clip window min x, min y, max x, max y",
			(unsigned) sst.dwClipMinX, (unsigned) sst.dwClipMinY, (unsigned) sst.dwClipMaxX,
			(unsigned) sst.dwClipMaxY);

		fprintf(file, "\nThe color combine:\n");
		WriteNamed(file, "gruColorCombineFunction shorthand", rgsColorCombine, sst.iColorCombineFunction);
		WriteNamed(file, "function", rgsCombineFunction, sst.iColorCombineRgbFunction);
		WriteNamed(file, "factor", rgsCombineFactor, sst.iColorCombineRgbFactor);
		WriteNamed(file, "local", rgsCombineLocal, sst.iColorCombineLocal);
		WriteNamed(file, "other", rgsCombineOther, sst.iColorCombineOther);
		WriteValue(file, "invert", sst.bColorCombineInvert);
		WriteValue(file, "flat iterated color mode", sst.bColorCombineDelta0Mode);

		fprintf(file, "\nThe alpha combine:\n");
		WriteNamed(file, "guAlphaSource shorthand", rgsAlphaSource, sst.iAlphaSource);
		WriteNamed(file, "function", rgsCombineFunction, sst.iAlphaCombineFunction);
		WriteNamed(file, "factor", rgsCombineFactor, sst.iAlphaCombineFactor);
		WriteNamed(file, "local", rgsCombineLocal, sst.iAlphaCombineLocal);
		WriteNamed(file, "other", rgsCombineOther, sst.iAlphaCombineOther);
		WriteValue(file, "invert", sst.bAlphaCombineInvert);

		fprintf(file, "\nThe effects:\n");
		WriteNamed(file, "dither mode", rgsDitherMode, sst.iDitherMode);
		WriteNamed(file, "fog mode", rgsFogMode, sst.iFogMode & 0xff);
		fprintf(file, "  %-40s 0x%x\n", "fog mode as set", (unsigned) sst.iFogMode);
		WriteColor(file, "fog color", sst.dwFogColor);
		WriteValue(file, "fog table downloads", sst.iFogTableCount);
		fprintf(file, "  fog table:");
		for (int i = 0; i < GR_FOG_TABLE_SIZE; i++) {
			if ((i % 16) == 0) {
				fprintf(file, "\n    ");
			}
			fprintf(file, " %3d", (int) sst.rgbFogTable[i]);
		}
		fprintf(file, "\n");
		WriteFloat(file, "gamma correction", sst.fGammaCorrection);
		WriteColor(file, "constant color", sst.dwConstantColor);

		fprintf(file, "\nThe frame buffer writes:\n");
		WriteValue(file, "constant alpha of the writes", (int) sst.bLfbConstantAlpha);
		WriteValue(file, "constant depth of the writes", (int) sst.wLfbConstantDepth);
		WriteValue(file, "write color swizzle bytes", sst.fLfbSwizzleBytes);
		WriteValue(file, "write color swap words", sst.fLfbSwapWords);
		WriteNamed(file, "write color format", rgsColorFormat, sst.iLfbWriteColorFormat);

		fprintf(file, "\nThe frame buffer locks:\n");
		WriteValue(file, "locks", sst.iLockCount);
		WriteValue(file, "unlocks", sst.iUnlockCount);
		WriteValue(file, "last lock type", sst.iLastLockType);
		WriteNamed(file, "last lock buffer", rgsBuffer, sst.iLastLockBuffer);
		WriteNamed(file, "last lock write mode", rgsLfbWriteMode, sst.iLastLockWriteMode);
		WriteNamed(file, "last lock origin", rgsOrigin, sst.iLastLockOrigin);
		WriteValue(file, "last lock pixel pipeline", sst.bLastLockPixelPipeline);
		WriteValue(file, "last unlock type", sst.iLastUnlockType);
		WriteNamed(file, "last unlock buffer", rgsBuffer, sst.iLastUnlockBuffer);

		fprintf(file, "\nThe buffers:\n");
		if (board != nullptr) {
			WriteValue(file, "the plane the drawing goes to", board->RenderIndex());
			WriteValue(file, "the plane the scan out shows", board->DisplayIndex());
		}
		WriteValue(file, "buffer swaps", sst.iSwapCount);
		WriteValue(file, "last swap interval", sst.iLastSwapInterval);
		WriteValue(file, "swaps in the frame rate report window", sst.iSwapReportCount);
		WriteValue(file, "buffer clears", sst.iClearCount);
		WriteColor(file, "last clear color", sst.dwClearColor);
		WriteValue(file, "last clear alpha", (int) sst.bClearAlpha);
		WriteValue(file, "last clear depth", (int) sst.wClearDepth);

		fprintf(file, "\nThe frame buffer images:\n");
		{
			int iImageWidth = (board != nullptr) ? board->ImageWidth() : 0;
			int iImageHeight = (board != nullptr) ? board->ImageHeight() : 0;
			int iRenderIndex = (board != nullptr) ? board->RenderIndex() : -1;
			int iDisplayIndex = (board != nullptr) ? board->DisplayIndex() : -1;
			int iPixelCount = iImageWidth * iImageHeight;

			fprintf(file, "  %-40s %d x %d\n", "image size", iImageWidth, iImageHeight);
			for (int iPlane = 0; iPlane < Voodoo2Planes::ciColorBuffers; iPlane++) {
				const char* strRole = (iPlane == iDisplayIndex) ? "the plane the scan out shows"
					: (iPlane == iRenderIndex) ? "the plane the drawing goes to" : "neither buffer";
				if (board != nullptr) {
					board->RefreshColorImage(iPlane);
				}
				const FxU16* pwImage = (board != nullptr) ? board->ColorImage(iPlane) : nullptr;
				if (pwImage == nullptr || iPixelCount <= 0) {
					fprintf(file, "  plane %d (%s): the board has no frame buffer image\n", iPlane, strRole);
					continue;
				}

				int iPixelsWritten = 0;
				int iFirstPixel = -1;
				unsigned long long qwColorSum = 0;
				for (int iPixel = 0; iPixel < iPixelCount; iPixel++) {
					if (pwImage[iPixel] != 0) {
						if (iFirstPixel < 0) {
							iFirstPixel = iPixel;
						}
						iPixelsWritten++;
					}
					qwColorSum += (unsigned long long) pwImage[iPixel];
				}
				fprintf(file, "  plane %d (%s): %d of %d pixels written, average 565 %u, first written pixel %d %d 0x%04x\n",
					iPlane, strRole, iPixelsWritten, iPixelCount,
					(iPixelCount > 0) ? (unsigned) (qwColorSum / (unsigned long long) iPixelCount) : 0u,
					(iFirstPixel >= 0) ? iFirstPixel % iImageWidth : -1,
					(iFirstPixel >= 0) ? iFirstPixel / iImageWidth : -1,
					(iFirstPixel >= 0) ? (unsigned) pwImage[iFirstPixel] : 0u);

				if (bRawTextures == FXFALSE) {
					char strPlaneName[260];
					PlaneImageName(strPlaneName, (int) sizeof(strPlaneName), pStateFileName, iPlane);
					if (WriteFrameBufferImagePng(strPlaneName, pwImage, iImageWidth, iImageHeight) != 0) {
						fprintf(file, "    the plane image is written to %s\n", strPlaneName);
					}
					else {
						fprintf(file, "    the plane image would not write to %s\n", strPlaneName);
					}
				}
			}
		}

		fprintf(file, "\nThe drawing:\n");
		WriteValue(file, "points drawn", (int) sst.dwPointsDrawn);
		WriteValue(file, "lines drawn", (int) sst.dwLinesDrawn);
		WriteValue(file, "triangles processed", (int) sst.dwTrisProcessed);
		WriteValue(file, "triangles drawn", (int) sst.dwTrisDrawn);
		WriteValue(file, "polygons drawn", (int) sst.dwPolygonsDrawn);
		if (board != nullptr && board->IsOpen() != 0) {
			GrSstPerfStats_t stats = {};
			board->GetPerfStats(&stats);
			fprintf(file, "  the board's counters, read for the export and reset by the read:\n");
			fprintf(file, "  %-40s %u\n", "pixels in", (unsigned) stats.pixelsIn);
			fprintf(file, "  %-40s %u\n", "pixels the chroma key rejected", (unsigned) stats.chromaFail);
			fprintf(file, "  %-40s %u\n", "pixels the depth test rejected", (unsigned) stats.zFuncFail);
			fprintf(file, "  %-40s %u\n", "pixels the alpha test rejected", (unsigned) stats.aFuncFail);
			fprintf(file, "  %-40s %u\n", "pixels out", (unsigned) stats.pixelsOut);
		}

		fprintf(file, "\nThe texture state:\n");
		WriteValue(file, "texture table downloads", sst.iTableCount);
		WriteNamed(file, "last downloaded table kind", rgsTexTable, sst.iLastTableKind);
		WriteValue(file, "mip maps allocated", sst.iMipMapCount);
		WriteValue(file, "texture source calls", sst.iSourceCount);

		fprintf(file, "\n  the mip maps of the texture memory manager: %u allocated\n", (unsigned) sst.dwFreeMipMapId);
		for (FxU32 mmid = 0; mmid < sst.dwFreeMipMapId && mmid < (FxU32) GlideSst::ciMipMapCount; mmid++) {
			const GrMipMapInfo& info = sst.rgMipMapInfo[mmid];
			if (info.valid == FXFALSE) {
				continue;
			}
			fprintf(file, "    mip map %u: unit %d %dx%d format %d mip map mode %d levels %s (%d)..%s (%d)"
				" aspect %d mask 0x%x base 0x%08x start 0x%08x\n", (unsigned) mmid, info.tmu, (int) info.width,
				(int) info.height,
				(int) info.format, (int) info.mipmap_mode, NameOfLod((int) info.lod_min), (int) info.lod_min,
				NameOfLod((int) info.lod_max), (int) info.lod_max, (int) info.aspect_ratio,
				(unsigned) info.odd_even_mask, (unsigned) info.tmu_base_address,
				(info.data != nullptr) ? (unsigned) (uintptr_t) info.data : 0u);
		}

		for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
			const Voodoo2Tmu* tmu = (board != nullptr) ? board->Tmu(iUnit) : nullptr;

			fprintf(file, "\n=== texture mapping unit %d ===\n", iUnit);
			if (tmu == nullptr) {
				fprintf(file, "  the board is not open: the unit has no texture memory\n");
				continue;
			}
			WriteTmuState(file, tmu, sst.tmuState[iUnit], rgExport[iUnit],
				board->BaseRangeOf(iUnit, sst.tmuState[iUnit].dwStartAddress), rgChainImages[iUnit]);
		}
	}
}

static void WriteBoardStateTextTo(FILE* file, const char* pEntryName)
{
	GlideSst& sst = GlideSst::Current();
	Voodoo2Board* board = sst.Voodoo();

	ExportedTexture rgExport[GLIDE_NUM_TMU];
	std::vector<std::string> rgChainImages[GLIDE_NUM_TMU];
	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
		ExportTexture(sst, board, iUnit, nullptr, FXTRUE, &rgExport[iUnit]);
		rgChainImages[iUnit] = ExportChainImages(board, iUnit, nullptr, FXTRUE);
		const Voodoo2Tmu* tmu = (board != nullptr) ? board->Tmu(iUnit) : nullptr;
		if (tmu != nullptr) {
			rgExport[iUnit].dwMemoryBytes = (FxU32) tmu->rgMemory.size();
		}
	}

	FILE* pText = tmpfile();
	if (pText == nullptr) {
		return;
	}
	WriteBoardStateText(pText, sst, board, rgExport, rgChainImages, FXTRUE, nullptr,
		pEntryName);
	fflush(pText);
	rewind(pText);
	for (int iChar = fgetc(pText); iChar != EOF; iChar = fgetc(pText)) {
		if (iChar == '\n') {
			fputc('\r', file);
		}
		fputc(iChar, file);
	}
	fclose(pText);
	fflush(file);
}

static int WriteFrontBufferImage(const char* pImageFileName)
{
	if (pImageFileName == nullptr || pImageFileName[0] == 0) {
		return 0;
	}

	Voodoo2Board* board = GlideSst::Current().Voodoo();
	if (board == nullptr) {
		return 0;
	}

	board->RefreshColorImage(board->DisplayIndex());

	const FxU16* pwImage = board->ColorImage(board->DisplayIndex());
	if (pwImage == nullptr) {
		return 0;
	}
	return WriteFrameBufferImagePng(pImageFileName, pwImage, board->ImageWidth(),
		board->ImageHeight());
}

void GLIDE_API gxExportBoardState(const char* pStateFileName, const char* pTextureFileName0,
	const char* pTextureFileName1, FxBool bRawTextures)
{
	GlideSst& sst = GlideSst::Current();
	Voodoo2Board* board = sst.Voodoo();


	static const char* pRawExport = getenv("VOODOO_EXPORT_RAW");
	if (pRawExport != nullptr && pRawExport[0] != 0) {
		bRawTextures = FXTRUE;
	}


	ExportedTexture rgExport[GLIDE_NUM_TMU];
	ExportTexture(sst, board, 0, pTextureFileName0, bRawTextures, &rgExport[0]);
	ExportTexture(sst, board, 1, pTextureFileName1, bRawTextures, &rgExport[1]);
	std::vector<std::string> rgChainImages[GLIDE_NUM_TMU];
	rgChainImages[0] = ExportChainImages(board, 0, pTextureFileName0, bRawTextures);
	rgChainImages[1] = ExportChainImages(board, 1, pTextureFileName1, bRawTextures);

	if (pStateFileName == nullptr) {
		return;
	}

	FILE* file = fopen(pStateFileName, "wb");
	if (file == nullptr) {
		return;
	}

	WriteBoardStateText(file, sst, board, rgExport, rgChainImages,
		bRawTextures, pStateFileName, "gxExportBoardState");
	fclose(file);

	if (board != nullptr && !board->DrawLog().empty())
	{
		char strDrawFile[600];
		size_t tBase = strlen(pStateFileName);
		if (tBase >= 4 && strcmp(pStateFileName + tBase - 4, ".txt") == 0)
			tBase -= 4;
		if (tBase > sizeof(strDrawFile) - 16)
			tBase = sizeof(strDrawFile) - 16;
		memcpy(strDrawFile, pStateFileName, tBase);
		strcpy(strDrawFile + tBase, "_draw.txt");

		FILE* pDrawFile = nullptr;
		fopen_s(&pDrawFile, strDrawFile, "wb");
		if (pDrawFile != nullptr)
		{
			const std::vector<Voodoo2DrawLogEntry>& vecDrawLog = board->DrawLog();
			for (size_t i = 0; i < vecDrawLog.size(); i++)
			{
				const Voodoo2DrawLogEntry& tEntry = vecDrawLog[i];
				if (tEntry.iVertexCount < 0)
				{
					fprintf(pDrawFile, "swap\n");
					continue;
				}
				fprintf(pDrawFile, "draw %d count %d aa %d clip %d,%d,%d,%d", (int) i,
					tEntry.iVertexCount, tEntry.iAaMask, tEntry.rgClip[0], tEntry.rgClip[1],
					tEntry.rgClip[2], tEntry.rgClip[3]);
				for (int iVertex = 0; iVertex < 3; iVertex++)
				{
					const GrVertex* ptrVert = &tEntry.rgVerts[iVertex];
					fprintf(pDrawFile, " v%d %g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g bx %g,%g", iVertex,
						(double) ptrVert->x, (double) ptrVert->y, (double) ptrVert->z,
						(double) ptrVert->r, (double) ptrVert->g, (double) ptrVert->b,
						(double) ptrVert->ooz, (double) ptrVert->a, (double) ptrVert->oow,
						(double) ptrVert->tmuvtx[0].sow, (double) ptrVert->tmuvtx[0].tow,
						(double) ptrVert->tmuvtx[0].oow,
						(double) tEntry.rgfBoardX[iVertex], (double) tEntry.rgfBoardY[iVertex]);
				}
				for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++)
				{
					fprintf(pDrawFile, " u%d src 0x%08x fmt %d lod %d,%d mmap %d", iUnit,
						tEntry.dwSource[iUnit], tEntry.iSourceFormat[iUnit],
						tEntry.rgSourceLod[iUnit][0], tEntry.rgSourceLod[iUnit][1],
						tEntry.iSourceMipMapId[iUnit]);
				}
				fprintf(pDrawFile, "\n");
			}
			fclose(pDrawFile);
		}
		board->ClearDrawLog();
	}
}

FxBool GLIDE_API gxCaptureBoard(const char* pFolderName)
{
	Direct3D11Display* display = GlideSst::Current().Display();
	if (display == nullptr) {
		return FXFALSE;
	}

	wchar_t rgwFolder[512] = {};
	if (pFolderName != nullptr) {
		MultiByteToWideChar(CP_UTF8, 0, pFolderName, -1, rgwFolder,
			(int) (sizeof(rgwFolder) / sizeof(rgwFolder[0])));
	}

	return (display->Capture((pFolderName != nullptr) ? rgwFolder : nullptr) != 0)
		? FXTRUE : FXFALSE;
}

void GLIDE_API gxDebugDrawOverClipWindow(FxBool bEnable)
{
	Voodoo2Board* board = GlideSst::Current().Voodoo();
	if (board == nullptr) {
		return;
	}
	board->DebugDrawOverClipWindow(bEnable ? 1 : 0);
}
#endif

#if defined(PERFORMANCE_TEST)

void GLIDE_API gxBeginPerformanceProfile(const char* pFileName)
{
	GlideSst& sst = GlideSst::Current();
	Voodoo2Board* board = sst.Voodoo();
	if (pFileName == nullptr || board == nullptr) {
		return;
	}

	int iWindowWidth = 0;
	int iWindowHeight = 0;
	Direct3D11Display* display = sst.Display();
	if (display != nullptr) {
		HWND window = display->GetWindowHandle();
		RECT tClientRect = {};
		if (window != nullptr && GetClientRect(window, &tClientRect) != 0) {
			iWindowWidth = tClientRect.right - tClientRect.left;
			iWindowHeight = tClientRect.bottom - tClientRect.top;
		}
	}

	GlideProfileBegin(pFileName, board->FrameWidth(), board->FrameHeight(), board->HighScale(),
		iWindowWidth, iWindowHeight, board->ProfileFrameNumber());
}

void GLIDE_API gxStopPerformanceProfile(void)
{
	GlideProfileEnd();
}

#endif
