#include <windows.h>

#include <conio.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "glide.h"
#include "glideext.h"

#include "PerformanceScene.h"
#include "PerformanceTextures.h"
#include "PerformanceTimer.h"

namespace
{
	const int cifDefaultFrames = 600;
	const int cifDefaultTextures = 20;
	const int cifDefaultTextureSize = 128;
	const int cifDefaultTriangles = 500;
	const int cifDefaultReportPeriod = 120;
	const int cifDefaultScaling = 2;

	const int cifMaxFrames = 1000000;
	const int cifMaxTextures = 64;
	const int cifMaxReportPeriod = 1000000;
	const int cifCaptureFolderSize = 512;

	const int cifTextureCountPerAlphaTexture = 5;
	const int cifBaseSizeOfAlphaSize = 2;

	const char* const astrGeneratePhase = "procedural texture generation";
	const char* const astrDownloadPhase = "texture download";
	const char* const astrSwapPhase = "buffer swap";
	const char* const astrFramePhase = "frame total";

	const struct
	{
		const char* strName;
		int iResolution;
		int iWidth;
		int iHeight;
	}
	rgResolutionTable[] = {
		{ "320x200", GR_RESOLUTION_320x200, 320, 200 },
		{ "320x240", GR_RESOLUTION_320x240, 320, 240 },
		{ "400x256", GR_RESOLUTION_400x256, 400, 256 },
		{ "400x300", GR_RESOLUTION_400x300, 400, 300 },
		{ "512x256", GR_RESOLUTION_512x256, 512, 256 },
		{ "512x384", GR_RESOLUTION_512x384, 512, 384 },
		{ "640x200", GR_RESOLUTION_640x200, 640, 200 },
		{ "640x350", GR_RESOLUTION_640x350, 640, 350 },
		{ "640x400", GR_RESOLUTION_640x400, 640, 400 },
		{ "640x480", GR_RESOLUTION_640x480, 640, 480 },
		{ "800x600", GR_RESOLUTION_800x600, 800, 600 },
		{ "856x480", GR_RESOLUTION_856x480, 856, 480 },
		{ "960x720", GR_RESOLUTION_960x720, 960, 720 },
		{ "1024x768", GR_RESOLUTION_1024x768, 1024, 768 },
		{ "1280x1024", GR_RESOLUTION_1280x1024, 1280, 1024 },
		{ "1600x1200", GR_RESOLUTION_1600x1200, 1600, 1200 }
	};
	const int cifResolutionCount = (int) (sizeof(rgResolutionTable) / sizeof(rgResolutionTable[0]));

	struct ProgramOptions
	{
		int iFrames;
		int iTextures;
		int iTextureSize;
		int iTriangles;
		int iReportPeriod;
		int iResolution;
		int iResolutionWidth;
		int iResolutionHeight;
		int iResolutionMode;
		int iHighResolutionScaling;
		int iRegeneratePeriod;
		int iRedownloadPeriod;
		int iCaptureFrame;
		int iWindowScissor;
		int iWholePixelCorners;
		const char* strCaptureFolder;
		const char* strLogPath;
		const char* strCsvPath;
	};

