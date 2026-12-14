
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "SmackEmulation.h"
#include "FramePngExport.h"

namespace
{
    struct PresentationFormat
    {
        const char* Name;
        u32 BufferFlags;
        u32 BytesPerPixel;
        u32 RedMask;
        u32 GreenMask;
        u32 BlueMask;
    };

    const PresentationFormat cFormats[] = {
        { "8", 0u,             1u, 0u,      0u,      0u },
        { "565", SMACKBUFFER565, 2u, 0xF800u, 0x07E0u, 0x001Fu },
        { "555", SMACKBUFFER555, 2u, 0x03E0u, 0x7C00u, 0x001Fu },
    };

    struct RunOptions
    {
        std::string MoviePath;
        const PresentationFormat* Format = &cFormats[1];
        u32 Scale = 1u;
        u32 Frames = 0u;
        bool Loop = false;
        bool Headless = false;
        std::string OutputPath;
        std::vector<u32> GotoFrames;
        std::vector<u32> HashFrames;
        bool Sound = false;
        u32 Pitch = 0u;
    };

    void PrintUsage(const char* pProgramName)
    {
        printf("Plays a Smacker movie through the Smacker emulation layer.\n");
        printf("  %s <file.smk> [--format 565|555|8] [--scale N] [--frames N] [--loop] [--headless] [--output <file.png>] [--goto N[,N,...]] [--hash N[,N,...]] [--sound] [--help]\n",
            pProgramName);
        printf("  --format 565|555|8   destination pixel format, 565 by default\n");
        printf("  --scale N            present the movie N times its size, 1 by default\n");
        printf("  --frames N           frames to play and stop, the whole movie by default\n");
        printf("  --loop               play past the movie's last frame, until the window closes\n");
        printf("  --headless           no window: decode the frames, write the last frame out as a PNG\n");
        printf("  --output <file.png>  the PNG a headless run writes, <movie>_<format>.png by default\n");
        printf("  --goto N[,N,...]     skip to each frame in the list, timed, one per frame played; frames numbered from 1\n");
        printf("  --hash N[,N,...]     checksum the destination surface at each frame in the list, numbered from 1\n");
        printf("  --sound              play the movie's sound through Miles Sound's digital driver\n");
        printf("  --help               this help\n");
    }

    bool ParseSize(const char* pArgument, u32* pSize)
    {
        if (pArgument == nullptr || *pArgument == '\0')
        {
            return false;
        }
        u32 Value = 0u;
        for (const char* pCharacter = pArgument; *pCharacter != '\0'; pCharacter++)
        {
            if (*pCharacter < '0' || *pCharacter > '9')
            {
                return false;
            }
            Value = Value * 10u + (u32)(*pCharacter - '0');
        }
        *pSize = Value;
        return true;
    }

    bool ParseSizeList(const char* pArgument, std::vector<u32>* pSizes)
    {
        if (pArgument == nullptr || *pArgument == '\0')
        {
            return false;
        }
        std::vector<u32> Sizes;
        const char* pEntry = pArgument;
        while (true)
        {
            const char* pComma = strchr(pEntry, ',');
            std::string Entry(pEntry, pComma == nullptr ? pArgument + strlen(pArgument) : pComma);
            u32 Size = 0u;
            if (!ParseSize(Entry.c_str(), &Size) || Size == 0u)
            {
                return false;
            }
            for (u32 Known : Sizes)
            {
                if (Known == Size)
                {
                    return false;
                }
            }
            Sizes.push_back(Size);
            if (pComma == nullptr)
            {
                break;
            }
            pEntry = pComma + 1;
        }
        *pSizes = Sizes;
        return true;
    }

