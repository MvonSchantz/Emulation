#include <windows.h>

#include <xaudio2.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <ks.h>
#include <ksproxy.h>
#include <ksmedia.h>

#include <stdio.h>
#include <stdint.h>

namespace
{
    const uint32_t cMaxChannelConfigValues = 16;

    const uint32_t cValidBitsTextSize = 32;

    const uint32_t rgSpeakerMaskBits[] = { SPEAKER_FRONT_LEFT, SPEAKER_FRONT_RIGHT, SPEAKER_FRONT_CENTER,
        SPEAKER_LOW_FREQUENCY, SPEAKER_BACK_LEFT, SPEAKER_BACK_RIGHT, SPEAKER_FRONT_LEFT_OF_CENTER,
        SPEAKER_FRONT_RIGHT_OF_CENTER, SPEAKER_BACK_CENTER, SPEAKER_SIDE_LEFT, SPEAKER_SIDE_RIGHT,
        SPEAKER_TOP_CENTER, SPEAKER_TOP_FRONT_LEFT, SPEAKER_TOP_FRONT_CENTER, SPEAKER_TOP_FRONT_RIGHT,
        SPEAKER_TOP_BACK_LEFT, SPEAKER_TOP_BACK_CENTER, SPEAKER_TOP_BACK_RIGHT };

    const uint32_t cSpeakerMaskBits = (uint32_t)(sizeof(rgSpeakerMaskBits) / sizeof(rgSpeakerMaskBits[0]));

    const char* SpeakerNameOfMaskBit(uint32_t dwMaskBit)
    {
        if (dwMaskBit == SPEAKER_FRONT_LEFT) { return "FrontLeft"; }
        if (dwMaskBit == SPEAKER_FRONT_RIGHT) { return "FrontRight"; }
        if (dwMaskBit == SPEAKER_FRONT_CENTER) { return "FrontCenter"; }
        if (dwMaskBit == SPEAKER_LOW_FREQUENCY) { return "LowFrequency"; }
        if (dwMaskBit == SPEAKER_BACK_LEFT) { return "BackLeft"; }
        if (dwMaskBit == SPEAKER_BACK_RIGHT) { return "BackRight"; }
        if (dwMaskBit == SPEAKER_FRONT_LEFT_OF_CENTER) { return "FrontLeftOfCenter"; }
        if (dwMaskBit == SPEAKER_FRONT_RIGHT_OF_CENTER) { return "FrontRightOfCenter"; }
        if (dwMaskBit == SPEAKER_BACK_CENTER) { return "BackCenter"; }
        if (dwMaskBit == SPEAKER_SIDE_LEFT) { return "SideLeft"; }
        if (dwMaskBit == SPEAKER_SIDE_RIGHT) { return "SideRight"; }
        if (dwMaskBit == SPEAKER_TOP_CENTER) { return "TopCenter"; }
        if (dwMaskBit == SPEAKER_TOP_FRONT_LEFT) { return "TopFrontLeft"; }
        if (dwMaskBit == SPEAKER_TOP_FRONT_CENTER) { return "TopFrontCenter"; }
        if (dwMaskBit == SPEAKER_TOP_FRONT_RIGHT) { return "TopFrontRight"; }
        if (dwMaskBit == SPEAKER_TOP_BACK_LEFT) { return "TopBackLeft"; }
        if (dwMaskBit == SPEAKER_TOP_BACK_CENTER) { return "TopBackCenter"; }
        if (dwMaskBit == SPEAKER_TOP_BACK_RIGHT) { return "TopBackRight"; }

        return "Unknown";
    }

    void PrintSpeakerOrderOfMask(uint32_t dwChannelMask)
    {
        printf("Mask 0x%08X names:", dwChannelMask);
        uint32_t cSpeakers = 0;
        for (uint32_t iBit = 0; iBit < 32; iBit++)
        {
            const uint32_t dwMaskBit = 1u << iBit;
            if ((dwChannelMask & dwMaskBit) != 0)
            {
                printf(" %u=%s", (unsigned)cSpeakers, SpeakerNameOfMaskBit(dwMaskBit));
                cSpeakers++;
            }
        }
        printf(" (%u speakers)\n", (unsigned)cSpeakers);
    }