	void PrintUsage()
	{
		printf("PerformanceTest - measures the Glide2x emulation pipeline on a moving scene of\n"
			"triangles and procedurally generated textures, presented in a window.\n\n"
			"Usage: PerformanceTest [-n frames] [-t textures] [-s texture size] [-g triangles]\n"
			"                     [-r resolution] [-p report period]\n"
			"                     [-m resolution mode] [-z high resolution scaling]\n"
			"                     [-e regenerate period] [-d redownload period]\n"
			"                     [-k capture frame] [-w capture folder] [-i whole pixel corners]\n"
			"                     [-l glide log path] [-c report csv path] [-h]\n\n"
			"  -n frames                   Frames the program draws. Default %d, 1 to %d.\n"
			"  -t textures                 Textures of the generated set, of every five of them\n"
			"                              one carrying alpha. Default %d, %d to %d.\n"
			"  -s texture size             Width and height of the largest mip level of the\n"
			"                              tiles, a power of two from 16 to 256. Default %d, in\n"
			"                              half this size the textures that carry alpha.\n"
			"  -g triangles                Triangles the scene draws every frame, an even number,\n"
			"                              spread over the blending mode groups in proportion.\n"
			"                              Default %d, %d to %d.\n"
			"  -r resolution               Resolution the board opens at: 320x200, 320x240,\n"
			"                              400x256, 400x300, 512x256, 512x384, 640x200, 640x350,\n"
			"                              640x400, 640x480, 800x600, 856x480, 960x720, 1024x768,\n"
			"                              1280x1024, 1600x1200. Default 640x480.\n"
			"  -p report period            Frames between reports. Default %d, 1 to %d.\n"
			"  -m resolution mode          0 renders at the opened resolution, 1 renders at the\n"
			"                              opened resolution times the scaling. Default 0.\n"
			"  -z high resolution scaling  Multiplier of the high resolution mode, 1 to 4.\n"
			"                              Default %d.\n"
			"  -e regenerate period        Frames between runs of the texture generator, 0\n"
			"                              generating once at the start. Default 0.\n"
			"  -d redownload period        Frames between runs of the texture download, 0\n"
			"                              downloading once at the start. Default 0.\n"
			"  -k capture frame            Writes the frame the board presents at this frame of\n"
			"                              the run, 1 the first, as a PNG the board's own display\n"
			"                              writes - the pixels of the surface it scans out. A run\n"
			"                              of the capture is a debug build run: the release build\n"
			"                              captures nothing. Default 0, which captures nothing.\n"
			"  -x scissor mode             0 draws every triangle over the box of its own pixels,\n"
			"                              the box the board's span fill reaches, which is what the\n"
			"                              board has to rasterize for it. 1 draws every triangle\n"
			"                              over the clip window, which is what the layer evaluated\n"
			"                              before it narrowed the scissor to the box - a debug\n"
			"                              build run: the release build has no window path.\n"
			"                              Default 0.\n"
			"  -i whole pixel corners      0 draws the projected corners as the projection gives\n"
			"                              them. 1 snaps them to whole pixels, the grid a blit's\n"
			"                              rectangles are cut on, which is the grid the board's\n"
			"                              rasterizer runs its cheap edge tie test on. Default 0.\n"
			"  -w capture folder           Folder the capture goes to. Default the current\n"
			"                              folder.\n"
			"  -l glide log path           Writes the call log of the layer to this file.\n"
			"  -c report csv path          Writes every report to this file as comma separated\n"
			"                              lines.\n"
			"  -h                          Prints this help.\n\n"
			"Any key ends the run. Reports go to the console.\n",
			cifDefaultFrames, cifMaxFrames,
			cifDefaultTextures, cifTextureCountPerAlphaTexture, cifMaxTextures,
			cifDefaultTextureSize,
			cifDefaultTriangles, 2 * SceneGroupKindCount, cifMaxFrames,
			cifDefaultReportPeriod, cifMaxReportPeriod,
			cifDefaultScaling);
	}

	int ParseWholeNumber(const char* strValue, int* ptrValue)
	{
		if (strValue == NULL || strValue[0] == '\0')
		{
			return 0;
		}

		char* ptrEnd = NULL;
		long lValue = strtol(strValue, &ptrEnd, 10);
		if (ptrEnd == NULL || *ptrEnd != '\0' || lValue < 0 || lValue > cifMaxFrames)
		{
			return 0;
		}

		*ptrValue = (int) lValue;
		return 1;
	}

	int ParseResolution(const char* strValue, ProgramOptions& options)
	{
		for (int i = 0; i < cifResolutionCount; i++)
		{
			if (_stricmp(strValue, rgResolutionTable[i].strName) == 0)
			{
				options.iResolution = rgResolutionTable[i].iResolution;
				options.iResolutionWidth = rgResolutionTable[i].iWidth;
				options.iResolutionHeight = rgResolutionTable[i].iHeight;
				return 1;
			}
		}
		return 0;
	}

	int SizeIsPowerOfTwo(int iSize)
	{
		return ((iSize & (iSize - 1)) == 0);
	}