    bool ParseCommandLine(int argc, char** argv, RunOptions* pOptions, const char** pReason)
    {
        if (argc < 2)
        {
            *pReason = "no movie path on the command line";
            return false;
        }
        if (strcmp(argv[1], "--help") == 0)
        {
            *pReason = "help asked for";
            return false;
        }

        pOptions->MoviePath = argv[1];
        for (int Argument = 2; Argument < argc; Argument++)
        {
            const char* pOption = argv[Argument];
            if (strcmp(pOption, "--loop") == 0)
            {
                pOptions->Loop = true;
                continue;
            }
            if (strcmp(pOption, "--headless") == 0)
            {
                pOptions->Headless = true;
                continue;
            }
            if (strcmp(pOption, "--sound") == 0)
            {
                pOptions->Sound = true;
                continue;
            }
            if (strcmp(pOption, "--help") == 0)
            {
                *pReason = "help asked for";
                return false;
            }

            if (Argument + 1 >= argc)
            {
                *pReason = pOption;
                return false;
            }
            const char* pValue = argv[Argument + 1];
            Argument++;

            if (strcmp(pOption, "--format") == 0)
            {
                bool Known = false;
                for (const PresentationFormat& Format : cFormats)
                {
                    if (strcmp(pValue, Format.Name) == 0)
                    {
                        pOptions->Format = &Format;
                        Known = true;
                    }
                }
                if (!Known)
                {
                    *pReason = "--format takes 565, 555 or 8";
                    return false;
                }
                continue;
            }
            if (strcmp(pOption, "--scale") == 0)
            {
                u32 Scale = 0u;
                if (!ParseSize(pValue, &Scale) || Scale == 0u)
                {
                    *pReason = "--scale takes a size of 1 or more";
                    return false;
                }
                pOptions->Scale = Scale;
                continue;
            }
            if (strcmp(pOption, "--frames") == 0)
            {
                u32 Frames = 0u;
                if (!ParseSize(pValue, &Frames) || Frames == 0u)
                {
                    *pReason = "--frames takes a size of 1 or more";
                    return false;
                }
                pOptions->Frames = Frames;
                continue;
            }
            if (strcmp(pOption, "--output") == 0)
            {
                if (*pValue == '\0')
                {
                    *pReason = "--output takes a file name";
                    return false;
                }
                pOptions->OutputPath = pValue;
                continue;
            }
            if (strcmp(pOption, "--goto") == 0)
            {
                if (!ParseSizeList(pValue, &pOptions->GotoFrames))
                {
                    *pReason = "--goto takes frames numbered from 1, separated by commas";
                    return false;
                }
                continue;
            }
            if (strcmp(pOption, "--hash") == 0)
            {
                if (!ParseSizeList(pValue, &pOptions->HashFrames))
                {
                    *pReason = "--hash takes frames numbered from 1, separated by commas";
                    return false;
                }
                continue;
            }

            *pReason = pOption;
            return false;
        }

        if (pOptions->MoviePath.empty())
        {
            *pReason = "no movie path on the command line";
            return false;
        }
        return true;
    }

    bool ReportMovieInformation(const RunOptions* pOptions)
    {
        SmackInfo Info = {};
        if (SmackGetInfo(const_cast<char*>(pOptions->MoviePath.c_str()), &Info) == 0u)
        {
            printf("SmackGetInfo: the file is not a Smacker movie: %s\n", pOptions->MoviePath.c_str());
            return false;
        }

        printf("SmackGetInfo: Smacker %u, %u x %u, %u frames, %u.%02u frames a second, %u.%02u ms a frame\n",
            Info.version, Info.width, Info.height, Info.frames,
            Info.framesPerSec, Info.framesPerSecFrac,
            Info.millisecPerFrame / 100u, Info.millisecPerFrame % 100u);
        printf("            %u bytes average a frame, %u the largest, %u bytes the file, ring frame %u\n",
            Info.averageFrameSize, Info.largestFrameSize, Info.fileSize, Info.ringFrame);
        printf("            %u bytes a second of the movie, tracks at %u Hz, %u bits, stereo %u\n",
            Info.minimumSpeed, Info.trackFreq, Info.trackBits, Info.trackStereo);

        for (u32 dwFrame : pOptions->GotoFrames)
        {
            if (dwFrame > Info.frames)
            {
                printf("bad parameter: --goto asks for frame %u, the movie has %u.\n", dwFrame, Info.frames);
                return false;
            }
        }
        for (u32 dwFrame : pOptions->HashFrames)
        {
            if (dwFrame > Info.frames)
            {
                printf("bad parameter: --hash asks for frame %u, the movie has %u.\n", dwFrame, Info.frames);
                return false;
            }
        }
        return true;
    }

}

