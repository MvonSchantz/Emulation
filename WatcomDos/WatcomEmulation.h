#pragma once

#include "DosEmulation.h"

#include <sys/stat.h>

#include <intrin.h>

#define WATCOMDOS_API

#define WATCOMDOS_NOINLINE __declspec(noinline)
#define WATCOMDOS_NORETURN __declspec(noreturn)

#pragma pack(push, 1)

struct DWORDREGS
{
    uintptr_t eax;
    uintptr_t ebx;
    uintptr_t ecx;
    uintptr_t edx;
    uintptr_t esi;
    uintptr_t edi;
    unsigned int cflag;
};

#if UINTPTR_MAX == 0xFFFFFFFFFFFFFFFFu
#define DUMMY32(n) unsigned int n;
#else
#define DUMMY32(n)
#endif

struct WORDREGS
{
    unsigned short ax; unsigned short _1b; DUMMY32(_1a)
    unsigned short bx; unsigned short _2b; DUMMY32(_2a)
    unsigned short cx; unsigned short _3b; DUMMY32(_3a)
    unsigned short dx; unsigned short _4b; DUMMY32(_4a)
    unsigned short si; unsigned short _5b; DUMMY32(_5a)
    unsigned short di; unsigned short _6b; DUMMY32(_6a)
    unsigned int cflag;
};

struct BYTEREGS
{
    unsigned char al, ah; unsigned short _1b; DUMMY32(_1a)
    unsigned char bl, bh; unsigned short _2b; DUMMY32(_2a)
    unsigned char cl, ch; unsigned short _3b; DUMMY32(_3a)
    unsigned char dl, dh; unsigned short _4b; DUMMY32(_4a)
};

union REGS
{
    struct DWORDREGS x;
    struct WORDREGS w;
    struct BYTEREGS h;
};

#undef DUMMY32

struct SREGS
{

    uintptr_t es, cs, ss, ds, fs, gs;
};

struct diskinfo_t
{
    unsigned int drive;
    unsigned int head;
    unsigned int track;
    unsigned int sector;
    unsigned int nsectors;
    void* buffer;
};

struct dosdate_t
{
    unsigned char day;
    unsigned char month;
    unsigned short year;
    unsigned char dayofweek;
};

struct dostime_t
{
    unsigned char hour;
    unsigned char minute;
    unsigned char second;
    unsigned char hsecond;
};

#if !defined(_DISKFREE_T_DEFINED_) && !defined(_DISKFREE_T_DEFINED)
#define _DISKFREE_T_DEFINED_
#define _DISKFREE_T_DEFINED

struct _diskfree_t
{
    unsigned short total_clusters;
    unsigned short avail_clusters;
    unsigned short sectors_per_cluster;
    unsigned short bytes_per_sector;
};

#endif

#pragma pack(pop)

#define FP_OFF(p) ((unsigned int)(uintptr_t)(p))
#define FP_SEG(p) ((unsigned short)(((unsigned long long)(uintptr_t)(p)) >> 16))
#define FP_UINT(p) ((uintptr_t)(p))

#ifdef __cplusplus

class WatcomDosMachine : public DosMachine
{
public:
    int Interrupt(int intNo, const union REGS* inregs, union REGS* outregs, const struct SREGS* segregs);

    static void ToDosRegisters(const union REGS* regs, struct DosRegisters* dosRegs);

    static void FromDosRegisters(const struct DosRegisters* dosRegs, union REGS* regs);

    static void ToDosSegments(const struct SREGS* segregs, struct DosSegments* dosSegs);

    static void FromDosSegments(const struct DosSegments* dosSegs, struct SREGS* segregs);
};

