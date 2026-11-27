#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef MRR_ARES_EXPORTS
#define MRR_ARES_API __declspec(dllexport)
#else
#define MRR_ARES_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum MrrAresSystem { MRR_NES_NTSC, MRR_FAMICOM, MRR_NES_PAL, MRR_MASTER_SYSTEM, MRR_MARK_III,
    MRR_GENESIS, MRR_MEGA_DRIVE, MRR_SNES, MRR_SUPER_FAMICOM, MRR_GBA, MRR_N64, MRR_PS1, MRR_ARES_SYSTEMS };
enum MrrAresButton {
    MRR_RIGHT = 1, MRR_LEFT = 2, MRR_UP = 4, MRR_DOWN = 8, MRR_A = 16, MRR_B = 32,
    MRR_SELECT = 64, MRR_START = 128, MRR_C = 256, MRR_X = 512, MRR_Y = 1024, MRR_L = 2048, MRR_R = 4096,
    MRR_Z = 8192, MRR_C_UP = 16384, MRR_C_DOWN = 32768, MRR_C_LEFT = 65536, MRR_C_RIGHT = 131072,
    MRR_L2 = 262144, MRR_R2 = 524288
};
enum MrrAresAddress { MRR_NO_BUS, MRR_CPU_BUS, MRR_VIDEO_BUS };
/* Bounded host observation storage; these are not console hardware limits. */
enum MrrAresObservationLimits { MRR_PS1_DRAW_LIMIT = 1024, MRR_PS1_GTE_LIMIT = 1024, MRR_PS1_DMA_LIMIT = 2048 };
typedef struct MrrAres MrrAres;
/* Optional host publication diagnostics. Default off. Copies the existing
   Platform::video argument before conversion; never runs/synchronizes hardware. */
typedef struct {
    uint64_t runs, snapshots, callbacks, publications, publicationRun;
    uint64_t videoHostNanoseconds, snapshotHostNanoseconds;
    unsigned sourceWidth, sourceHeight, sourcePitchBytes;
    unsigned left, top, width, height, strideX, strideY;
    unsigned boundaryFlags, accepted;
    unsigned device[32]; /* PS1 display/draw fields, read directly without MMIO. */
} MrrAresPresentationInfo;
MRR_ARES_API int mrrAresObservePresentation(MrrAres*, int enabled);
MRR_ARES_API int mrrAresPresentationInfo(const MrrAres*, MrrAresPresentationInfo*);
MRR_ARES_API const uint32_t* mrrAresUpstreamVideo(const MrrAres*, size_t* pixels);
typedef struct { const char* name; size_t size; const uint8_t* data; } MrrAresSaveData;
enum MrrProgressRestrictions { MRR_PROGRESS_DYNAMIC_EEPROM=1,MRR_PROGRESS_RTC=2,MRR_PROGRESS_NES_NV_LAYOUT=4 };
MRR_ARES_API unsigned mrrAresProgressRestrictions(unsigned system,const uint8_t* image,size_t size);
/* Normal upstream peripherals selected before power. Version 1; bit zero is
   native port one. Existing open functions retain one controller and no cards. */
typedef struct { unsigned version, controllerMask, ps1CardMask; } MrrAresSessionOptions;
MRR_ARES_API MrrAres* mrrAresOpenSession(unsigned system, const uint8_t* image, size_t size,
    const uint8_t* firmware, size_t firmwareSize, const char* cuePath,
    const MrrAresSaveData* saves, unsigned count, int n64GpuAcceleration,
    const MrrAresSessionOptions* options);
/* Owner thread, between native runs. These APIs never advance/reset the core. */
MRR_ARES_API int mrrAresPortInput(MrrAres*, unsigned port, unsigned buttons, int x, int y);
MRR_ARES_API unsigned mrrAresControllerMask(const MrrAres*);
MRR_ARES_API int mrrAresSetControllerMask(MrrAres*, unsigned mask);
MRR_ARES_API unsigned mrrAresPs1CardBusy(const MrrAres*);
MRR_ARES_API unsigned mrrAresPs1CardMask(const MrrAres*);
/* Caller checkpoints the old card first. 128-KiB raw payload, or null/0 for
   normal upstream blank formatting. Only idle card buses may be changed. */
