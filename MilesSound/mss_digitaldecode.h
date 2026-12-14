#pragma once

#include "mss.h"

#include <stdint.h>

struct MilesSoundSampleLayout
{
    uint32_t Channels;
    uint32_t BitsPerSample;
    int bSigned;
    int bByteSwapped;
    int bInterleaved;
    uint32_t GranularityBytes;
    uint32_t CanonicalBitsPerSample;
    int bWidened;
    int bSupported;
};

int MilesSoundReadLayout(S32 lFormat, U32 ulFlags, struct MilesSoundSampleLayout* ptLayout);

uint32_t MilesSoundSourceFrameBytes(const struct MilesSoundSampleLayout* ptLayout);
uint32_t MilesSoundCanonicalFrameBytes(const struct MilesSoundSampleLayout* ptLayout);

uint32_t MilesSoundCanonicalize(const struct MilesSoundSampleLayout* ptLayout, void const* pvSource,
                                uint32_t cbSource, int16_t* rgDestination, uint32_t cbDestination);

uint32_t MilesSoundRateFloorRepeats(S32 lPlaybackRate, uint32_t* pulSubmitRate);

uint32_t MilesSoundRepeatSampleFrames(int16_t const* rgSource, uint32_t cSourceSampleFrames, uint32_t cChannels,
                                      uint32_t cRepeats, int16_t* rgDestination, uint32_t cbDestination);

void MilesSoundLoopRegion(const struct MilesSoundSampleLayout* ptLayout, uint32_t cSourceSampleFrames,
                          S32 lLoopStartBytes, S32 lLoopEndBytes, uint32_t* pulBeginSamples,
                          uint32_t* pulLengthSamples);

uint32_t MilesSoundLoopCount(S32 lLoopCount);

float MilesSoundCanonicalVolume(S32 lVolume);
float MilesSoundCanonicalPan(S32 lPan);

float MilesSoundVolumeGain(float fCanonicalVolume);
void MilesSoundPanGains(float fCanonicalPan, float rgGains[2]);
