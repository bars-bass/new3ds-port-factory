// Свои объявления вызовов Vita, которые зовёт код порта; работают через libctru (source/sys.c). Только нужное, с нуля.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <sys/stat.h>
#undef st_mtime // в newlib это макрос, а у Vita – поле
typedef int SceUID; typedef unsigned SceSize; typedef unsigned SceUInt; typedef int64_t SceOff;
typedef int (*SceKernelThreadEntry)(SceSize, void *);
// потоки, замки, часы
SceUID sceKernelCreateThread(const char *, SceKernelThreadEntry, int prio, SceSize stack, SceUInt attr, int cores, const void *);
int sceKernelStartThread(SceUID, SceSize, void *), sceKernelWaitThreadEnd(SceUID, int *, SceUInt *), sceKernelDeleteThread(SceUID), sceKernelExitDeleteThread(int);
int sceKernelGetThreadId(void), sceKernelDelayThread(SceUInt us), sceKernelChangeThreadPriority(SceUID, int), sceKernelChangeThreadCpuAffinityMask(SceUID, int), sceKernelGetThreadCpuAffinityMask(SceUID);
SceUID sceKernelCreateMutex(const char *, SceUInt, int, const void *); int sceKernelLockMutex(SceUID, int, SceUInt *), sceKernelTryLockMutex(SceUID, int), sceKernelUnlockMutex(SceUID, int);
SceUID sceKernelCreateSema(const char *, SceUInt, int, int, const void *); int sceKernelSignalSema(SceUID, int), sceKernelWaitSema(SceUID, int, SceUInt *);
unsigned long long sceKernelGetProcessTimeWide(void), sceKernelGetSystemTimeWide(void); SceUInt sceKernelGetProcessTimeLow(void);
int sceKernelExitProcess(int), sceKernelPowerTick(int), sceClibPrintf(const char *, ...);
typedef struct { SceSize size; unsigned long long runClocks; SceUInt changeCpuCount, threadPreemptCount; int lastExecutedCpuId; } SceKernelThreadInfo;
int sceKernelGetThreadInfo(SceUID, SceKernelThreadInfo *);
enum { SCE_KERNEL_CPU_MASK_USER_0 = 0x10000, SCE_KERNEL_CPU_MASK_USER_1 = 0x20000, SCE_KERNEL_CPU_MASK_USER_2 = 0x40000,
       SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND = 1, SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF = 4, SCE_KERNEL_POWER_TICK_DISABLE_OLED_DIMMING = 6 };
// память
enum { SCE_KERNEL_MEMBLOCK_TYPE_USER_RW = 1, SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW = 2 };
SceUID sceKernelAllocMemBlock(const char *, unsigned, SceSize, void *); int sceKernelGetMemBlockBase(SceUID, void **), sceKernelFreeMemBlock(SceUID);
typedef struct { SceSize size; int size_user, size_cdram, size_phycont; } SceKernelFreeMemorySizeInfo; int sceKernelGetFreeMemorySize(SceKernelFreeMemorySizeInfo *);
// файлы
enum { SCE_O_RDONLY = 1, SCE_O_WRONLY = 2, SCE_O_RDWR = 3, SCE_O_APPEND = 0x100, SCE_O_CREAT = 0x200, SCE_O_TRUNC = 0x400, SCE_SEEK_SET = 0, SCE_SEEK_CUR = 1, SCE_SEEK_END = 2 };
typedef struct { unsigned short year, month, day, hour, minute, second; unsigned microsecond; } SceDateTime;
typedef struct { int st_mode; SceOff st_size; SceDateTime st_mtime; } SceIoStat; typedef struct { SceIoStat d_stat; char d_name[256]; } SceIoDirent;
#define SCE_S_ISDIR(m) (((m) & 0xF000) == 0x1000)
SceUID sceIoOpen(const char *, int, int), sceIoDopen(const char *); int sceIoRead(SceUID, void *, SceSize), sceIoWrite(SceUID, const void *, SceSize), sceIoClose(SceUID), sceIoDread(SceUID, SceIoDirent *), sceIoDclose(SceUID);
SceOff sceIoLseek(SceUID, SceOff, int); int sceIoGetstat(const char *, SceIoStat *), sceIoMkdir(const char *, int), sceIoRemove(const char *);
// кнопки, экран, звук, часы процессора
typedef struct { uint64_t timeStamp; unsigned buttons; unsigned char lx, ly, rx, ry; } SceCtrlData;
enum { SCE_CTRL_SELECT = 1, SCE_CTRL_START = 8, SCE_CTRL_UP = 16, SCE_CTRL_RIGHT = 32, SCE_CTRL_DOWN = 64, SCE_CTRL_LEFT = 128, SCE_CTRL_LTRIGGER = 256, SCE_CTRL_RTRIGGER = 512,
       SCE_CTRL_TRIANGLE = 0x1000, SCE_CTRL_CIRCLE = 0x2000, SCE_CTRL_CROSS = 0x4000, SCE_CTRL_SQUARE = 0x8000, SCE_CTRL_MODE_ANALOG = 1 };