struct SixteenBitBitmapDescription
{
    BITMAPINFOHEADER Header;
    DWORD Masks[3];
};

struct IndexedBitmapDescription
{
    BITMAPINFOHEADER Header;
    RGBQUAD Colors[256];
};

class MoviePlayer
{
public:
    bool Open(const RunOptions& rOptions, bool bWindowed);

    void Close();

    bool PlayWindowed();

    bool PlayHeadless();

    void ApplyPalette();

    void PresentFrame();

    void RunScheduledSkip();

    void ReportScheduledSurfaceChecksums();

private:
    bool CreateDestinationSurface();
    bool CreateWindowSurface();
    void PumpMessages();

    bool InstallSoundDriver();

    unsigned long long SurfaceChecksum();

    static LRESULT CALLBACK WindowProcedure(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam);

    RunOptions m_Options;
    Smack* m_pMovie = nullptr;
    HDIGDRIVER m_hDigDriver = nullptr;
    int m_bSoundInstalled = 0;

    std::vector<u8> m_SurfaceBits;
    IndexedBitmapDescription m_indexedDescription = {};
    SixteenBitBitmapDescription m_wideDescription = {};
    BITMAPINFO* m_pBitmapInfo = nullptr;

    HWND m_Window = nullptr;
    HDC m_WindowDC = nullptr;
    bool m_Running = false;
    size_t m_dwNextSkip = 0u;
};

bool MoviePlayer::Open(const RunOptions& rOptions, bool bWindowed)
{
    m_Options = rOptions;

    u32 OpenFlags = SMACKALLFRAMES | SMACKVIDEO | SMACKSCALEDOUBLING;
    if (m_Options.Sound)
    {
        if (!InstallSoundDriver())
        {
            return false;
        }
        OpenFlags |= SMACKTRACKS | SMACKNEEDVOLUME;
    }
    m_pMovie = SmackOpen(const_cast<char*>(m_Options.MoviePath.c_str()), OpenFlags, 0u);
    if (m_pMovie == nullptr)
    {
        printf("SmackOpen: the layer could not open the movie: %s\n", m_Options.MoviePath.c_str());
        return false;
    }
    if (m_pMovie->NoVideo != 0u)
    {
        printf("the movie carries no video, so there is nothing to present.\n");
        return false;
    }

    printf("SmackOpen: %u x %u, %u frames, %u.%02u ms a frame, %u bytes the largest frame\n",
        m_pMovie->Width, m_pMovie->Height, m_pMovie->Frames,
        m_pMovie->MillisecPerFrame / 100u, m_pMovie->MillisecPerFrame % 100u,
        m_pMovie->LargestFrameSize);
    printf("           the frames decompress into %u-bit %s, %u times the movie's size on screen.\n",
        m_Options.Format->BytesPerPixel * 8u, m_Options.Format->Name, m_Options.Scale);
    if (m_Options.Sound)
    {
        printf("           the sound plays on Miles Sound's digital driver, in the tracks:");
        const u32 cTrackFlags[7] = { SMACKTRACK1, SMACKTRACK2, SMACKTRACK3, SMACKTRACK4,
                                     SMACKTRACK5, SMACKTRACK6, SMACKTRACK7 };
        for (u32 dwTrack = 0u; dwTrack < 7u; dwTrack++)
        {
            if (SmackSoundInTrack(m_pMovie, cTrackFlags[dwTrack]) != 0u)
            {
                printf(" %u", dwTrack + 1u);
            }
        }
        printf(".\n");
    }

    if (!CreateDestinationSurface())
    {
        return false;
    }
    SmackToBuffer(m_pMovie, 0u, 0u, m_Options.Pitch, m_pMovie->Height, m_SurfaceBits.data(),
        m_Options.Format->BufferFlags);
    if (m_pMovie->DestinationRecord == nullptr)
    {
        printf("SmackToBuffer: the layer took no destination.\n");
        return false;
    }

    if (bWindowed && !CreateWindowSurface())
    {
        return false;
    }
    return true;
}