MRR_ARES_API int mrrAresPs1CardMount(MrrAres*, unsigned port, int connected,
    const uint8_t* data, size_t size);
MRR_ARES_API int mrrAresPs1Eject(MrrAres*);
MRR_ARES_API int mrrAresPs1Insert(MrrAres*, const char* cuePath);
/* Metadata query only; -1 means unsupported media. At most three save devices. */
MRR_ARES_API int mrrAresDescribeSaves(unsigned system, const uint8_t* image, size_t size,
    MrrAresSaveData* output, unsigned capacity);
/* Save bytes are copied into ordinary VFS media before connect/power, never live memory. */
MRR_ARES_API MrrAres* mrrAresOpenPersistent(unsigned system, const uint8_t* image, size_t size,
    const uint8_t* firmware, size_t firmwareSize, const char* cuePath,
    const MrrAresSaveData* saves, unsigned count);
/* Calls upstream root->save(); returns borrowed VFS data, not emulator memory. */
MRR_ARES_API int mrrAresExportSaves(MrrAres*, MrrAresSaveData* output, unsigned capacity);
typedef struct {
    const char* id;
    unsigned base, size, bankSize, addressSpace;
} MrrAresRegion;
typedef struct {
    uint64_t step, snapshot, pixels, audio, captureRsp, captureRdp, captureGpu, captureGte, captureVram; /* nanoseconds */
} MrrAresCosts;

/* Bootstraps and cartridge contents are copied before open returns. */
MRR_ARES_API MrrAres* mrrAresOpen(unsigned system, const uint8_t* image, size_t size);
MRR_ARES_API MrrAres* mrrAresOpenConfigured(unsigned system, const uint8_t* image, size_t size,
    const uint8_t* firmware, size_t firmwareSize, const char* cuePath);
MRR_ARES_API const char* mrrAresLastLoadFailure(void);
MRR_ARES_API void mrrAresClose(MrrAres*);
MRR_ARES_API void mrrAresReset(MrrAres*);
MRR_ARES_API double mrrAresRate(const MrrAres*);
MRR_ARES_API int mrrAresSupports(unsigned system);
/* 0: no frame, 1: frame with snapshot, 2: video-only boundary (including startup). */
MRR_ARES_API int mrrAresStep(MrrAres*, unsigned buttons);
/* Read-only host callback flags after Step: bit 0 fresh snapshot, bit 1 video.
   Video absence does not imply missing CPU/gameplay progress. */
MRR_ARES_API unsigned mrrAresBoundaryFlags(const MrrAres*);
/* Existing upstream N64 GPU option, selected before load/power. Defaults stay on. */
MRR_ARES_API MrrAres* mrrAresOpenPersistentOptions(unsigned system,const uint8_t* image,size_t size,
    const uint8_t* firmware,size_t firmwareSize,const char* cuePath,
    const MrrAresSaveData* saves,unsigned count,int n64GpuAcceleration);
/* Signed host axis range -32767..32767; sampled by the emulated controller. */
MRR_ARES_API void mrrAresAnalog(MrrAres*, int x, int y);
MRR_ARES_API void mrrAresCapture(MrrAres*, int enabled);
/* Disabled graphics regions are unavailable, not zero-valued hardware snapshots. */
MRR_ARES_API const uint8_t* mrrAresVideo(const MrrAres*, unsigned* width, unsigned* height);
MRR_ARES_API const float* mrrAresAudio(const MrrAres*, unsigned* count);
MRR_ARES_API unsigned mrrAresRegionCount(const MrrAres*);
MRR_ARES_API int mrrAresRegion(const MrrAres*, unsigned index, MrrAresRegion*);
MRR_ARES_API const uint8_t* mrrAresMemory(const MrrAres*, unsigned index);
MRR_ARES_API void mrrAresFrameCosts(const MrrAres*, MrrAresCosts*);
/* Native public Node::System serialization. Owner thread, outside run/callbacks.
   The save pointer is borrowed until the next state save/load/close.
   Load may mutate before failure; callers must validate their container first. */
MRR_ARES_API const char* mrrAresStateCompatibility(const MrrAres*);
MRR_ARES_API int mrrAresSaveState(MrrAres*, const uint8_t** data, size_t* size);
MRR_ARES_API int mrrAresLoadState(MrrAres*, const uint8_t* data, size_t size);

#ifdef __cplusplus
}
#endif