	int ParseOptions(int argc, char* argv[], ProgramOptions& options)
	{
		options.iFrames = cifDefaultFrames;
		options.iTextures = cifDefaultTextures;
		options.iTextureSize = cifDefaultTextureSize;
		options.iTriangles = cifDefaultTriangles;
		options.iReportPeriod = cifDefaultReportPeriod;
		options.iResolution = rgResolutionTable[9].iResolution;
		options.iResolutionWidth = rgResolutionTable[9].iWidth;
		options.iResolutionHeight = rgResolutionTable[9].iHeight;
		options.iResolutionMode = GX_RESOLUTION_NATIVE;
		options.iHighResolutionScaling = cifDefaultScaling;
		options.iRegeneratePeriod = 0;
		options.iRedownloadPeriod = 0;
		options.iCaptureFrame = 0;
		options.iWindowScissor = 0;
		options.iWholePixelCorners = 0;
		options.strCaptureFolder = NULL;
		options.strLogPath = NULL;
		options.strCsvPath = NULL;

		for (int iArgument = 1; iArgument < argc; iArgument++)
		{
			char* ptrArgument = argv[iArgument];
			if (ptrArgument[0] != '-' || ptrArgument[1] == '\0' || ptrArgument[2] != '\0')
			{
				printf("Unknown argument '%s': every argument is one option letter after a dash.\n",
					ptrArgument);
				return 0;
			}

			char strOption = (char) (ptrArgument[1] | 0x20);
			if (strOption == 'h')
			{
				return 1;
			}

			if (strOption == 'l' || strOption == 'c' || strOption == 'w')
			{
				if (iArgument + 1 >= argc)
				{
					printf("Option -%c needs a file path after it.\n", strOption);
					return 0;
				}
				if (strOption == 'l')
				{
					options.strLogPath = argv[iArgument + 1];
				}
				else if (strOption == 'c')
				{
					options.strCsvPath = argv[iArgument + 1];
				}
				else
				{
					options.strCaptureFolder = argv[iArgument + 1];
				}
				iArgument++;
				continue;
			}

			if (strOption == 'r')
			{
				if (iArgument + 1 >= argc || !ParseResolution(argv[iArgument + 1], options))
				{
					printf("Option -r needs a resolution the board can open: 320x200, 320x240, "
						"400x256, 400x300, 512x256, 512x384, 640x200, 640x350, 640x400, 640x480, "
						"800x600, 856x480, 960x720, 1024x768, 1280x1024 or 1600x1200.\n");
					return 0;
				}
				iArgument++;
				continue;
			}

			int iValue = 0;
			if (iArgument + 1 >= argc || !ParseWholeNumber(argv[iArgument + 1], &iValue))
			{
				printf("Option -%c needs a whole number of 0 to %d after it.\n", strOption, cifMaxFrames);
				return 0;
			}
			iArgument++;

			if (strOption == 'n')
			{
				options.iFrames = iValue;
			}
			else if (strOption == 't')
			{
				options.iTextures = iValue;
			}
			else if (strOption == 's')
			{
				options.iTextureSize = iValue;
			}
			else if (strOption == 'g')
			{
				options.iTriangles = iValue;
			}
			else if (strOption == 'p')
			{
				options.iReportPeriod = iValue;
			}
			else if (strOption == 'm')
			{
				options.iResolutionMode = iValue;
			}
			else if (strOption == 'z')
			{
				options.iHighResolutionScaling = iValue;
			}
			else if (strOption == 'e')
			{
				options.iRegeneratePeriod = iValue;
			}
			else if (strOption == 'd')
			{
				options.iRedownloadPeriod = iValue;
			}
			else if (strOption == 'k')
			{
				options.iCaptureFrame = iValue;
			}
			else if (strOption == 'x')
			{
				options.iWindowScissor = iValue;
			}
			else if (strOption == 'i')
			{
				options.iWholePixelCorners = iValue;
			}
			else
			{
				printf("Unknown option '-%c': the options are -n, -t, -s, -g, -r, -p, -m, "
					"-z, -e, -d, -k, -x, -i, -w, -l, -c and -h.\n", strOption);
				return 0;
			}
		}

		if (options.iFrames < 1 || options.iFrames > cifMaxFrames)
		{
			printf("The frame count must be 1 to %d.\n", cifMaxFrames);
			return 0;
		}
		if (options.iTextures < cifTextureCountPerAlphaTexture || options.iTextures > cifMaxTextures)
		{
			printf("The texture count must be %d to %d: the set needs at least one texture that "
				"carries alpha, and the texture memory of the board holds no more.\n",
				cifTextureCountPerAlphaTexture, cifMaxTextures);
			return 0;
		}
		if (!SizeIsPowerOfTwo(options.iTextureSize)
			|| options.iTextureSize < 16 || options.iTextureSize > 256)
		{
			printf("The texture size must be a power of two from 16 to 256.\n");
			return 0;
		}
		if (options.iTriangles < 2 * SceneGroupKindCount || (options.iTriangles & 1) != 0)
		{
			printf("The triangle count must be an even number of at least %d: two triangles per "
				"quad, and at least one quad in every blending mode group.\n", 2 * SceneGroupKindCount);
			return 0;
		}
		if (options.iReportPeriod < 1 || options.iReportPeriod > cifMaxReportPeriod)
		{
			printf("The report period must be 1 to %d.\n", cifMaxReportPeriod);
			return 0;
		}
		if (options.iResolutionMode != GX_RESOLUTION_NATIVE && options.iResolutionMode != GX_RESOLUTION_HIGH)
		{
			printf("The resolution mode must be 0 (native) or 1 (high).\n");
			return 0;
		}
		if (options.iHighResolutionScaling < 1 || options.iHighResolutionScaling > 4)
		{
			printf("The high resolution scaling must be 1 to 4.\n");
			return 0;
		}
		if (options.iWindowScissor != 0 && options.iWindowScissor != 1)
		{
			printf("The scissor mode must be 0 (every triangle over its own box) or 1 (every "
				"triangle over the clip window).\n");
			return 0;
		}
		if (options.iWholePixelCorners != 0 && options.iWholePixelCorners != 1)
		{
			printf("The whole pixel corner mode must be 0 (the projected corners as they come) "
				"or 1 (the corners snapped to whole pixels, the grid a blit's rectangles are cut "
				"on).\n");
			return 0;
		}
		if (options.iRegeneratePeriod > options.iFrames)
		{
			printf("The regenerate period must not be more than the frame count.\n");
			return 0;
		}
		if (options.iRedownloadPeriod > options.iFrames)
		{
			printf("The redownload period must not be more than the frame count.\n");
			return 0;
		}
		if (options.iCaptureFrame > options.iFrames)
		{
			printf("The capture frame must be 0 (no capture) or a frame of the run, so 1 to %d.\n",
				options.iFrames);
			return 0;
		}
		if (options.strCaptureFolder != NULL && strlen(options.strCaptureFolder) > cifCaptureFolderSize - 2)
		{
			printf("The capture folder must be at most %d characters.\n", cifCaptureFolderSize - 2);
			return 0;
		}

		return 2;
	}