bool MoviePlayer::InstallSoundDriver()
{
    if (AIL_startup() == 0)
    {
        printf("AIL_startup: Miles Sound did not start up.\n");
        return false;
    }
    if (AIL_install_DIG_INI(&m_hDigDriver) != AIL_INIT_SUCCESS || m_hDigDriver == nullptr)
    {
        printf("AIL_install_DIG_INI: Miles Sound found no digital driver to install.\n");
        AIL_shutdown();
        return false;
    }
    m_bSoundInstalled = 1;
    if (SmackSoundUseMSS(m_hDigDriver) == 0u)
    {
        printf("SmackSoundUseMSS: the sound path did not take Miles Sound's driver.\n");
        AIL_shutdown();
        m_bSoundInstalled = 0;
        m_hDigDriver = nullptr;
        return false;
    }
    return true;
}

void MoviePlayer::Close()
{
    if (m_pMovie != nullptr)
    {
        SmackClose(m_pMovie);
        m_pMovie = nullptr;
    }
    if (m_bSoundInstalled != 0)
    {
        AIL_shutdown();
        m_bSoundInstalled = 0;
        m_hDigDriver = nullptr;
    }
    if (m_WindowDC != nullptr)
    {
        ReleaseDC(m_Window, m_WindowDC);
        m_WindowDC = nullptr;
    }
    if (m_Window != nullptr)
    {
        DestroyWindow(m_Window);
        m_Window = nullptr;
    }
    m_SurfaceBits.clear();
    m_SurfaceBits.shrink_to_fit();
}

bool MoviePlayer::CreateDestinationSurface()
{
    const u32 Width = m_pMovie->Width;
    const u32 Height = m_pMovie->Height;
    const u32 BytesPerPixel = m_Options.Format->BytesPerPixel;
    const u32 Pitch = ((Width * BytesPerPixel + 3u) / 4u) * 4u;

    m_Options.Pitch = Pitch;
    m_SurfaceBits.assign((size_t)Pitch * Height, 0u);

    if (BytesPerPixel == 1u)
    {
        m_indexedDescription = {};
        m_indexedDescription.Header.biSize = sizeof(BITMAPINFOHEADER);
        m_indexedDescription.Header.biWidth = (LONG)Width;
        m_indexedDescription.Header.biHeight = -(LONG)Height;
        m_indexedDescription.Header.biPlanes = 1;
        m_indexedDescription.Header.biBitCount = 8;
        m_indexedDescription.Header.biCompression = BI_RGB;
        m_indexedDescription.Header.biSizeImage = (DWORD)(Pitch * Height);
        m_indexedDescription.Header.biClrUsed = 256;
        m_indexedDescription.Header.biClrImportant = 256;
        m_pBitmapInfo = reinterpret_cast<BITMAPINFO*>(&m_indexedDescription);
        return true;
    }

    m_wideDescription = {};
    m_wideDescription.Header.biSize = sizeof(BITMAPINFOHEADER);
    m_wideDescription.Header.biWidth = (LONG)Width;
    m_wideDescription.Header.biHeight = -(LONG)Height;
    m_wideDescription.Header.biPlanes = 1;
    m_wideDescription.Header.biBitCount = 16;
    m_wideDescription.Header.biCompression = BI_BITFIELDS;
    m_wideDescription.Header.biSizeImage = (DWORD)(Pitch * Height);
    m_wideDescription.Masks[0] = m_Options.Format->RedMask;
    m_wideDescription.Masks[1] = m_Options.Format->GreenMask;
    m_wideDescription.Masks[2] = m_Options.Format->BlueMask;
    m_pBitmapInfo = reinterpret_cast<BITMAPINFO*>(&m_wideDescription);
    return true;
}

