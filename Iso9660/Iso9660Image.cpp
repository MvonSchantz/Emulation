#include "pch.h"
#include "Iso9660Internal.h"

#include <cstring>
#include <vector>
#include <string>

namespace Iso9660Internal
{
    namespace
    {
        struct ModePayloadRow
        {
            const char* pszMode;
            unsigned int SectorSize;
            unsigned int PayloadOffset;
            unsigned int PayloadSize;
        };

        const ModePayloadRow rgModePayloads[] = {
            { "MODE1/2048",    2048,  0, 2048 },
            { "MODE2/2048",    2048,  0, 2048 },
            { "MODE1/2352",    2352, 16, 2048 },
            { "MODE2/2352",    2352, 24, 2048 },
            { "CDROM2/2352",   2352, 24, 2048 },
            { "CDROM_XA/2352", 2352, 24, 2048 }
        };
    }

    bool FindTrackPayload(const std::string& strMode, Iso9660TrackPayload& recPayloadOut)
    {
        for (size_t iRow = 0; iRow < sizeof(rgModePayloads) / sizeof(rgModePayloads[0]); iRow++)
        {
            if (strMode == rgModePayloads[iRow].pszMode)
            {
                recPayloadOut.SectorSize = rgModePayloads[iRow].SectorSize;
                recPayloadOut.PayloadOffset = rgModePayloads[iRow].PayloadOffset;
                recPayloadOut.PayloadSize = rgModePayloads[iRow].PayloadSize;
                return true;
            }
        }
        recPayloadOut.SectorSize = 0;
        recPayloadOut.PayloadOffset = 0;
        recPayloadOut.PayloadSize = 0;
        return false;
    }

    bool CompactDataTrackPayloads(std::vector<unsigned char>& rgImageOut, std::vector<Iso9660Track>& rgTracksOut)
    {
        const size_t cImageBytes = rgImageOut.size();
        unsigned long long ullWrite = 0;

        for (size_t iTrack = 0; iTrack < rgTracksOut.size(); iTrack++)
        {
            Iso9660Track& recTrack = rgTracksOut[iTrack];
            recTrack.PayloadSectorSize = 0;

            Iso9660TrackPayload recPayload{};
            bool bPayloadNamed = FindTrackPayload(recTrack.strMode, recPayload);
            if (bPayloadNamed && recPayload.SectorSize != recTrack.SectorSize)
            {
                return false;
            }

            if (recTrack.ByteOffset + recTrack.ByteSize > cImageBytes)
            {
                return false;
            }

            if (recTrack.IsAudio || !bPayloadNamed)
            {
                if (ullWrite + recTrack.ByteSize > cImageBytes)
                {
                    return false;
                }
                if (recTrack.ByteOffset != ullWrite)
                {
                    memmove(rgImageOut.data() + (size_t)ullWrite,
                            rgImageOut.data() + (size_t)recTrack.ByteOffset, (size_t)recTrack.ByteSize);
                }
                recTrack.ByteOffset = ullWrite;
                ullWrite += recTrack.ByteSize;
                continue;
            }

            const unsigned long long ullRegionStart = ullWrite;
            unsigned long long ullRead = recTrack.ByteOffset;
            if (ullRead + recTrack.SpanSectors * recPayload.SectorSize > cImageBytes)
            {
                return false;
            }
            for (unsigned long long iSector = 0; iSector < recTrack.SpanSectors; iSector++)
            {
                memmove(rgImageOut.data() + (size_t)ullWrite,
                        rgImageOut.data() + (size_t)(ullRead + recPayload.PayloadOffset),
                        (size_t)recPayload.PayloadSize);
                ullWrite += recPayload.PayloadSize;
                ullRead += recPayload.SectorSize;
            }

            recTrack.ByteOffset = ullRegionStart;
            recTrack.ByteSize = ullWrite - ullRegionStart;
            recTrack.PayloadSectorSize = recPayload.PayloadSize;
        }

        if (ullWrite > cImageBytes)
        {
            return false;
        }
        rgImageOut.resize((size_t)ullWrite);
        rgImageOut.shrink_to_fit();
        return true;
    }

    bool FindVolumeDataTrack(const Iso9660Image& recImage, const Iso9660Volume& recVolume,
                             Iso9660Track& recTrackOut)
    {
        for (size_t iTrack = 0; iTrack < recImage.rgTracks.size(); iTrack++)
        {
            const Iso9660Track& recTrack = recImage.rgTracks[iTrack];
            if (!recTrack.IsAudio && recTrack.ByteOffset == recVolume.DataArea.BlockOffset)
            {
                recTrackOut = recTrack;
                return true;
            }
        }
        return false;
    }

    unsigned int GetVolumeTrackNumber(const Iso9660Image& recImage, const Iso9660Volume& recVolume)
    {
        Iso9660Track recTrack{};
        if (!FindVolumeDataTrack(recImage, recVolume, recTrack))
        {
            return 0;
        }
        return recTrack.TrackNumber;
    }
}