extern "C" {
#endif

WATCOMDOS_API void delay(unsigned int __milliseconds);


WATCOMDOS_API int int386(int intNo, union REGS* inregs, union REGS* outregs);
WATCOMDOS_API int int386x(int intNo, union REGS* inregs, union REGS* outregs, struct SREGS* segregs);

WATCOMDOS_API int intdos(union REGS* inregs, union REGS* outregs);
WATCOMDOS_API int intdosx(union REGS* inregs, union REGS* outregs, struct SREGS* segregs);

WATCOMDOS_API void segread(struct SREGS* segregs);


WATCOMDOS_API unsigned short _bios_disk(unsigned int cmd, struct diskinfo_t* diskinfo);

WATCOMDOS_API unsigned short _bios_equiplist(void);

WATCOMDOS_API unsigned short _bios_printer(unsigned int cmd, unsigned int port, unsigned int data);


WATCOMDOS_API void _dos_getdate(struct dosdate_t* date);
WATCOMDOS_API void _dos_gettime(struct dostime_t* time);

WATCOMDOS_API void _dos_setdrive(unsigned int drive, unsigned int* drives);

WATCOMDOS_API unsigned int _dos_getdiskfree(unsigned int drive, struct _diskfree_t* diskspace);

WATCOMDOS_API void* _dos_getvect(int intNo);
WATCOMDOS_API void _dos_setvect(int intNo, void* handler);

WATCOMDOS_API void _chain_intr(void (*handler)());

WATCOMDOS_API void _harderr(int (*handler)(unsigned int uDeviceError, unsigned int uErrorCode, unsigned int* puDeviceHeader));


WATCOMDOS_API int atoi_(const char* strValue);

WATCOMDOS_API long atol_(const char* strValue);

WATCOMDOS_API int rand_(void);

WATCOMDOS_API void srand_(unsigned int uiSeed);


#if !defined(WINDOWS_HEAP)

WATCOMDOS_API void* _nmalloc(size_t uiSize);

WATCOMDOS_API void _nfree(void* pvBlock);

WATCOMDOS_API size_t _nmsize(void* pvBlock);

WATCOMDOS_API size_t _memavl();

WATCOMDOS_API size_t _memmax();

#else

#define _nmalloc(uiSize) malloc(uiSize)

#define _nfree(pvBlock) free(pvBlock)

#define _nmsize(pvBlock) _msize(pvBlock)

#define _memavl() (0x20000000)

#define _memmax() (0x20000000)

#endif

#if defined(_DEBUG)
WATCOMDOS_API int WatcomHeapDiagValidate(const char* strWhere);

WATCOMDOS_API int WatcomHeapDiagLocate(void* pvAddress, char** ppMiniHeapBase, char** ppBlockUser,
    size_t* puBlockLength, int* pfBlockAllocated);
#endif


#define WATCOMDOS_PATH_SIZE 260

WATCOMDOS_API const char* WatcomDosShortPath(const char* strPath, char* strShortPath, unsigned int uiBufferSize);

WATCOMDOS_API FILE* watcom_fopen(const char* strPath, const char* strMode);

WATCOMDOS_API int watcom_open(const char* strPath, int iOpenMode);

WATCOMDOS_API int watcom_access(const char* strPath, int iAccessMode);

WATCOMDOS_API int watcom_unlink(const char* strPath);

WATCOMDOS_API int watcom_mkdir(const char* strPath);

WATCOMDOS_API int watcom_chdir(const char* strPath);

WATCOMDOS_API int watcom_stat(const char* strPath, struct stat* pStat);


#define _A_NORMAL   0x00
#define _A_RDONLY   0x01
#define _A_HIDDEN   0x02
#define _A_SYSTEM   0x04
#define _A_VOLID    0x08
#define _A_SUBDIR   0x10
#define _A_ARCH     0x20

#pragma pack(push, 1)

struct dirent
{
    char d_dta[21];  // 0x00
    char d_attr;  // 0x15
    unsigned short d_time;  // 0x16
    unsigned short d_date;  // 0x18
    long d_size;  // 0x1A
    char d_name[13];  // 0x1E
    unsigned short d_ino;  // 0x2B
    char d_first;  // 0x2D
    char* d_openpath;  // 0x2E
};

#pragma pack(pop)

WATCOMDOS_API struct dirent* opendir(const char* strPath);
WATCOMDOS_API struct dirent* readdir(struct dirent* pDir);
WATCOMDOS_API int closedir(struct dirent* pDir);


#pragma pack(push, 1)

struct find_t
{
    char reserved[21];  // 0x00
    char attrib;  // 0x15
    unsigned short wr_time;  // 0x16
    unsigned short wr_date;  // 0x18
    unsigned long size;  // 0x1A
    char name[13];  // 0x1E
};

#pragma pack(pop)

WATCOMDOS_API unsigned int _dos_findfirst(const char* strFileSpec, unsigned int uiAttributes, struct find_t* pFindData);
WATCOMDOS_API unsigned int _dos_findnext(struct find_t* pFindData);
WATCOMDOS_API unsigned int _dos_findclose(struct find_t* pFindData);

WATCOMDOS_API unsigned int _dos_getfileattr(const char* strPath, unsigned int* pAttributes);


WATCOMDOS_API int _CPU_type(void);
WATCOMDOS_API int _CPU_coprocessor(void);

WATCOMDOS_API void WatcomDosDisableInterrupts(void);
WATCOMDOS_API void WatcomDosEnableInterrupts(void);

#define _disable() WatcomDosDisableInterrupts()
#define _enable() WatcomDosEnableInterrupts()

#define inp(port) ((unsigned int)__inbyte((unsigned short)(port)))
#define outp(port, value) ((void)__outbyte((unsigned short)(port), (unsigned char)(value)))

WATCOMDOS_API void* set_stack(void* pNewStack);


struct sWatcomJumpRecord
{
    struct DosCooperativeRecord recMachine;  // 0x00
    struct DosCooperativeContext* pOwnerContext;
    unsigned int rguiUnused[4];
};

WATCOMDOS_API WATCOMDOS_NOINLINE int setjmp_(struct sWatcomJumpRecord* pRecord);

WATCOMDOS_API WATCOMDOS_NORETURN void longjmp_(struct sWatcomJumpRecord* pRecord, int iValue);

WATCOMDOS_API void WatcomCooperativeRegisterStack(void* pStackTop, struct DosCooperativeContext* pContext);
WATCOMDOS_API struct DosCooperativeContext* WatcomCooperativeContextOfStack(void* pStackTop);
WATCOMDOS_API void* WatcomCooperativeStackOfContext(struct DosCooperativeContext* pContext);

WATCOMDOS_API void WatcomDosSetExtraSegmentToDataSegment(void);

WATCOMDOS_API int _CPU_ticks(int cpuType);


WATCOMDOS_API unsigned int WatcomDosSplitParms(char* strParms, char** rgParms, char** ppParmsEnd);

WATCOMDOS_API void* WatcomDosGetArgv(const char* strProgramName, const char* strCmdLine, int* piArgc, char*** prgArgv);

WATCOMDOS_API const char* WatcomDosProgramName(const char* strPath, char* strProgramName, unsigned int uiBufferSize);

#ifdef __cplusplus
}
#endif
