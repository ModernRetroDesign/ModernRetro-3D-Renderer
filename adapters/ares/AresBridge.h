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
typedef struct MrrAres MrrAres;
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

#ifdef __cplusplus
}
#endif
