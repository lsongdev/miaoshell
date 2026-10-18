/* XiaoMiao memory-loader adapter for the vendored Nofrendo core.
   The player owns the image; the core owns only cartridge RAM. */
#include <nes/nes.h>
#include "nes_image.h"

static rom_t cart;

rom_t *rom_loadmem(uint8 *data, size_t size)
{
    nes_image_t info;
    if (nes_image_parse(data, size, &info)) return NULL;
    rom_free();
    cart = (rom_t){
        .type = ROM_TYPE_INES, .mapper_number = info.mapper,
        .system = info.pal ? SYS_NES_PAL : SYS_NES_NTSC,
        .mirroring = info.four_screen ? PPU_MIRROR_FOUR :
            info.vertical ? PPU_MIRROR_VERT : PPU_MIRROR_HORI,
        .data_ptr = data, .data_len = size,
        .prg_rom = data + info.offset,
        .chr_rom = info.chr_size ? data + info.offset + info.prg_size : NULL,
        .prg_rom_banks = info.prg_size / ROM_PRG_BANK_SIZE,
        .chr_rom_banks = info.chr_size / ROM_CHR_BANK_SIZE,
        .prg_ram_banks = 1, .chr_ram_banks = info.chr_size ? 0 : 1,
        .trainer = info.trainer ? data + 16 : NULL,
        .battery = info.battery, .vertical = info.vertical, .fourscreen = info.four_screen,
    };
    cart.prg_ram = calloc(1, ROM_PRG_BANK_SIZE);
    if (!info.chr_size) cart.chr_ram = calloc(1, ROM_CHR_BANK_SIZE);
    if (!cart.prg_ram || (!info.chr_size && !cart.chr_ram)) {
        rom_free();
        return NULL;
    }
    return &cart;
}

void rom_free(void)
{
    free(cart.prg_ram);
    free(cart.chr_ram);
    memset(&cart, 0, sizeof(cart));
}
