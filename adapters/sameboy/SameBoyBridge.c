#include "SameBoyBridge.h"
#include <sameboy/gb.h>
#include <stdlib.h>

struct MrrGb {
    GB_gameboy_t *gb;
    const uint8_t *boot;
    size_t bootSize;
    MrrGbAudio audio;
    void *user;
    MrrGbBoundary boundary;
    uint8_t graphicsMode;
    bool running;
};

static MrrGb *context(GB_gameboy_t *gb)
{
    return GB_get_user_data(gb);
}

static void loadBoot(GB_gameboy_t *gb, GB_boot_rom_t type)
{
    (void)type;
    const MrrGb *core = context(gb);
    GB_load_boot_rom_from_buffer(gb, core->boot, core->bootSize);
}

static uint32_t rgba(GB_gameboy_t *gb, uint8_t r, uint8_t g, uint8_t b)
{
    (void)gb;
    return 0xff000000U | ((uint32_t)b << 16) | ((uint32_t)g << 8) | r;
}

static void onVBlank(GB_gameboy_t *gb, GB_vblank_type_t type)
{
    MrrGb *core = context(gb);
    switch (type) {
        case GB_VBLANK_TYPE_NORMAL_FRAME: core->boundary = MRR_GB_RENDERED; break;
        case GB_VBLANK_TYPE_REPEAT: core->boundary = MRR_GB_REPEAT; break;
        default: core->boundary = MRR_GB_BLANK; break;
    }
}

static void onSample(GB_gameboy_t *gb, GB_sample_t *sample)
{
    const MrrGb *core = context(gb);
    core->audio(core->user, sample->left, sample->right);
}

MrrGb *mrrGbCreate(bool color, const uint8_t *boot, size_t bootSize, uint32_t *framebuffer,
                  unsigned audioRate, MrrGbAudio audio, void *user)
{
    MrrGb *core = calloc(1, sizeof(*core));
    if (!core) return NULL;
    core->gb = GB_alloc();
    if (!core->gb) {
        free(core);
        return NULL;
    }
    core->boot = boot;
    core->bootSize = bootSize;
    core->audio = audio;
    core->user = user;
    GB_init(core->gb, color ? GB_MODEL_CGB_E : GB_MODEL_DMG_B);
    GB_set_user_data(core->gb, core);
    GB_set_boot_rom_load_callback(core->gb, loadBoot);
    GB_set_border_mode(core->gb, GB_BORDER_NEVER);
    GB_set_rgb_encode_callback(core->gb, rgba);
    GB_set_pixels_output(core->gb, framebuffer);
    GB_set_vblank_callback(core->gb, onVBlank);
    GB_set_sample_rate(core->gb, audioRate);
    GB_apu_set_sample_callback(core->gb, onSample);
    return core;
}

void mrrGbDestroy(MrrGb *core)
{
    if (!core) return;
    GB_dealloc(core->gb);
    free(core);
}

void mrrGbLoad(MrrGb *core, const uint8_t *rom, size_t size)
{
    GB_load_rom_from_buffer(core->gb, rom, size);
}

void mrrGbReset(MrrGb *core)
{
    GB_reset(core->gb);
    GB_set_key_mask(core->gb, 0);
}

MrrGbBoundary mrrGbStep(MrrGb *core, uint8_t keys)
{
    const unsigned mask =
        ((keys & 1) ? GB_KEY_RIGHT_MASK : 0) | ((keys & 2) ? GB_KEY_LEFT_MASK : 0) |
        ((keys & 4) ? GB_KEY_UP_MASK : 0) | ((keys & 8) ? GB_KEY_DOWN_MASK : 0) |
        ((keys & 16) ? GB_KEY_A_MASK : 0) | ((keys & 32) ? GB_KEY_B_MASK : 0) |
        ((keys & 64) ? GB_KEY_SELECT_MASK : 0) | ((keys & 128) ? GB_KEY_START_MASK : 0);
    GB_set_key_mask(core->gb, (GB_key_mask_t)mask);
    core->boundary = MRR_GB_UNAVAILABLE;
    core->running = true;
    GB_run_frame(core->gb);
    core->running = false;
    return core->boundary;
}

const void *mrrGbMemory(MrrGb *core, MrrGbRegion region, size_t *size, uint16_t *bank)
{
    if (region == MRR_GB_GRAPHICS_MODE) {
        /* Public read-only API; this is an adapter-owned snapshot byte. */
        core->graphicsMode = GB_is_cgb_in_cgb_mode(core->gb) ? 1 : 0;
        *size = 1;
        *bank = 0;
        return &core->graphicsMode;
    }
    static const GB_direct_access_t regions[] = {
        GB_DIRECT_ACCESS_RAM, GB_DIRECT_ACCESS_HRAM, GB_DIRECT_ACCESS_VRAM, GB_DIRECT_ACCESS_OAM,
        GB_DIRECT_ACCESS_IO, GB_DIRECT_ACCESS_IE, GB_DIRECT_ACCESS_CART_RAM, GB_DIRECT_ACCESS_BGP, GB_DIRECT_ACCESS_OBP
    };
    if ((unsigned)region >= sizeof(regions) / sizeof(*regions)) return NULL;
    return GB_get_direct_access(core->gb, regions[region], size, bank);
}

size_t mrrGbBatterySize(MrrGb *core)
{
    const int size = GB_save_battery_size(core->gb);
    return size > 0 ? (size_t)size : 0;
}

bool mrrGbExportBattery(MrrGb *core, uint8_t *buffer, size_t size)
{
    return GB_save_battery_to_buffer(core->gb, buffer, size) == 0;
}

void mrrGbImportBattery(MrrGb *core, const uint8_t *buffer, size_t size)
{
    GB_load_battery_from_buffer(core->gb, buffer, size);
}

size_t mrrGbStateSize(MrrGb *core)
{
    return core && !core->running ? GB_get_save_state_size(core->gb) : 0;
}
bool mrrGbSaveState(MrrGb *core, uint8_t *buffer, size_t size)
{
    if (!core || core->running || !buffer || size != GB_get_save_state_size(core->gb)) return false;
    GB_save_state_to_buffer(core->gb, buffer);
    return true;
}
bool mrrGbLoadState(MrrGb *core, const uint8_t *buffer, size_t size)
{
    if (!core || core->running || !buffer || size < 32 || size > 128 * 1024 * 1024) return false;
    GB_model_t model;
    if (GB_get_state_model_from_buffer(buffer, size, &model) != 0 || model != GB_get_model(core->gb)) return false;
    return GB_load_state_from_buffer(core->gb, buffer, size) == 0;
}
