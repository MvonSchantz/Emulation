#ifndef MSS_DIGITAL_H
#define MSS_DIGITAL_H

#include "mss.h"
#include "mss_digitaldecode.h"

#include <stdint.h>
#include <vector>

struct XAudio2Stream;
struct XAudio2StreamDesc;

struct _DIG_DRIVER
{
    struct _DIG_DRIVER* next;

    S32 n_samples;
    struct _SAMPLE* samples;

    S32 bResampleFilter;
};

struct _MDI_DRIVER
{
    struct _MDI_DRIVER* next;
};

struct _SAMPLE
{
    char tag[4];
    struct _DIG_DRIVER* driver;

    U32 status;

    void const* start[2];
    U32 len[2];
    U32 pos[2];
    U32 done[2];

    S32 current_buffer;
    S32 last_buffer;
    S32 starved;

    S32 loop_count;
    S32 loop_start;
    S32 loop_end;

    S32 format;
    U32 flags;

    S32 playback_rate;

    float save_volume;
    float save_pan;
    float left_volume;
    float right_volume;

    AILSAMPLECB SOB;
    AILSAMPLECB EOB;
    AILSAMPLECB EOS;

    intptr_t user_data[8];
    S32 system_data[8];

    ADPCMDATA adpcm;


    XAudio2Stream* pVoice;
    std::vector<int16_t> vCanonicalData;
    uint32_t ulCanonicalFrameBytes;
    uint32_t ulCanonicalBlockBytes;
    uint32_t ulSubmitRate;
    uint32_t ulRateRepeats;
    float fPitchRatio;
    uint32_t ulResumeBeginSamples;
    uint32_t ulResumeLoopCount;
    int bCanonicalValid;
};

class MilesSoundDigital
{
public:
    static MilesSoundDigital& Default();

    S32 InstallDigitalDriver(struct _DIG_DRIVER** ppDriver);

    S32 InstallMidiDriver(struct _MDI_DRIVER** ppDriver);

    void Shutdown();

    struct _SAMPLE* AllocateSampleHandle(struct _DIG_DRIVER* pDriver);

    struct _SAMPLE* ValidateSample(HSAMPLE S) const;

    int IsDigitalDriverInstalled() const;

    struct _DIG_DRIVER* GetDigitalDriver() const;

public:
    MilesSoundDigital();
    ~MilesSoundDigital();

private:
    MilesSoundDigital(const MilesSoundDigital&) = delete;
    MilesSoundDigital& operator=(const MilesSoundDigital&) = delete;

    struct _DIG_DRIVER* pDriver;
    struct _MDI_DRIVER* pMidiDriver;
    int bDeviceReferenced;
};

namespace MilesSoundVoice
{
    int FillVoice(const struct _SAMPLE* pSample, struct XAudio2StreamDesc* ptVoiceDesc,
                  std::vector<float>& rgMatrix);

    int Play(struct _SAMPLE* pSample, uint32_t cBeginSamples, uint32_t cLoopCount);

    void Stop(struct _SAMPLE* pSample);

    void Return(struct _SAMPLE* pSample);

    int IsDone(const struct _SAMPLE* pSample);

    uint32_t ResumeBeginSamples(const struct _SAMPLE* pSample);

    uint32_t ResumeLoopCount(const struct _SAMPLE* pSample);

    void ApplyLevels(struct _SAMPLE* pSample);

    void ReleaseAllVoices(struct _DIG_DRIVER* pDriver);
}

#endif