    const char* SubFormatNameOf(const GUID& recSubFormat)
    {
        if (IsEqualGUID(recSubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)) { return "IEEE_FLOAT"; }
        if (IsEqualGUID(recSubFormat, KSDATAFORMAT_SUBTYPE_PCM)) { return "PCM"; }
        if (IsEqualGUID(recSubFormat, KSDATAFORMAT_SUBTYPE_ADPCM)) { return "ADPCM"; }
        if (IsEqualGUID(recSubFormat, KSDATAFORMAT_SUBTYPE_ALAW)) { return "ALAW"; }
        if (IsEqualGUID(recSubFormat, KSDATAFORMAT_SUBTYPE_MULAW)) { return "MULAW"; }

        return "other";
    }

    void PrintFormatOf(const char* pszOwner, const WAVEFORMATEX* pFormat)
    {
        uint32_t dwChannelMask = 0;
        const char* pszSubFormat = "no";
        char rgValidBits[cValidBitsTextSize] = "no valid bits";
        if (pFormat->wFormatTag == WAVE_FORMAT_EXTENSIBLE && pFormat->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX))
        {
            const WAVEFORMATEXTENSIBLE* pExtended = (const WAVEFORMATEXTENSIBLE*)pFormat;
            dwChannelMask = pExtended->dwChannelMask;
            pszSubFormat = SubFormatNameOf(pExtended->SubFormat);
            snprintf(rgValidBits, cValidBitsTextSize, "valid %u", (unsigned)pExtended->Samples.wValidBitsPerSample);
        }

        printf("%s: %u ch %u Hz %u-bit (%s) tag 0x%04X mask 0x%08X subformat %s.\n", pszOwner,
               (unsigned)pFormat->nChannels, (unsigned)pFormat->nSamplesPerSec,
               (unsigned)pFormat->wBitsPerSample, rgValidBits, (unsigned)pFormat->wFormatTag,
               dwChannelMask, pszSubFormat);
        if (dwChannelMask != 0)
        {
            PrintSpeakerOrderOfMask(dwChannelMask);
        }
    }

    void PrintSpeakerVocabulary(void)
    {
        printf("Speaker positions, in the order their bits lay channels out in:");
        for (uint32_t iBit = 0; iBit < cSpeakerMaskBits; iBit++)
        {
            printf(" %u=%s", (unsigned)iBit, SpeakerNameOfMaskBit(rgSpeakerMaskBits[iBit]));
        }
        printf(".\n");
    }

}