	const char* BoardTypeName(GrSstType iType)
	{
		if (iType == GR_SSTTYPE_VOODOO)
		{
			return "Voodoo";
		}
		if (iType == GR_SSTTYPE_Voodoo2)
		{
			return "Voodoo2";
		}
		if (iType == GR_SSTTYPE_SST96)
		{
			return "SST-96";
		}
		if (iType == GR_SSTTYPE_AT3D)
		{
			return "AT3D";
		}
		return "unknown";
	}

	void PrintGlideError(const char* strMessage, FxBool fFatal)
	{
		printf("Glide: %s%s\n", strMessage, fFatal ? " (fatal)" : "");
		fflush(stdout);
	}

	void PrintReport(PerformanceTimer& timer, const ProgramOptions& options, int iFramesReported,
		double fMillisecondsReported, FILE* ptrCsv)
	{
		GrSstPerfStats_t stats;
		FxU32 dwTrianglesProcessed = 0;
		FxU32 dwTrianglesDrawn = 0;
		grSstPerfStats(&stats);
		grTriStats(&dwTrianglesProcessed, &dwTrianglesDrawn);

		double fFrames = (double) iFramesReported;

		printf("report: %d frames in %.1f ms: %.2f frames per second, %.3f ms per frame; "
			"%dx%d, %s mode, scaling %d\n",
			iFramesReported, fMillisecondsReported, 1000.0 * fFrames / fMillisecondsReported,
			fMillisecondsReported / fFrames,
			options.iResolutionWidth, options.iResolutionHeight,
			(options.iResolutionMode == GX_RESOLUTION_NATIVE) ? "native" : "high",
			options.iHighResolutionScaling);
		printf("  board: %u pixels processed, %u pixels drawn, %u rejected by the chroma key, "
			"%u by the depth test, %u by the alpha test; %u triangles processed, %u drawn\n",
			stats.pixelsIn, stats.pixelsOut, stats.chromaFail, stats.zFuncFail, stats.aFuncFail,
			dwTrianglesProcessed, dwTrianglesDrawn);
		printf("  %-30s %9s %9s %9s %9s %9s %9s\n",
			"phase", "runs", "ms/run", "ms/frame", "total ms", "fastest", "slowest");

		for (int iPhase = 0; iPhase < timer.PhaseCount(); iPhase++)
		{
			printf("  %-30s %9lld %9.4f %9.4f %9.3f %9.4f %9.4f\n",
				timer.PhaseName(iPhase), timer.Runs(iPhase), timer.Mean(iPhase),
				timer.Total(iPhase) / fFrames, timer.Total(iPhase),
				timer.Fastest(iPhase), timer.Slowest(iPhase));

			if (ptrCsv != NULL)
			{
				fprintf(ptrCsv, "%d,%s,%lld,%.6f,%.6f,%.6f,%.6f,%.6f\n",
					iFramesReported, timer.PhaseName(iPhase), timer.Runs(iPhase), timer.Mean(iPhase),
					timer.Total(iPhase) / fFrames, timer.Total(iPhase),
					timer.Fastest(iPhase), timer.Slowest(iPhase));
			}
		}
		fflush(stdout);

		grSstResetPerfStats();
		grResetTriStats();
	}
}