bool MoviePlayer::CreateWindowSurface()
{
    const u32 Width = m_pMovie->Width;
    const u32 Height = m_pMovie->Height;

    WNDCLASSA WindowClass = {};
    WindowClass.lpfnWndProc = MoviePlayer::WindowProcedure;
    WindowClass.hInstance = GetModuleHandleA(nullptr);
    WindowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    WindowClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    WindowClass.lpszClassName = "SmackerTestApp1Window";
    if (RegisterClassA(&WindowClass) == 0)
    {
        printf("the window class could not be registered.\n");
        return false;
    }

    const RECT Desired = { 0, 0, (LONG)(Width * m_Options.Scale), (LONG)(Height * m_Options.Scale) };
    RECT WindowSize = Desired;
    AdjustWindowRect(&WindowSize, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);

    m_Window = CreateWindowExA(0, WindowClass.lpszClassName, "SmackerTestApp1 - Smacker emulation layer",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, WindowSize.right - WindowSize.left, WindowSize.bottom - WindowSize.top,
        nullptr, nullptr, WindowClass.hInstance, this);
    if (m_Window == nullptr)
    {
        printf("the window could not be created.\n");
        return false;
    }

    m_WindowDC = GetDC(m_Window);

    ApplyPalette();

    ShowWindow(m_Window, SW_SHOWNORMAL);
    UpdateWindow(m_Window);
    return true;
}

void MoviePlayer::ApplyPalette()
{
    if (m_Options.Format->BytesPerPixel != 1u)
    {
        return;
    }
    for (u32 Color = 0u; Color < 256u; Color++)
    {
        m_indexedDescription.Colors[Color].rgbRed = m_pMovie->Palette[Color * 3u];
        m_indexedDescription.Colors[Color].rgbGreen = m_pMovie->Palette[Color * 3u + 1u];
        m_indexedDescription.Colors[Color].rgbBlue = m_pMovie->Palette[Color * 3u + 2u];
        m_indexedDescription.Colors[Color].rgbReserved = 0;
    }
}

void MoviePlayer::PresentFrame()
{
    if (m_WindowDC == nullptr)
    {
        return;
    }
    const u32 Width = m_pMovie->Width;
    const u32 Height = m_pMovie->Height;
    SetStretchBltMode(m_WindowDC, COLORONCOLOR);
    StretchDIBits(m_WindowDC, 0, 0, (int)(Width * m_Options.Scale), (int)(Height * m_Options.Scale),
        0, 0, (int)Width, (int)Height, m_SurfaceBits.data(), m_pBitmapInfo, DIB_RGB_COLORS, SRCCOPY);
}

unsigned long long MoviePlayer::SurfaceChecksum()
{
    unsigned long long Hash = 0xCBF29CE484222325ull;
    for (u8 Byte : m_SurfaceBits)
    {
        Hash = (Hash ^ (unsigned long long)Byte) * 0x100000001B3ull;
    }
    return Hash;
}

void MoviePlayer::RunScheduledSkip()
{
    if (m_dwNextSkip >= m_Options.GotoFrames.size())
    {
        return;
    }
    const u32 dwTargetFrame = m_Options.GotoFrames[m_dwNextSkip];
    const u32 dwFrameBefore = m_pMovie->FrameIndex;

    LARGE_INTEGER ClockFrequency;
    LARGE_INTEGER SkipStart;
    LARGE_INTEGER SkipEnd;
    QueryPerformanceFrequency(&ClockFrequency);
    QueryPerformanceCounter(&SkipStart);

    SmackSoundOnOff(m_pMovie, 0u);
    SmackGoto(m_pMovie, dwTargetFrame);
    SmackSoundOnOff(m_pMovie, 1u);

    QueryPerformanceCounter(&SkipEnd);
    const double Milliseconds = (double)(SkipEnd.QuadPart - SkipStart.QuadPart) * 1000.0 /
        (double)ClockFrequency.QuadPart;

    printf("skip from frame %u to frame %u in %.2f ms\n", dwFrameBefore + 1u,
        m_pMovie->FrameIndex + 1u, Milliseconds);
    m_dwNextSkip++;
}