int sceCtrlSetSamplingMode(int), sceCtrlPeekBufferPositive(int, SceCtrlData *, int);
typedef struct { SceSize size; void *base; unsigned pitch, pixelformat, width, height; } SceDisplayFrameBuf;
enum { SCE_DISPLAY_PIXELFORMAT_A8B8G8R8, SCE_DISPLAY_SETBUF_NEXTFRAME }; int sceDisplaySetFrameBuf(const SceDisplayFrameBuf *, int), sceDisplayGetVcount(void);
enum { SCE_AUDIO_OUT_PORT_TYPE_BGM, SCE_AUDIO_OUT_MODE_STEREO }; int sceAudioOutOpenPort(int, int, int, int), sceAudioOutOutput(int, const void *), sceAudioOutReleasePort(int);
int scePowerSetArmClockFrequency(int), scePowerSetBusClockFrequency(int), scePowerSetGpuClockFrequency(int), scePowerSetGpuXbarClockFrequency(int), scePowerGetArmClockFrequency(void), scePowerGetBusClockFrequency(void), scePowerGetGpuClockFrequency(void);
int scePowerGetBatteryTemp(void), scePowerGetBatteryLifePercent(void), scePowerIsBatteryCharging(void);
typedef struct { struct { short x, y; } report[8]; unsigned reportNum; } SceTouchData; enum { SCE_TOUCH_PORT_FRONT, SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START };
int sceTouchSetSamplingState(int, int), sceTouchPeek(int, SceTouchData *, int), sceAppMgrLoadExec(const char *, char *const *, const void *), sceSysmoduleLoadModule(int);
enum { SCE_GXM_MEMORY_ATTRIB_READ, SCE_GXM_MULTISAMPLE_NONE = 0, SCE_SYSMODULE_AVPLAYER, SCE_SYSMODULE_NET }; int sceGxmMapMemory(void *, SceSize, int), sceGxmUnmapMemory(void *);
// ролики: своего проигрывателя пока нет, Init возвращает 0
typedef int SceAvPlayerHandle; typedef void *(*SceAvAlloc)(void *, uint32_t, uint32_t); typedef void (*SceAvFree)(void *, void *);
typedef struct { struct { void *objectPointer; SceAvAlloc allocate; SceAvFree deallocate; SceAvAlloc allocateTexture; SceAvFree deallocateTexture; } memoryReplacement; int basePriority, numOutputVideoFrameBuffers, autoStart, debugLevel; } SceAvPlayerInitData;
typedef struct { uint8_t *pData; uint64_t timeStamp; struct { struct { uint32_t width, height; } video; struct { uint32_t channelCount, sampleRate, size; } audio; } details; } SceAvPlayerFrameInfo;
SceAvPlayerHandle sceAvPlayerInit(SceAvPlayerInitData *); int sceAvPlayerAddSource(int, const char *), sceAvPlayerSetLooping(int, int), sceAvPlayerStop(int), sceAvPlayerClose(int), sceAvPlayerIsActive(int), sceAvPlayerStart(int), sceAvPlayerJumpToTime(int, uint64_t);
int sceAvPlayerGetAudioData(int, SceAvPlayerFrameInfo *), sceAvPlayerGetVideoData(int, SceAvPlayerFrameInfo *); uint64_t sceAvPlayerCurrentTime(int);