int main()
{
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr))
    {
        printf("NOTE: COM answered 0x%08X to being initialized, and the probe goes on.\n", (unsigned)hr);
    }

    IXAudio2* pEngine = nullptr;
    hr = XAudio2Create(&pEngine, 0);
    if (FAILED(hr) || pEngine == nullptr)
    {
        printf("FAIL: the audio engine answered 0x%08X to being created.\n", (unsigned)hr);
        return 1;
    }

    IXAudio2MasteringVoice* pMasterVoice = nullptr;
    hr = pEngine->CreateMasteringVoice(&pMasterVoice, 0, 0, 0, nullptr, nullptr, AudioCategory_GameEffects);
    if (FAILED(hr) || pMasterVoice == nullptr)
    {
        printf("FAIL: the audio engine answered 0x%08X to the mastering voice of the default device.\n",
               (unsigned)hr);
        pEngine->Release();
        return 1;
    }

    XAUDIO2_VOICE_DETAILS recVoiceDetails{};
    pMasterVoice->GetVoiceDetails(&recVoiceDetails);
    DWORD dwMasterMask = 0;
    pMasterVoice->GetChannelMask(&dwMasterMask);
    printf("Master voice: %u channels at %u Hz, mask 0x%08X.\n", (unsigned)recVoiceDetails.InputChannels,
           (unsigned)recVoiceDetails.InputSampleRate, (unsigned)dwMasterMask);
    if (dwMasterMask != 0)
    {
        PrintSpeakerOrderOfMask((uint32_t)dwMasterMask);
    }

    IMMDeviceEnumerator* pEnumerator = nullptr;
    IMMDevice* pEndpoint = nullptr;
    IAudioClient* pAudioClient = nullptr;
    IKsPropertySet* pKsPropertySet = nullptr;
    LPWSTR pwszEndpointId = nullptr;
    WAVEFORMATEX* pMixFormat = nullptr;

    hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                          (void**)&pEnumerator);
    if (SUCCEEDED(hr) && pEnumerator != nullptr)
    {
        hr = pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pEndpoint);
    }
    if (SUCCEEDED(hr) && pEndpoint != nullptr)
    {
        hr = pEndpoint->GetId(&pwszEndpointId);
    }
    if (SUCCEEDED(hr) && pEndpoint != nullptr)
    {
        printf("Endpoint: %ls\n", pwszEndpointId);
        hr = pEndpoint->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&pAudioClient);
    }
    if (SUCCEEDED(hr) && pAudioClient != nullptr)
    {
        hr = pAudioClient->GetMixFormat(&pMixFormat);
    }
    if (SUCCEEDED(hr) && pMixFormat != nullptr)
    {
        PrintFormatOf("Mix format: ", pMixFormat);
    }
    else
    {
        printf("Mix format: the endpoint API answered 0x%08X.\n", (unsigned)hr);
    }

    if (pEndpoint == nullptr)
    {
        printf("Channel config: the endpoint API answered no endpoint, so nothing was asked.\n");
    }
    else
    {
        hr = pEndpoint->Activate(__uuidof(IKsPropertySet), CLSCTX_ALL, nullptr, (void**)&pKsPropertySet);
        if (FAILED(hr) || pKsPropertySet == nullptr)
        {
            printf("Channel config: the endpoint answered 0x%08X to the kernel streaming property set.\n",
                   (unsigned)hr);
        }
        else
        {
            ULONG dwSupport = 0;
            hr = pKsPropertySet->QuerySupported(KSPROPSETID_Audio, KSPROPERTY_AUDIO_CHANNEL_CONFIG, &dwSupport);
            if (FAILED(hr))
            {
                printf("Channel config: the endpoint answered 0x%08X to supporting the property.\n", (unsigned)hr);
            }
            else
            {
                ULONG rgValues[cMaxChannelConfigValues] = { 0 };
                ULONG cbGot = 0;
                ULONG dwPin = 0;
                hr = pKsPropertySet->Get(KSPROPSETID_Audio, KSPROPERTY_AUDIO_CHANNEL_CONFIG, &dwPin,
                                          sizeof(dwPin), rgValues, sizeof(rgValues), &cbGot);
                if (FAILED(hr))
                {
                    printf("Channel config: the endpoint answered 0x%08X with support flags 0x%08X.\n",
                           (unsigned)hr, (unsigned)dwSupport);
                }
                else
                {
                    printf("Channel config: %u value(s), support flags 0x%08X:",
                           (unsigned)(cbGot / sizeof(ULONG)), (unsigned)dwSupport);
                    for (ULONG iValue = 0; iValue * sizeof(ULONG) < cbGot; iValue++)
                    {
                        printf(" 0x%X", (unsigned)rgValues[iValue]);
                    }
                    printf("\n");
                }
            }
        }
    }

    if (pMixFormat != nullptr)
    {
        CoTaskMemFree(pMixFormat);
    }
    if (pwszEndpointId != nullptr)
    {
        CoTaskMemFree(pwszEndpointId);
    }
    if (pKsPropertySet != nullptr)
    {
        pKsPropertySet->Release();
    }
    if (pAudioClient != nullptr)
    {
        pAudioClient->Release();
    }
    if (pEndpoint != nullptr)
    {
        pEndpoint->Release();
    }
    if (pEnumerator != nullptr)
    {
        pEnumerator->Release();
    }

    pMasterVoice->DestroyVoice();
    pEngine->Release();

    printf("PROBE DONE\n");
    return 0;
}
