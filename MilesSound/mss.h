#ifndef MSS_H
#define MSS_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>


#ifdef __cplusplus
extern "C" {
#endif


#ifndef C8
#define C8  char
#endif

#ifndef U8
#define U8  unsigned char
#endif

#ifndef S8
#define S8  signed char
#endif

#ifndef U16
#define U16 unsigned short
#endif

#ifndef S16
#define S16 signed short
#endif

#ifndef U32
#define U32 unsigned long
#endif

#ifndef S32
#define S32 signed long
#endif

#ifndef F32
#define F32 float
#endif

#ifndef F64
#define F64 double
#endif

#ifndef REALFAR
#define REALFAR unsigned long
#endif


#define AILCALLBACK

#define AILCALL

#define AILEXPORT

#define AILLIBCALLBACK

#ifndef FAR
#define FAR
#endif

#define DXDEC extern

#define DXDEF

#ifndef NULL
#define NULL 0
#endif


#define AIL_abs abs
#define AIL_atoi(str) ((U32)atoi(str))
#define AIL_memcmp memcmp
#define AIL_memcpy memcpy
#define AIL_memset memset
#define AIL_strcat strcat
#define AIL_strcmp strcmp
#define AIL_stricmp stricmp
#define AIL_strlen strlen
#define AIL_strncat strncat
#define AIL_strnicmp strnicmp
#define AIL_strcpy strcpy

#define MarkEBXAsChanged()

#define MAX_DRVRS 16
#define MAX_TIMERS 16
#define MAX_NOTES 32
#define FOR_NEST 4
#define NUM_CHANS 16
#define MAX_W_VOICES 16
#define MAX_W_ENTRIES 512

#define MIN_CHAN (1 - 1)
#define MAX_CHAN (16 - 1)
#define MIN_LOCK_CHAN (1 - 1)
#define MAX_LOCK_CHAN (16 - 1)
#define PERCUSS_CHAN (10 - 1)

#define AIL_MAX_FILE_HEADER_SIZE 4096

#define DIG_F_16BITS_MASK 1
#define DIG_F_STEREO_MASK 2
#define DIG_F_ADPCM_MASK 4
#define DIG_F_MONO_8 0
#define DIG_F_MONO_16 (DIG_F_16BITS_MASK)
#define DIG_F_STEREO_8 (DIG_F_STEREO_MASK)
#define DIG_F_STEREO_16 (DIG_F_STEREO_MASK | DIG_F_16BITS_MASK)
#define DIG_F_ADPCM_MONO_16 (DIG_F_ADPCM_MASK | DIG_F_16BITS_MASK)
#define DIG_F_ADPCM_STEREO_16 (DIG_F_ADPCM_MASK | DIG_F_16BITS_MASK | DIG_F_STEREO_MASK)
#define DIG_F_USING_ASI 16

#define DIG_PCM_SIGN 0x0001
#define DIG_PCM_ORDER 0x0002
#define DIG_PCM_POLARITY 0x0004
#define DIG_PCM_SPLIT 0x0008
#define DIG_BUFFER_SERVICE 0x0010
#define DIG_DUAL_DMA 0x0020
#define DIG_RECORDING_SUPPORTED 0x8000

#ifndef WAVE_FORMAT_PCM
#define WAVE_FORMAT_PCM 1
#endif

#ifndef WAVE_FORMAT_IMA_ADPCM
#define WAVE_FORMAT_IMA_ADPCM 0x0011
#endif

#define AIL3DIG 0
#define AIL3MDI 1

#define DIG_DETECT_8_BIT_ONLY 0x0001
#define DIG_DETECT_16_BIT_ONLY 0x0002
#define DIG_DETECT_8_AND_16_BITS 0x0003

#define DRV_INIT 0x300
#define DRV_GET_INFO 0x301
#define DRV_SERVE 0x302
#define DRV_PARSE_ENV 0x303
#define DRV_VERIFY_IO 0x304
#define DRV_INIT_DEV 0x305
#define DRV_SHUTDOWN_DEV 0x306

#define DIG_HW_VOLUME 0x400
#define DIG_START_P_CMD 0x401
#define DIG_STOP_P_REQ 0x402
#define DIG_START_R_CMD 0x403
#define DIG_STOP_R_REQ 0x404
#define DIG_VSE 0x405

#define MDI_HW_VOLUME 0x500
#define MDI_INIT_INS_MGR 0x501
#define MDI_MIDI_XMIT 0x502
#define MDI_INSTALL_T_SET 0x503
#define MDI_GET_T_STATUS 0x504
#define MDI_PROT_UNPROT_T 0x505
#define MDI_VSE 0x506

#define SYSEX_BYTE 105
#define PB_RANGE 106
#define CHAN_MUTE 107
#define CALLBACK_PFX 108
#define SEQ_BRANCH 109
#define CHAN_LOCK 110
#define CHAN_PROTECT 111
#define VOICE_PROTECT 112
#define TIMBRE_PROTECT 113
#define PATCH_BANK_SEL 114
#define INDIRECT_C_PFX 115
#define FOR_LOOP 116
#define NEXT_LOOP 117
#define CLEAR_BEAT_BAR 118
#define CALLBACK_TRIG 119
#define SEQ_INDEX 120

#define GM_BANK_MSB 0
#define MODULATION 1
#define DATA_MSB 6
#define PART_VOLUME 7
#define PANPOT 10
#define EXPRESSION 11
#define GM_BANK_LSB 32
#define DATA_LSB 38
#define SUSTAIN 64
#define REVERB 91
#define CHORUS 93
#define RPN_LSB 100
#define RPN_MSB 101
#define RESET_ALL_CTRLS 121
#define ALL_NOTES_OFF 123

#define EV_NOTE_OFF 0x80
#define EV_NOTE_ON 0x90
#define EV_POLY_PRESS 0xa0
#define EV_CONTROL 0xb0
#define EV_PROGRAM 0xc0
#define EV_CHAN_PRESS 0xd0
#define EV_PITCH 0xe0
#define EV_SYSEX 0xf0
#define EV_ESC 0xf7
#define EV_META 0xff

#define META_EOT 0x2f
#define META_TEMPO 0x51
#define META_TIME_SIG 0x58

#define SSD_EOD_CALLBACK 0
#define VOC_BLK_PTR 1
#define VOC_REP_BLK 2
#define VOC_N_REPS 3
#define VOC_MARKER 4
#define VOC_MARKER_FOUND 5
#define SSD_RELEASE 6
#define SSD_TEMP 7

#define AILT_FREE 0
#define AILT_STOPPED 1
#define AILT_RUNNING 2

#define SMP_FREE 0x0001
#define SMP_DONE 0x0002
#define SMP_PLAYING 0x0004
#define SMP_STOPPED 0x0008
#define SMP_PLAYINGBUTRELEASED 0x0010

#define SEQ_FREE 0x0001
#define SEQ_DONE 0x0002
#define SEQ_PLAYING 0x0004
#define SEQ_STOPPED 0x0008
#define SEQ_PLAYINGBUTRELEASED 0x0010

#define MDIDRVRTYPE_GM 0
#define MDIDRVRTYPE_FM_2 1
#define MDIDRVRTYPE_FM_4 2
#define MDIDRVRTYPE_SPKR 3

#define AIL_INIT_SUCCESS 0
#define AIL_NO_INI_FILE 1
#define AIL_INIT_FAILURE 2

#ifndef FILE_ERRS
#define FILE_ERRS

#define AIL_NO_ERROR 0
#define AIL_IO_ERROR 1
#define AIL_OUT_OF_MEMORY 2
#define AIL_FILE_NOT_FOUND 3
#define AIL_CANT_WRITE_FILE 4
#define AIL_CANT_READ_FILE 5
#define AIL_DISK_FULL 6

#endif

#define MIN_VAL 0
#define NOM_VAL 1
#define MAX_VAL 2

#ifndef YES
#define YES 1
#endif

#ifndef NO
#define NO 0
#endif

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif


#define DIG_RESAMPLING_TOLERANCE 0
#define DEFAULT_DRT 131

#define DIG_MIXER_CHANNELS 1
#define DEFAULT_DMC 64

#define DIG_MAX_PREDELAY_MS 2
#define DEFAULT_MPDMS 500

#define MDI_SERVICE_RATE 3
#define DEFAULT_MSR 120

#define MDI_SEQUENCES 4
#define DEFAULT_MS 8

#define MDI_DEFAULT_VOLUME 5
#define DEFAULT_MDV 127

#define MDI_QUANT_ADVANCE 6
#define DEFAULT_MQA 1

#define MDI_ALLOW_LOOP_BRANCHING 7
#define DEFAULT_ALB NO

#define MDI_DEFAULT_BEND_RANGE 8
#define DEFAULT_MDBR 2

#define MDI_DOUBLE_NOTE_OFF 9
#define DEFAULT_MDNO NO

#define DIG_ENABLE_RESAMPLE_FILTER 31
#define DEFAULT_DERF YES

#define DIG_SERVICE_RATE 10
#define DEFAULT_DSR 200

#define DIG_HARDWARE_SAMPLE_RATE 11
#define DEFAULT_DHSR NOM_VAL

#define DIG_DMA_RESERVE 12
#define DEFAULT_DDR 32768

#define DIG_LATENCY 13
#define DEFAULT_DL 100

#define DIG_USE_STEREO 14
#define DEFAULT_DUS NO

#define DIG_USE_16_BITS 15
#define DEFAULT_DU16 NO

#define DIG_ALLOW_16_BIT_DMA 16
#define DEFAULT_DA16DMA YES

#define DIG_SS_LOCK 17
#define DEFAULT_DSL NO

#define AIL_SCAN_FOR_HARDWARE 18
#define DEFAULT_ASH YES

#define AIL_ALLOW_VDM_EXECUTION 19
#define DEFAULT_AVE YES

#define DIG_INPUT_LATENCY 41
#define DEFAULT_DIL 250

#define N_PREFS 46


struct _DIG_DRIVER;
struct _MDI_DRIVER;
struct _SAMPLE;
struct _SEQUENCE;

typedef struct _DIG_DRIVER FAR *HDIGDRIVER;

typedef struct _MDI_DRIVER FAR *HMDIDRIVER;

typedef struct _SAMPLE FAR *HSAMPLE;

typedef struct _SEQUENCE FAR *HSEQUENCE;

typedef S32 HTIMER;

#pragma pack(push, 1)

typedef struct _AILSOUNDINFO
{
    S32 format;
    void const FAR *data_ptr;
    U32 data_len;
    U32 rate;
    S32 bits;
    S32 channels;
    U32 samples;
    U32 block_size;
    void const FAR *initial_ptr;
} AILSOUNDINFO;

typedef struct
{
    S16 IO;
    S16 IRQ;
    S16 DMA_8_bit;
    S16 DMA_16_bit;
    S32 IO_reserved[4];
}
IO_PARMS;

typedef struct
{
    S8 ID[8];
    U32 driver_version;
    REALFAR common_IO_configurations;
    U16 num_IO_configurations;
    REALFAR environment_string;
    IO_PARMS IO;
    S16 service_rate;
    U16 busy;
    U16 driver_num;
    U16 this_ISR;
    REALFAR prev_ISR;
    S8 scratch[128];
    S8 dev_name[80];
}
VDI_HDR;

typedef struct
{
    U16 minimum_physical_sample_rate;
    U16 nominal_physical_sample_rate;
    U16 maximum_physical_sample_rate;
    U16 minimum_DMA_half_buffer_size;
    U16 maximum_DMA_half_buffer_size;
    U32 flags;
}
DIG_MODE;

typedef struct
{
    U8 format_supported[16];
    DIG_MODE format_data[16];
}
DIG_DDT;

typedef struct
{
    REALFAR DMA_buffer_A;
    REALFAR DMA_buffer_B;
    S16 active_buffer;
}
DIG_DST;

typedef struct
{
    REALFAR library_environment;
    REALFAR GTL_suffix;
    U16 num_voices;
    U16 max_melodic_channel;
    U16 min_melodic_channel;
    U16 percussion_channel;
}
MDI_DDT;

typedef struct
{
    S8 library_directory[128];
    S8 GTL_filename[128];
    S8 MIDI_data[512];
}
MDI_DST;

typedef struct
{
    char device_name[128];
    char driver_name[128];
    IO_PARMS IO;
}
AIL_INI;

typedef struct
{
    REALFAR seg;
    U32 sel;
    void *buf;
    U32 size;
    VDI_HDR *VHDR;
    S32 type;
    S32 initialized;
    S32 PM_ISR;
    HTIMER server;
    void (AILCALL *destructor)(HDIGDRIVER);
    void *descriptor;
}
AIL_DRIVER;

typedef struct
{
    S16 AX;
    S16 BX;
    S16 CX;
    S16 DX;
    S16 SI;
    S16 DI;
}
VDI_CALL;


typedef void (AILCALLBACK FAR *AILINCB)(void const FAR *data, S32 len, U32 user_data);

typedef void (AILCALLBACK FAR *AILTIMERCB)(U32 user);

typedef void (AILCALLBACK FAR *AILSAMPLECB)(HSAMPLE sample);

typedef S32 (AILCALLBACK FAR *AILEVENTCB)(HMDIDRIVER hmi, HSEQUENCE seq, S32 status, S32 data_1, S32 data_2);

typedef S32 (AILCALLBACK FAR *AILTIMBRECB)(HMDIDRIVER hmi, S32 bank, S32 patch);

typedef S32 (AILCALLBACK FAR *AILPREFIXCB)(HSEQUENCE seq, S32 log, S32 data);

typedef void (AILCALLBACK FAR *AILTRIGGERCB)(HSEQUENCE seq, S32 log, S32 data);

typedef void (AILCALLBACK FAR *AILBEATCB)(HMDIDRIVER hmi, HSEQUENCE seq, S32 beat, S32 measure);

typedef void (AILCALLBACK FAR *AILSEQUENCECB)(HSEQUENCE seq);

typedef struct _AILTIMER
{
    U32 status;
    AILTIMERCB callback;
    U32 user;
    S32 elapsed;
    S32 value;
    S32 callingCT;
    S32 callingDS;
} AILTIMERSTR;

typedef struct _ADPCMDATATAG
{
    U32 blocksize;
    U32 extrasamples;
    U32 blockleft;
    U32 step;
    U32 savesrc;
    U32 sample;
    U32 destend;
    U32 srcend;
    U32 samplesL;
    U32 samplesR;
    U16 moresamples[16];
} ADPCMDATA;

typedef struct LOWPASS_CONSTANT_INFO
{
    S32 A;
    S32 B0, B1;
} LOWPASS_CONSTANT_INFO;

typedef struct LOWPASS_UPDATED_INFO
{
    S32 XL0, XL1;
    S32 YL0, YL1;
    S32 XR0, XR1;
    S32 YR0, YR1;
} LOWPASS_UPDATED_INFO;

typedef struct LOWPASS_INFO
{
    LOWPASS_UPDATED_INFO u;
    LOWPASS_CONSTANT_INFO c;
    F32 cutoff;
    S32 on;
} LOWPASS_INFO;

typedef struct _REDBOOKTRACKINFO
{
    U32 tracks;
    U32 trackstarts[100];
} REDBOOKTRACKINFO;

typedef struct _REDBOOK
{
    U32 DeviceID;
    U32 paused;
    U32 pausedsec;
    U32 lastendsec;
    U32 readcontents;
    REDBOOKTRACKINFO info;

    struct _SAMPLE* EmulSample;
    U32 EmulMode;
    S32 EmulVolume;
    U32 EmulCurrentTrack;
} REDBOOK;

#pragma pack(pop)

typedef struct _REDBOOK FAR *HREDBOOK;

#define REDBOOK_ERROR 0
#define REDBOOK_PLAYING 1
#define REDBOOK_PAUSED 2
#define REDBOOK_STOPPED 3

#define FILE_READ_WITH_SIZE ((void FAR *)(S32) - 1)

#define MEM_alloc AIL_mem_alloc
#define MEM_alloc_DOS AIL_mem_alloc_DOS
#define MEM_free AIL_mem_free
#define MEM_free_DOS AIL_mem_free_DOS
#define MEM_use_malloc AIL_mem_use_malloc
#define MEM_use_free AIL_mem_use_free
#define VMM_lock AIL_vmm_lock
#define VMM_lock_range AIL_vmm_lock_range
#define VMM_unlock AIL_vmm_unlock
#define VMM_unlock_range AIL_vmm_unlock_range

extern S32 AIL_preference[];

#define AIL_get_preference(number) (AIL_preference[number])


extern HDIGDRIVER DIG_first;
extern HMDIDRIVER MDI_first;

extern IO_PARMS AIL_last_IO_attempt;


extern int AIL_didaninit;

extern U16 AIL_debug;

extern U16 AIL_sys_debug;

extern U32 AIL_debugfile;

extern U32 AIL_indent;

extern U32 AIL_starttime;


DXDEC void *AILCALLBACK (*AIL_mem_alloc)(U32 size);

DXDEC void AILCALLBACK (*AIL_mem_free)(void *ptr);

DXDEC char *AILCALLBACK (*AIL_getenv)(char *vari);

DXDEC void AILCALLBACK (*AIL_int386)(U32 intnum, void *inr, void *outr);

DXDEC S32 AILCALL (*AIL_sprintf)(char *dest, char const *fmt, ...);

DXDEC S32 AILCALL (*AIL_fprintf)(U32 hand, char const *fmt, ...);

DXDEC S32 AILCALL AIL_startup_stack(void);

#define AIL_startup AIL_startup_stack


DXDEC void AILCALL AIL_shutdown(void);

DXDEC S32 AILCALL AIL_background(void);

DXDEC char FAR *AILCALL AIL_last_error(void);

DXDEC void AILCALL AIL_set_error(char const *error_msg);

DXDEC void AILCALL AIL_lock(void);
DXDEC void AILCALL AIL_unlock(void);

DXDEC void AILCALL AIL_delay(S32 intervals);

DXDEC S32 AILEXPORT AIL_set_preference(U32 number, S32 value);

DXDEC U32 AILCALL AIL_ms_count(void);
DXDEC U32 AILCALL AIL_us_count(void);

void AILSR_start(void);

void AILSR_end(void);

void AILDEBUG_start(void);

void AILDEBUG_end(void);

DXDEC S32 AILCALL AIL_time_write(void);

S32 AIL_low_background(void);

S32 ail_fprintf(U32 hand, char const *fmt, ...);

void *AILCALLBACK ail_malloc(U32 size);
void AILCALLBACK ail_free(void *ptr);
char *AILCALLBACK ail_getenv(char *vari);
void AILCALLBACK ail_int386(U32 intnum, void *inr, void *outr);
S32 AILCALL ail_sprintf(char *dest, char const *fmt, ...);


U32 cdecl AIL_lowfopen(char const *dest, U32 acc);

U32 cdecl AIL_fcreate(char const *dest);

U32 cdecl AIL_fappend(char const *dest);

U32 cdecl AIL_ferase(char const *dest);

U32 cdecl AIL_fread(U32 hand, void *dest, U32 bytes);

U32 cdecl AIL_fwrite(U32 hand, void const *dest, U32 bytes);

U32 cdecl AIL_lowfseekbegin(U32 hand, U32 pos);
U32 cdecl AIL_lowfseekcur(U32 hand, U32 pos);
U32 cdecl AIL_lowfseekend(U32 hand, U32 pos);

void cdecl AIL_fclose(U32 hand);

DXDEC S32 AILCALL AIL_vmm_lock_range(void *p1, void *p2);
DXDEC S32 AILCALL AIL_vmm_unlock_range(void *p1, void *p2);

DXDEC S32 AILCALL AIL_vmm_lock(void *start, U32 size);
DXDEC S32 AILCALL AIL_vmm_unlock(void *start, U32 size);


void *cdecl AIL_mem_use_malloc(void *AILCALLBACK (*fn)(U32));

void *cdecl AIL_mem_use_free(void AILCALLBACK (*fn)(void *));

DXDEC void FAR *AILCALL AIL_mem_alloc_lock(U32 size);
DXDEC void AILCALL AIL_mem_free_lock(void FAR *ptr);

DXDEC void FAR *cdecl AIL_API_mem_alloc_lock(U32 size);
DXDEC void cdecl AIL_API_mem_free_lock(void FAR *ptr);

DXDEC S32 AILCALL AIL_mem_alloc_DOS(U32 n_paras, void **protected_ptr, U32 *segment_far_ptr, U32 *selector);

DXDEC void AILCALL AIL_mem_free_DOS(void *protected_ptr, U32 segment_far_ptr, U32 selector);

DXDEC U32 AILCALL AIL_sel_base(U32 sel);

DXDEC void AILCALL AIL_sel_set_limit(U32 sel, U32 limit);

extern void AILCALL AIL_API_startup(void);

extern void AILCALL AIL_API_shutdown(void);
extern S32 AILCALL AIL_API_background(void);

extern S32 AILCALL AIL_API_set_preference(U32 number, S32 value);

extern void AILCALL AIL_API_set_error(char const FAR *error_msg);
extern char FAR *AILCALL AIL_API_last_error(void);


DXDEC HREDBOOK AILCALL AIL_redbook_open(U32 which);

DXDEC HREDBOOK AILEXPORT AIL_redbook_open_drive(S32 drive);

DXDEC HREDBOOK cdecl AIL_API_redbook_open_drive(S32 drive);

DXDEC void AILEXPORT AIL_redbook_close(HREDBOOK hand);

DXDEC void cdecl AIL_API_redbook_close(HREDBOOK hand);

DXDEC void AILCALL AIL_redbook_eject(HREDBOOK hand);
DXDEC void AILCALL AIL_redbook_retract(HREDBOOK hand);

DXDEC U32 AILEXPORT AIL_redbook_status(HREDBOOK hand);

DXDEC U32 cdecl AIL_API_redbook_status(HREDBOOK hand);

DXDEC U32 AILCALL AIL_redbook_tracks(HREDBOOK hand);
DXDEC U32 AILCALL AIL_redbook_track(HREDBOOK hand);

DXDEC U32 cdecl AIL_API_redbook_tracks(HREDBOOK hand);

DXDEC void AILCALL AIL_redbook_track_info(HREDBOOK hand, U32 tracknum, U32 FAR *startmsec, U32 FAR *endmsec);

DXDEC void cdecl AIL_API_redbook_track_info(HREDBOOK hand, U32 tracknum, U32 *startmsec, U32 *endmsec);

DXDEC U32 AILCALL AIL_redbook_id(HREDBOOK hand);
DXDEC U32 AILCALL AIL_redbook_position(HREDBOOK hand);

DXDEC U32 AILCALL AIL_redbook_play(HREDBOOK hand, U32 startmsec, U32 endmsec);
DXDEC U32 AILCALL AIL_redbook_pause(HREDBOOK hand);
DXDEC U32 AILCALL AIL_redbook_resume(HREDBOOK hand);

DXDEC U32 cdecl AIL_API_redbook_play(HREDBOOK hand, U32 startmsec, U32 endmsec);

DXDEC U32 AILEXPORT AIL_redbook_stop(HREDBOOK hand);

DXDEC U32 cdecl AIL_API_redbook_stop(HREDBOOK hand);

DXDEC S32 AILCALL AIL_redbook_set_volume(HREDBOOK hand, S32 volume);

DXDEC S32 cdecl AIL_API_redbook_set_volume(HREDBOOK hand, S32 volume);

DXDEC F32 AILCALL AIL_redbook_volume_level(HREDBOOK hand);
DXDEC F32 AILCALL AIL_redbook_set_volume_level(HREDBOOK hand, F32 volume);

DXDEC S32 AILCALL AIL_install_DIG_INI(HDIGDRIVER *dig);
DXDEC S32 AILCALL AIL_install_MDI_INI(HMDIDRIVER *mdi);

DXDEC S32 cdecl AIL_API_install_DIG_INI(HDIGDRIVER *dig);
DXDEC S32 cdecl AIL_API_install_MDI_INI(HMDIDRIVER *mdi);

DXDEC char FAR *AILCALL AIL_set_driver_directory(char const FAR *dir);

DXDEC char FAR *cdecl AIL_API_set_driver_directory(char const FAR *dir);

DXDEC HSAMPLE AILCALL AIL_allocate_sample_handle(HDIGDRIVER dig);
DXDEC void AILCALL AIL_init_sample(HSAMPLE S);
DXDEC void AILCALL AIL_release_sample_handle(HSAMPLE S);

DXDEC HSAMPLE cdecl AIL_API_allocate_sample_handle(HDIGDRIVER dig);
DXDEC void cdecl AIL_API_init_sample(HSAMPLE S);
DXDEC void cdecl AIL_API_release_sample_handle(HSAMPLE S);

DXDEC U32 AILCALL AIL_sample_status(HSAMPLE S);
DXDEC void AILCALL AIL_end_sample(HSAMPLE S);

DXDEC void AILCALL AIL_set_sample_user_data(HSAMPLE S, U32 index, intptr_t value);

DXDEC intptr_t AILCALL AIL_sample_user_data(HSAMPLE S, U32 index);

DXDEC U32 cdecl AIL_API_sample_status(HSAMPLE S);
DXDEC void cdecl AIL_API_end_sample(HSAMPLE S);
DXDEC void cdecl AIL_API_set_sample_user_data(HSAMPLE S, U32 index, intptr_t value);
DXDEC intptr_t cdecl AIL_API_sample_user_data(HSAMPLE S, U32 index);

DXDEC void AILCALL AIL_set_sample_type(HSAMPLE S, S32 format, U32 flags);
DXDEC void AILCALL AIL_set_sample_address(HSAMPLE S, void const FAR *start, U32 len);
DXDEC void AILCALL AIL_set_sample_playback_rate(HSAMPLE S, S32 playback_rate);
DXDEC void AILCALL AIL_set_sample_volume(HSAMPLE S, S32 volume);
DXDEC void AILCALL AIL_set_sample_pan(HSAMPLE S, S32 pan);
DXDEC void AILCALL AIL_set_sample_loop_count(HSAMPLE S, S32 loop_count);
DXDEC void AILCALL AIL_set_sample_loop_block(HSAMPLE S, S32 loop_start_offset, S32 loop_end_offset);
DXDEC void AILCALL AIL_start_sample(HSAMPLE S);
DXDEC void AILCALL AIL_stop_sample(HSAMPLE S);
DXDEC void AILCALL AIL_resume_sample(HSAMPLE S);

DXDEC void cdecl AIL_API_set_sample_type(HSAMPLE S, S32 format, U32 flags);
DXDEC void cdecl AIL_API_set_sample_address(HSAMPLE S, void const FAR *start, U32 len);
DXDEC void cdecl AIL_API_set_sample_playback_rate(HSAMPLE S, S32 playback_rate);
DXDEC void cdecl AIL_API_set_sample_volume(HSAMPLE S, S32 volume);
DXDEC void cdecl AIL_API_set_sample_pan(HSAMPLE S, S32 pan);
DXDEC void cdecl AIL_API_set_sample_loop_count(HSAMPLE S, S32 loop_count);
DXDEC void cdecl AIL_API_set_sample_loop_block(HSAMPLE S, S32 loop_start_offset, S32 loop_end_offset);
DXDEC void cdecl AIL_API_start_sample(HSAMPLE S);
DXDEC void cdecl AIL_API_stop_sample(HSAMPLE S);
DXDEC void cdecl AIL_API_resume_sample(HSAMPLE S);


#ifdef __cplusplus
}
#endif

#endif
