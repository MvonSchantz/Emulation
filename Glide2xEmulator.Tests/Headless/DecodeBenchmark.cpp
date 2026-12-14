#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <vector>

#include <windows.h>

#include "glide.h"
#include "glideext.h"
#include "glideutl.h"

#include "Direct3D11Emulation.h"

#include "HeadlessChecks.h"

#if defined(PERFORMANCE_TEST)

static const int ciBenchmarkFrames = 90;
static const char* const strDecodeProfileFile = "decodebenchmark_profile.txt";

struct FormatCase
{
	int iFormat;
	const char* strName;
};

static const FormatCase rgFormatCases[] = {
	{ GR_TEXFMT_P_8, "P_8" },
	{ GR_TEXFMT_AP_88, "AP_88" },
	{ GR_TEXFMT_YIQ_422, "YIQ_422" },
	{ GR_TEXFMT_AYIQ_8422, "AYIQ_8422" },
	{ GR_TEXFMT_RGB_565, "RGB_565" },
	{ GR_TEXFMT_ALPHA_INTENSITY_88, "ALPHA_INTENSITY_88" },
	{ GR_TEXFMT_8BIT, "8BIT" },
};
static const int ciFormatCases = static_cast<int>(sizeof(rgFormatCases) / sizeof(rgFormatCases[0]));

static const int ciLargeLod = GR_LOD_256;
static const int ciSmallLod = GR_LOD_1;

static void DecodeBenchmarkErrorPrinter(const char* strText, FxBool bFatal)
{
	printf("Glide error%s: %s\n", bFatal ? " (fatal)" : "", strText);
}

static unsigned long long FormatBytes(int iFormat)
{
	return (iFormat >= GR_TEXFMT_16BIT) ? 2ULL : 1ULL;
}

static unsigned long long DecodedBytesOf(unsigned long long qwTexels)
{
	return qwTexels * 4ULL;
}

static void PrintDecodeSummarySections()
{
	FILE* pFile = fopen(strDecodeProfileFile, "rb");
	if (pFile == nullptr) {
		printf("decode benchmark: the profile report '%s' is not there\n", strDecodeProfileFile);
		return;
	}

	char rgLine[512];
	int fSummary = 0;
	while (fgets(rgLine, sizeof(rgLine), pFile) != nullptr) {
		const char* pText = rgLine;
		while (*pText == ' ') {
			pText++;
		}
		if (strncmp(pText, "summary section ", 16) == 0) {
			fSummary = 1;
			printf("  %s", pText);
			continue;
		}
		if (strncmp(pText, "section ", 8) == 0) {
			fSummary = 0;
			continue;
		}
		if (fSummary == 0) {
			continue;
		}
		if (strncmp(pText, "zone", 4) == 0
			&& (strstr(pText, "TexDecodeLevel") != nullptr
				|| strstr(pText, "TexUploadLevels") != nullptr
				|| strstr(pText, "TexDownloadMipMap") != nullptr)) {
			printf("  %s", pText);
		}
	}
	fclose(pFile);
}

int RunDecodeBenchmark()
{
	printf("decode benchmark: %d frames of one %d..%d 1x1 chain per format, profile report in '%s'\n",
		ciBenchmarkFrames, ciLargeLod, ciSmallLod, strDecodeProfileFile);

	grErrorSetCallback(DecodeBenchmarkErrorPrinter);

	GlideSst::SetHeadless(FXTRUE);
	printf("decode benchmark: headless = %d\n", Direct3D11Display::IsHeadless());

	grGlideInit();
	grSstSelect(0);

	GrHwConfiguration hw;
	if (!grSstQueryHardware(&hw)) {
		printf("decode benchmark: the board answered no hardware\n");
		return 1;
	}
	if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
		GR_ORIGIN_UPPER_LEFT, 2, 1)) {
		printf("decode benchmark: grSstWinOpen FAILED\n");
		return 1;
	}

	grColorMask(FXTRUE, FXFALSE);

	const FxU32 dwAddress = grTexMinAddress(0);
	printf("decode benchmark: the board opened, texture memory from 0x%08x to 0x%08x\n",
		(unsigned) dwAddress, (unsigned) grTexMaxAddress(0));

	remove(strDecodeProfileFile);

	for (int iCase = 0; iCase < ciFormatCases; iCase++) {
		const int iFormat = rgFormatCases[iCase].iFormat;

		GrTexInfo info = {};
		info.largeLod = static_cast<GrLOD_t>(ciLargeLod);
		info.smallLod = static_cast<GrLOD_t>(ciSmallLod);
		info.aspectRatio = GR_ASPECT_1x1;
		info.format = static_cast<GrTextureFormat_t>(iFormat);
		const FxU32 dwRequired = grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &info);
		std::vector<FxU8> rgImage(dwRequired, 0);
		for (size_t i = 0; i < rgImage.size(); i++) {
			rgImage[i] = static_cast<FxU8>((i * 7u) + (i >> 3));
		}
		info.data = rgImage.data();

		const unsigned long long qwTexels = static_cast<unsigned long long>(dwRequired)
			/ FormatBytes(iFormat);

		gxBeginPerformanceProfile(strDecodeProfileFile);

		LARGE_INTEGER tStart;
		LARGE_INTEGER tStop;
		LARGE_INTEGER tFrequency;
		QueryPerformanceFrequency(&tFrequency);
		QueryPerformanceCounter(&tStart);
		for (int iFrame = 0; iFrame < ciBenchmarkFrames; iFrame++) {
			grTexDownloadMipMap(0, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &info);
			grBufferSwap(0);
		}
		QueryPerformanceCounter(&tStop);

		gxStopPerformanceProfile();

		const double fMsPerFrame = (static_cast<double>(tStop.QuadPart - tStart.QuadPart) * 1000.0)
			/ static_cast<double>(tFrequency.QuadPart) / static_cast<double>(ciBenchmarkFrames);
		printf("format %-18s %3llu bytes a texel, %8lu texels a chain, %8llu decoded bytes a chain, "
			"wall %7.3f ms a frame\n", rgFormatCases[iCase].strName, FormatBytes(iFormat),
			(unsigned long) qwTexels, DecodedBytesOf(qwTexels), fMsPerFrame);
	}

	printf("decode benchmark: the profile's own summary of every section\n");
	PrintDecodeSummarySections();
	return 0;
}

#else

int RunDecodeBenchmark()
{
	printf("decode benchmark: this build defines no PERFORMANCE_TEST, so the layer has no profile to measure the decode with\n");
	return 0;
}

#endif
