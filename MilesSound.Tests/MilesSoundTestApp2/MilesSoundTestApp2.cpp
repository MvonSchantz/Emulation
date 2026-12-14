
#include <cstdio>
#include <conio.h>
#include <string>

#include <windows.h>

#include "mss.h"
#include "mss_extension.h"
#include "Iso9660Emulation.h"

namespace
{
    constexpr S32 SampleHandleCount = 8;
    constexpr S32 RedbookVolume = 127;
    constexpr S32 CenterPan = 64;

    std::wstring WidenAnsiPath(const char* pszPath)
    {
        int cchWide = MultiByteToWideChar(CP_ACP, 0, pszPath, -1, nullptr, 0);
        if (cchWide <= 0)
        {
            return std::wstring();
        }

        std::wstring strWide((size_t)cchWide, L'\0');
        MultiByteToWideChar(CP_ACP, 0, pszPath, -1, strWide.data(), cchWide);
        strWide.resize(strWide.size() > 0 ? strWide.size() - 1 : 0);
        return strWide;
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        printf("usage: MilesSoundTestApp2 <path to .cue>\n");
        return 1;
    }

    AIL_startup_stack();
    AIL_set_driver_directory("SOUND");
    AIL_set_preference(DIG_MIXER_CHANNELS, SampleHandleCount);

    HDIGDRIVER pDigDriver = NULL;
    if (AIL_install_DIG_INI(&pDigDriver) < 0 || pDigDriver == NULL)
    {
        printf("No digital driver: cannot play. AIL_last_error() = \"%s\"\n", AIL_last_error());
        AIL_shutdown();
        return 1;
    }

    Iso9660_Initialize();
    unsigned int dwDiscHandle = Iso9660_RegisterImage(WidenAnsiPath(argv[1]).c_str(), nullptr);

    AIL_EXT_redbook_set_emulation(EXT_REDBOOK_IMAGE);

    if (AIL_EXT_redbook_register_track_image(dwDiscHandle) == 0)
    {
        printf("Failed to register the image \"%s\".\n", argv[1]);
        Iso9660_Shutdown();
        AIL_shutdown();
        return 1;
    }

    HREDBOOK pRedbook = AIL_redbook_open_drive('C');
    if (pRedbook == NULL)
    {
        printf("Failed to open the redbook drive.\n");
        AIL_EXT_redbook_close_emulation();
        Iso9660_Shutdown();
        AIL_shutdown();
        return 1;
    }

    AIL_redbook_set_volume(pRedbook, RedbookVolume);

    U32 cTracks = AIL_redbook_tracks(pRedbook);
    if (cTracks == REDBOOK_ERROR)
    {
        printf("The image has no audio tracks.\n");
        AIL_redbook_close(pRedbook);
        AIL_EXT_redbook_close_emulation();
        Iso9660_Shutdown();
        AIL_shutdown();
        return 1;
    }

    U32 cPlayableTracks = (cTracks > 9) ? 9 : cTracks;
    printf("%u audio tracks. Press 1-%u to play a track, Q to quit.\n", cTracks, cPlayableTracks);

    for (;;)
    {
        int key = _getch();

        if (key == 'q' || key == 'Q')
        {
            break;
        }

        if (key >= '1' && key <= '9')
        {
            U32 track = (U32)(key - '0');

            if (track > cTracks)
            {
                printf("No track %u on this disc.\n", track);
                continue;
            }

            U32 startMs = 0;
            U32 endMs = 0;
            AIL_redbook_track_info(pRedbook, track, &startMs, &endMs);
            AIL_redbook_play(pRedbook, startMs, endMs);

            printf("Playing track %u (%u ms to %u ms)\n", track, startMs, endMs);
        }
    }

    AIL_redbook_stop(pRedbook);
    AIL_redbook_close(pRedbook);
    AIL_EXT_redbook_close_emulation();
    Iso9660_Shutdown();
    AIL_shutdown();

    return 0;
}
