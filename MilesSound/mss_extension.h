#ifndef MSS_EXTENSION_H
#define MSS_EXTENSION_H

#include "mss.h"

#define EXT_REDBOOK_PHYSICAL 0
#define EXT_REDBOOK_FILE 1
#define EXT_REDBOOK_IMAGE 2

#ifdef __cplusplus
extern "C" {
#endif

void AIL_EXT_reset_preferences(void);

#ifdef __cplusplus
class XAudio2Device;
XAudio2Device* AIL_EXT_get_digital_device(void);
#else
struct XAudio2Device;
struct XAudio2Device* AIL_EXT_get_digital_device(void);
#endif

void AIL_EXT_redbook_set_emulation(S32 emulationMode);
S32 AIL_EXT_redbook_register_track_files(S32 numberOfTracks, char** redbookTrackFiles);
S32 AIL_EXT_redbook_register_track_image(U32 redbookDiscHandle);
void AIL_EXT_redbook_close_emulation();

S32 RedbookEmulation_GetMode();
int RedbookEmulation_IsImageRegistered();
U32 RedbookEmulation_GetTrackCount();
const U32* RedbookEmulation_GetTrackStartMs();
const void* RedbookEmulation_GetRegionPointer();
U32 RedbookEmulation_GetRegionBytes();
U32 RedbookEmulation_GetRegionStartMs();

#ifdef __cplusplus
}
#endif

#endif