void MoviePlayer::ReportScheduledSurfaceChecksums()
{
    const u32 dwFrame = m_pMovie->FrameIndex + 1u;
    for (u32 dwHashFrame : m_Options.HashFrames)
    {
        if (dwHashFrame == dwFrame)
        {
            printf("frame %u surface %016llx\n", dwFrame, SurfaceChecksum());
        }
    }
}

void MoviePlayer::PumpMessages()
{
    MSG Message;
    while (PeekMessageA(&Message, nullptr, 0, 0, PM_REMOVE) != 0)
    {
        TranslateMessage(&Message);
        DispatchMessageA(&Message);
    }
}

LRESULT CALLBACK MoviePlayer::WindowProcedure(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
{
    MoviePlayer* pPlayer = nullptr;
    if (Message == WM_NCCREATE)
    {
        const CREATESTRUCTA* pCreate = reinterpret_cast<const CREATESTRUCTA*>(LParam);
        SetWindowLongPtrA(Window, GWLP_USERDATA, (LONG_PTR)pCreate->lpCreateParams);
        return DefWindowProcA(Window, Message, WParam, LParam);
    }
    pPlayer = reinterpret_cast<MoviePlayer*>(GetWindowLongPtrA(Window, GWLP_USERDATA));

    switch (Message)
    {
    case WM_CLOSE:
        if (pPlayer != nullptr)
        {
            pPlayer->m_Running = false;
        }
        DestroyWindow(Window);
        return 0;
    case WM_DESTROY:
        if (pPlayer != nullptr)
        {
            pPlayer->m_Running = false;
        }
        PostQuitMessage(0);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_KEYDOWN:
        if (WParam == VK_ESCAPE && pPlayer != nullptr)
        {
            pPlayer->m_Running = false;
        }
        return 0;
    default:
        return DefWindowProcA(Window, Message, WParam, LParam);
    }
}

bool MoviePlayer::PlayWindowed()
{
    const u32 FrameLimit = m_Options.Frames != 0u ? m_Options.Frames : m_pMovie->Frames;
    LARGE_INTEGER Clock;
    LARGE_INTEGER ClockFrequency;
    QueryPerformanceFrequency(&ClockFrequency);
    const double TicksPerMillisecond = (double)ClockFrequency.QuadPart / 1000.0;

    m_Running = true;
    u32 dwFramesShown = 0u;
    while (m_Running && dwFramesShown < FrameLimit)
    {
        PumpMessages();
        if (!m_Running)
        {
            break;
        }

        RunScheduledSkip();

        QueryPerformanceCounter(&Clock);
        const LARGE_INTEGER DecodeStart = Clock;
        const u32 Skipped = SmackDoFrame(m_pMovie);
        QueryPerformanceCounter(&Clock);
        const double DecodeTime = (double)(Clock.QuadPart - DecodeStart.QuadPart) / TicksPerMillisecond;

        if (m_pMovie->PalettePresent != 0u)
        {
            ApplyPalette();
        }
        QueryPerformanceCounter(&Clock);
        const LARGE_INTEGER PresentStart = Clock;
        PresentFrame();
        QueryPerformanceCounter(&Clock);
        const double PresentTime = (double)(Clock.QuadPart - PresentStart.QuadPart) / TicksPerMillisecond;

        SmackSoundCheck();

        ReportScheduledSurfaceChecksums();
        dwFramesShown++;
        printf("frame %3u  decode %7.2f ms  present %7.2f ms  %s\n",
            m_pMovie->FrameIndex, DecodeTime, PresentTime, Skipped != 0u ? "skipped" : "");

        while (m_Running && SmackWait(m_pMovie) != 0u)
        {
            PumpMessages();
        }
        if (!m_Running)
        {
            break;
        }

        const u32 dwFrameBefore = m_pMovie->FrameIndex;
        SmackNextFrame(m_pMovie);
        if (!m_Options.Loop && m_pMovie->FrameIndex <= dwFrameBefore)
        {
            break;
        }
    }

    SmackSum Summary = {};
    SmackSummary(m_pMovie, &Summary);
    printf("SmackSummary: %u frames played, %u skipped, %u ms decompressing, %u ms in waits,\n",
        Summary.FramesPlayed, Summary.FramesSkipped, Summary.TimeToDecompress,
        Summary.TimeToReadInWaits);
    printf("            slowest frame %u at %u ms, second slowest frame %u at %u ms,\n",
        Summary.SlowestFrameNumber, Summary.SlowestFrameTime,
        Summary.SecondSlowestFrameNumber, Summary.SecondSlowestFrameTime);
    printf("            %u bytes average a frame, %u bytes the most memory the movie took.\n",
        Summary.AverageFrameSize, Summary.HighestMemoryUsed);

    return dwFramesShown > 0u;
}

bool MoviePlayer::PlayHeadless()
{
    const u32 FrameLimit = m_Options.Frames != 0u ? m_Options.Frames : m_pMovie->Frames;

    for (u32 dwFrame = 0; dwFrame < FrameLimit; dwFrame++)
    {
        RunScheduledSkip();
        if (SmackDoFrame(m_pMovie) != 0u)
        {
            printf("frame %u skipped\n", m_pMovie->FrameIndex);
        }
        ReportScheduledSurfaceChecksums();
        SmackNextFrame(m_pMovie);
    }

    std::string DefaultPath = m_Options.MoviePath;
    const size_t Dot = DefaultPath.find_last_of('.');
    const size_t Separator = DefaultPath.find_last_of("\\/");
    if (Dot != std::string::npos && (Separator == std::string::npos || Dot > Separator))
    {
        DefaultPath.erase(Dot);
    }
    DefaultPath += "_";
    DefaultPath += m_Options.Format->Name;
    DefaultPath += ".png";

    const char* pPath = m_Options.OutputPath.empty() ? DefaultPath.c_str() : m_Options.OutputPath.c_str();
    const int Exported = FramePngExportWrite(pPath, m_SurfaceBits.data(), m_Options.Pitch,
        m_pMovie->Width, m_pMovie->Height, m_Options.Format->BytesPerPixel,
        m_Options.Format->RedMask, m_Options.Format->GreenMask, m_Options.Format->BlueMask,
        m_pMovie->Palette);
    if (Exported == 0)
    {
        printf("the frame export could not write the PNG: %s\n", pPath);
        return false;
    }

    printf("wrote the last decoded frame (%u x %u, %s) to %s\n",
        m_pMovie->Width, m_pMovie->Height, m_Options.Format->Name, pPath);

    SmackSum Summary = {};
    SmackSummary(m_pMovie, &Summary);
    printf("SmackSummary: %u frames played, %u skipped, %u bytes average a frame, %u bytes the most memory.\n",
        Summary.FramesPlayed, Summary.FramesSkipped, Summary.AverageFrameSize, Summary.HighestMemoryUsed);
    printf("SmackSoundInTrack: the frame the movie ended on carries sound data in the seven tracks: %s\n",
        SmackSoundInTrack(m_pMovie, SMACKTRACKS) != 0u ? "yes" : "no");

    return true;
}

int main(int argc, char** argv)
{
    RunOptions Options;
    const char* pReason = nullptr;
    if (!ParseCommandLine(argc, argv, &Options, &pReason))
    {
        if (strcmp(pReason, "help asked for") != 0)
        {
            printf("bad parameter: %s\n", pReason);
        }
        PrintUsage(argc > 0 ? argv[0] : "SmackerTestApp1");
        return strcmp(pReason, "help asked for") == 0 ? 0 : 1;
    }

    const u32 MmxState = SmackUseMMX(1u);
    printf("SmackUseMMX: the layer reports MMX %s.\n", MmxState != 0u ? "available" : "not available");

    if (!ReportMovieInformation(&Options))
    {
        return 1;
    }

    MoviePlayer Player;
    if (!Player.Open(Options, !Options.Headless))
    {
        return 1;
    }

    const bool Played = Options.Headless ? Player.PlayHeadless() : Player.PlayWindowed();
    Player.Close();
    if (!Played)
    {
        printf("the run played nothing.\n");
        return 1;
    }
    return 0;
}
