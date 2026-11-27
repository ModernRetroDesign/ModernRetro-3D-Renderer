#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MrrGb MrrGb;
typedef void (*MrrGbAudio)(void *user, int16_t left, int16_t right);
typedef enum {
    MRR_GB_WRAM, MRR_GB_HRAM, MRR_GB_VRAM, MRR_GB_OAM, MRR_GB_IO, MRR_GB_IE,
    MRR_GB_CART_RAM, MRR_GB_BG_PALETTE, MRR_GB_OBJ_PALETTE, MRR_GB_GRAPHICS_MODE
} MrrGbRegion;
typedef enum {
    MRR_GB_UNAVAILABLE, MRR_GB_RENDERED, MRR_GB_BLANK, MRR_GB_REPEAT
} MrrGbBoundary;

MrrGb *mrrGbCreate(bool color, const uint8_t *boot, size_t bootSize, uint32_t *framebuffer,
                  unsigned audioRate, MrrGbAudio audio, void *user);
void mrrGbDestroy(MrrGb *core);
void mrrGbLoad(MrrGb *core, const uint8_t *rom, size_t size);
void mrrGbReset(MrrGb *core);
MrrGbBoundary mrrGbStep(MrrGb *core, uint8_t keys);
const void *mrrGbMemory(MrrGb *core, MrrGbRegion region, size_t *size, uint16_t *bank);
size_t mrrGbBatterySize(MrrGb *core);
bool mrrGbExportBattery(MrrGb *core, uint8_t *buffer, size_t size);
void mrrGbImportBattery(MrrGb *core, const uint8_t *buffer, size_t size);
/* Public upstream serialization only. Never call during GB_run_frame/callbacks. */
size_t mrrGbStateSize(MrrGb *core);
bool mrrGbSaveState(MrrGb *core, uint8_t *buffer, size_t size);
bool mrrGbLoadState(MrrGb *core, const uint8_t *buffer, size_t size);

#ifdef __cplusplus
}
#endif