int main(int argc, char* argv[])
{
	ProgramOptions options;
	int iParseResult = ParseOptions(argc, argv, options);
	if (iParseResult == 0)
	{
		PrintUsage();
		return 1;
	}
	if (iParseResult == 1)
	{
		PrintUsage();
		return 0;
	}

	char strCaptureFolder[cifCaptureFolderSize] = ".";
	if (options.strCaptureFolder != NULL && options.strCaptureFolder[0] != '\0')
	{
		lstrcpynA(strCaptureFolder, options.strCaptureFolder, cifCaptureFolderSize);
		char cLastCharacter = strCaptureFolder[strlen(strCaptureFolder) - 1];
		if (cLastCharacter != '\\' && cLastCharacter != '/')
		{
			strncat_s(strCaptureFolder, "\\", _TRUNCATE);
		}
	}
	if (options.iCaptureFrame > 0)
	{
		int iFolderResult = SHCreateDirectoryExA(NULL, strCaptureFolder, NULL);
		if (iFolderResult != ERROR_SUCCESS && iFolderResult != ERROR_ALREADY_EXISTS)
		{
			printf("The capture folder '%s' would not be created: %d\n", strCaptureFolder, iFolderResult);
			return 1;
		}
	}

	int iAlphaCount = options.iTextures / cifTextureCountPerAlphaTexture;
	int iBaseCount = options.iTextures - iAlphaCount;
	int iAlphaSize = options.iTextureSize / cifBaseSizeOfAlphaSize;
	if (iAlphaSize < 16)
	{
		iAlphaSize = 16;
	}

	printf("PerformanceTest: %d frames, %d triangles a frame, %d textures (%d x %d tiles, %d x "
		"%d textures that carry alpha), %dx%d, %s mode, scaling %d\n",
		options.iFrames, options.iTriangles, options.iTextures,
		iBaseCount, options.iTextureSize, iAlphaCount, iAlphaSize,
		options.iResolutionWidth, options.iResolutionHeight,
		(options.iResolutionMode == GX_RESOLUTION_NATIVE) ? "native" : "high",
		options.iHighResolutionScaling);
	fflush(stdout);

	gxSetWindowMode(FXTRUE);
	gxSetResolutionMode(options.iResolutionMode);
	gxSetHighResolutionScaling(options.iHighResolutionScaling);
	gxSetMemoryMode(GX_MEMORY_NATIVE, 0);
#if _DEBUG
	if (options.strLogPath != NULL)
	{
		gxEnableLogging(FXTRUE, options.strLogPath);
	}
#endif

	PerformanceTimer timer;
	LARGE_INTEGER liFrequency;
	QueryPerformanceFrequency(&liFrequency);
	printf("  performance counter: %lld ticks per second, %.6f ms per tick\n",
		liFrequency.QuadPart, timer.TickMilliseconds());
	fflush(stdout);

	grGlideInit();
	grErrorSetCallback(PrintGlideError);

	GrHwConfiguration hwconfig;
	if (!grSstQueryHardware(&hwconfig))
	{
		printf("The board would not answer the hardware query.\n");
		return 1;
	}
	printf("  board: %d board%s, %s, %d texture mapping units of %d Mbyte of texture memory, "
		"%d Mbyte of frame buffer memory\n",
		hwconfig.num_sst, (hwconfig.num_sst == 1) ? "" : "s",
		BoardTypeName(hwconfig.SSTs[0].type), hwconfig.SSTs[0].sstBoard.Voodoo2Config.nTexelfx,
		hwconfig.SSTs[0].sstBoard.Voodoo2Config.tmuConfig[0].tmuRam,
		hwconfig.SSTs[0].sstBoard.Voodoo2Config.fbRam);

	grSstSelect(0);
	if (!grSstWinOpen(0, (GrScreenResolution_t) options.iResolution, GR_REFRESH_60Hz,
		GR_COLORFORMAT_ABGR, GR_ORIGIN_UPPER_LEFT, 2, 1))
	{
		printf("The board would not open at %dx%d.\n",
			options.iResolutionWidth, options.iResolutionHeight);
		return 1;
	}

	int iScreenWidth = (int) grSstScreenWidth();
	int iScreenHeight = (int) grSstScreenHeight();
	printf("  the board opened at %dx%d, the frame buffer the program projects into is %dx%d\n",
		iScreenWidth, iScreenHeight, iScreenWidth, iScreenHeight);

	if (options.iWindowScissor != 0) {
#if defined(_DEBUG)
		gxDebugDrawOverClipWindow(FXTRUE);
		printf("  scissor: every triangle evaluated over the clip window\n");
#else
		printf("  scissor: the clip window path is compiled out of the release build, every "
			"triangle is evaluated over its own box\n");
#endif
	}
	fflush(stdout);

	PerformanceTextures textures(iBaseCount, options.iTextureSize, GR_TEXFMT_RGB_565,
		iAlphaCount, iAlphaSize, GR_TEXFMT_ALPHA_INTENSITY_88);
	if (!textures.IsValid())
	{
		printf("The texture set the options give is no set the generator can paint.\n");
		return 1;
	}

	PerformanceScene scene(options.iTriangles, textures);
	if (!scene.IsValid())
	{
		printf("The triangle count leaves no quad for a blending mode group: %d quads over %d groups "
			"of %d textures.\n", scene.QuadCount(), scene.GroupCount(), textures.Count());
		return 1;
	}
	scene.SetResolution((float) iScreenWidth, (float) iScreenHeight);
	scene.SetWholePixelCorners(options.iWholePixelCorners);
	if (options.iWholePixelCorners != 0) {
		printf("  corners: the projected corners snapped to whole pixels\n");
	}

	int iGeneratePhase = timer.AddPhase(astrGeneratePhase);
	int iDownloadPhase = timer.AddPhase(astrDownloadPhase);
	int iSwapPhase = timer.AddPhase(astrSwapPhase);
	int iFramePhase = timer.AddPhase(astrFramePhase);
	scene.Prepare(timer);

	printf("  scene: %d quads, %d triangles a frame, %d blending mode groups\n",
		scene.QuadCount(), scene.TriangleCount(), scene.GroupCount());
	for (int iGroup = 0; iGroup < scene.GroupCount(); iGroup++)
	{
		const SceneGroup& group = scene.Group(iGroup);
		printf("    %-20s %4d quads, %d pass%s: %s\n", group.strName, group.iQuads, group.iPasses,
			(group.iPasses == 1) ? "" : "es", group.strBlendMode);
	}

	timer.Start(iGeneratePhase);
	textures.GenerateAll();
	timer.Stop(iGeneratePhase);

	timer.Start(iDownloadPhase);
	textures.DownloadAll(GR_TMU0);
	textures.DownloadAll(GR_TMU1);
	timer.Stop(iDownloadPhase);

	printf("  textures: %u patterns painted, %llu bytes of mip chains, laid out over %u bytes of "
		"the unit's texture memory from %u\n",
		(unsigned) textures.Count(), (unsigned long long) textures.TotalBytes(),
		textures.UsedBytes(), (unsigned) grTexMinAddress(GR_TMU0));
	for (int iTexture = 0; iTexture < textures.Count(); iTexture++)
	{
		printf("    %s texture %2d: %3dx%3d %-4s, %s bands at frequency %d, hue %d, contrast "
			"%.2f, noise %.2f, alpha %.2f, %llu bytes at %u\n",
			textures.IsAlpha(iTexture) ? "alpha" : "base ", iTexture,
			textures.SizeOf(iTexture), textures.SizeOf(iTexture),
			(textures.IsAlpha(iTexture) ? "AI88" : "565"),
			textures.Pattern(iTexture).strStyle, textures.Pattern(iTexture).iFrequency,
			textures.Pattern(iTexture).iHue, textures.Pattern(iTexture).fContrast,
			textures.Pattern(iTexture).fNoise, textures.Pattern(iTexture).fAlpha,
			(unsigned long long) textures.ChainBytes(iTexture), textures.Address(iTexture));
	}

	if (!textures.IsDownloaded())
	{
		printf("The texture set does not fit the texture memory of the board: %llu bytes of chains, "
			"%u bytes laid out, %u bytes of texture memory per unit.\n",
			(unsigned long long) textures.TotalBytes(), textures.UsedBytes(),
			(unsigned) grTexMaxAddress(GR_TMU0) + 1u);
		printf("  run with a smaller texture size, fewer textures, or the high texture memory mode.\n");
		return 1;
	}

	fflush(stdout);

	FILE* ptrCsv = NULL;
	if (options.strCsvPath != NULL)
	{
		ptrCsv = fopen(options.strCsvPath, "w");
		if (ptrCsv == NULL)
		{
			printf("The report file '%s' could not be opened for writing.\n", options.strCsvPath);
			return 1;
		}
		fprintf(ptrCsv, "frames,phase,runs,mean_ms,ms_per_frame,total_ms,fastest_ms,slowest_ms\n");
	}

	scene.SetBoardState();

	int iFramesReported = 0;
	int iFramesDrawn = 0;
	double fReportBeginMilliseconds = timer.Elapsed();
	int fEnded = 0;

	for (int iFrame = 0; iFrame < options.iFrames && !fEnded; iFrame++)
	{
		timer.Start(iFramePhase);

		if (options.iRegeneratePeriod > 0 && iFrame > 0 && (iFrame % options.iRegeneratePeriod) == 0)
		{
			timer.Start(iGeneratePhase);
			textures.GenerateAll();
			timer.Stop(iGeneratePhase);
		}
		if (options.iRedownloadPeriod > 0 && iFrame > 0 && (iFrame % options.iRedownloadPeriod) == 0)
		{
			timer.Start(iDownloadPhase);
			textures.DownloadAll(GR_TMU0);
			textures.DownloadAll(GR_TMU1);
			timer.Stop(iDownloadPhase);
		}

		scene.DrawFrame(iFrame, timer);

		timer.Start(iSwapPhase);
		grBufferSwap(1);
		grSstIdle();
		timer.Stop(iSwapPhase);
		timer.Stop(iFramePhase);

		iFramesDrawn++;
		iFramesReported++;

#if _DEBUG
		if (options.iCaptureFrame > 0 && (iFrame + 1) == options.iCaptureFrame)
		{
			FxBool fCaptured = gxCaptureBoard(strCaptureFolder);
			printf("  frame %d: the board's display %s the frame it presented, to '%s' as "
				"d3d11_<number>.png%s\n", iFrame + 1,
				(fCaptured != FXFALSE) ? "wrote" : "answered no capture of",
				strCaptureFolder,
				(fCaptured != FXFALSE) ? "" : " - the display answers the capture in the debug build only");
			fflush(stdout);
		}
#endif

		if (!fEnded && iFramesReported >= options.iReportPeriod)
		{
			PrintReport(timer, options, iFramesReported,
				timer.Elapsed() - fReportBeginMilliseconds, ptrCsv);
			iFramesReported = 0;
			fReportBeginMilliseconds = timer.Elapsed();
		}
	}

	if (iFramesReported > 0)
	{
		PrintReport(timer, options, iFramesReported,
			timer.Elapsed() - fReportBeginMilliseconds, ptrCsv);
	}

	if (ptrCsv != NULL)
	{
		fclose(ptrCsv);
	}

	printf("run: %d of %d frames drawn in %.1f ms, %.2f frames per second%s\n",
		iFramesDrawn, options.iFrames, timer.Elapsed(),
		1000.0 * (double) iFramesDrawn / timer.Elapsed(),
		(fEnded) ? ", ended by a key" : "");
	fflush(stdout);

	grGlideShutdown();
#if _DEBUG
	if (options.strLogPath != NULL)
	{
		gxEnableLogging(FXFALSE, NULL);
	}
#endif
	return 0;
}
