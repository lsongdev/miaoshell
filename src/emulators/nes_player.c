#include "nes_player.h"
#include "nes_image.h"
#include <nes/nes.h>
#include <palettes.h>
#include <stdio.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

static nes_player_t *owner;

static void *bulk_alloc(size_t size)
{
#ifdef ESP_PLATFORM
    void *p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) return p;
    /* Preserve space for cartridge RAM, filesystem, UI and task stacks. */
    if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < size + 48 * 1024)
        return NULL;
#endif
    return malloc(size);
}

const char *nes_player_load(nes_player_t *p, const char *path)
{
    if (!p || !path) return "Invalid ROM path";
    if (owner && owner != p) return "NES already running";
    nes_player_close(p);
    FILE *fp = fopen(path, "rb");
    if (!fp) return "Cannot open ROM";
    const char *error = "Cannot read ROM";
    uint8_t header[16];
    nes_image_t info;
    if (fseek(fp, 0, SEEK_END)) goto done;
    long length = ftell(fp);
    if (length < 16 || fseek(fp, 0, SEEK_SET)) { error = "Invalid ROM size"; goto done; }
    if (fread(header, 1, 16, fp) != 16) goto done;
    error = nes_image_parse(header, (size_t)length, &info);
    if (error) goto done;
    p->image = bulk_alloc((size_t)length);
    if (!p->image) { error = "Not enough ROM memory"; goto done; }
    memcpy(p->image, header, 16);
    if (fread(p->image + 16, 1, (size_t)length - 16, fp) != (size_t)length - 16) {
        error = "SD ROM read failed";
        goto done;
    }
    /* Preallocate framebuffer before entering the single-instance core. */
    p->video = bulk_alloc(NES_SCREEN_PITCH * NES_SCREEN_HEIGHT);
    if (!p->video) { error = "Not enough video memory"; goto done; }
    memset(p->video, 0, NES_SCREEN_PITCH * NES_SCREEN_HEIGHT);
    owner = p;
    if (!nes_init(SYS_DETECT, 8000, false, NULL)) { error = "NES init failed"; goto done; }
    rom_t *cart = rom_loadmem(p->image, (size_t)length);
    if (!cart) { error = "Not enough cartridge RAM"; goto done; }
    if (nes_insertcart(cart)) { error = "Cartridge init failed"; goto done; }
    if (info.trainer) memcpy(cart->prg_ram + 0x1000, p->image + 16, 512);
    nes_setvidbuf(p->video);
    p->refresh_rate = nes_getptr()->refresh_rate;
    for (int i = 0; i < 64; ++i) {
        const uint8_t *rgb = &nes_palettes[0][i * 3];
        p->palette[i] = ((rgb[0] >> 3) << 11) | ((rgb[1] >> 2) << 5) | (rgb[2] >> 3);
    }
    p->loaded = true;
    error = NULL;
done:
    if (fclose(fp) && !error) error = "SD close failed";
    if (error) nes_player_close(p);
    return error;
}

void nes_player_close(nes_player_t *p)
{
    if (!p) return;
    if (owner == p) {
        nes_shutdown();
        owner = NULL;
    }
    free(p->video);
    free(p->image);
    memset(p, 0, sizeof(*p));
}

void nes_player_frame(nes_player_t *p, uint8_t buttons, bool draw)
{
    if (owner != p || !p->loaded) return;
    nf_input_update(0, buttons);
    nes_emulate(draw);
}

void nes_player_row(const nes_player_t *p, int y, uint16_t row[160])
{
    memset(row, 0, 160 * sizeof(*row));
    if (!p->loaded || y < 0 || y >= 128) return;
    const uint8_t *src = p->video + (y * 240 / 128) * NES_SCREEN_PITCH + NES_SCREEN_OVERDRAW;
    for (int x = 0; x < 136; ++x)
        row[x + 12] = p->palette[src[x * 256 / 136] & 63];
}
