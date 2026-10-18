/* Runs the real CPU/PPU/APU/mapper core on a tiny original test program.
   No copyrighted game ROM is needed or distributed. */
#undef malloc
#undef calloc
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "emulators/nes_image.h"
#include "emulators/nes_player.h"
#include <nes/nes.h>

static int allocations_left = -1;
void *nes_test_malloc(size_t size)
{
    if (allocations_left == 0) return NULL;
    if (allocations_left > 0) --allocations_left;
    return malloc(size);
}
void *nes_test_calloc(size_t count, size_t size)
{
    if (allocations_left == 0) return NULL;
    if (allocations_left > 0) --allocations_left;
    return calloc(count, size);
}

static void write_rom(const char *path, const uint8_t *data, size_t size)
{
    FILE *fp = fopen(path, "wb");
    assert(fp);
    assert(fwrite(data, 1, size, fp) == size);
    assert(fclose(fp) == 0);
}

int main(void)
{
    const size_t size = 16 + 16384 + 8192;
    uint8_t *rom = calloc(1, size);
    assert(rom);
    memcpy(rom, "NES\x1a\x01\x01", 6);
    /* SEI; CLD; LDX #$FF; TXS; write PPU universal background color $21.
       Loop latches joypad and copies its A state into zero page $10. */
    const uint8_t program[] = {
        0x78, 0xd8, 0xa2, 0xff, 0x9a,
        0xa9, 0x00, 0x8d, 0x00, 0x20, 0x8d, 0x01, 0x20,
        0xa9, 0x3f, 0x8d, 0x06, 0x20,
        0xa9, 0x00, 0x8d, 0x06, 0x20,
        0xa9, 0x21, 0x8d, 0x07, 0x20,
        0xa9, 0x01, 0x8d, 0x16, 0x40,
        0xa9, 0x00, 0x8d, 0x16, 0x40,
        0xad, 0x16, 0x40, 0x29, 0x01, 0x85, 0x10,
        0x4c, 0x1c, 0x80,
    };
    memcpy(rom + 16, program, sizeof(program));
    for (int i = 0; i < 3; ++i) {
        rom[16 + 0x3ffa + i * 2] = 0;
        rom[16 + 0x3ffb + i * 2] = 0x80;
    }
    nes_image_t info;
    assert(!nes_image_parse(rom, size, &info));
    assert(info.mapper == 0 && info.prg_size == 16384 && info.chr_size == 8192);
    assert(nes_image_parse(rom, size - 1, &info));
    assert(nes_image_parse(rom, size + 1, &info));
    rom[7] = 8; assert(nes_image_parse(rom, size, &info)); rom[7] = 0;
    rom[6] = 0xf0; assert(nes_image_parse(rom, size, &info)); rom[6] = 0;
    rom[4] = 0; assert(nes_image_parse(rom, size, &info)); rom[4] = 1;
    rom[10] = 1; assert(nes_image_parse(rom, size, &info)); rom[10] = 0;
    rom[8] = 2; assert(nes_image_parse(rom, size, &info)); rom[8] = 0;

    char path[] = "/tmp/xiaomiao-nes-XXXXXX";
    int fd = mkstemp(path); assert(fd >= 0); close(fd);
    write_rom(path, rom, size);
    nes_player_t p = {0}, other = {0};
    /* Exercise each allocation failure, including partial core init, then
       immediately reload to catch dangling global core pointers. */
    bool reached_success = false;
    for (int i = 0; i < 12; ++i) {
        allocations_left = i;
        const char *failure = nes_player_load(&p, path);
        allocations_left = -1;
        if (failure) assert(!p.loaded && !p.video && !p.image);
        else reached_success = true;
        nes_player_close(&p);
        assert(!nes_player_load(&p, path));
        nes_player_close(&p);
    }
    assert(reached_success);
    for (int i = 0; i < 20; ++i) {
        assert(!nes_player_load(&p, path));
        assert(p.loaded && p.refresh_rate == 60);
        assert(nes_player_load(&other, path));
        for (int j = 0; j < 3; ++j) nes_player_frame(&p, NES_KEY_A, true);
        assert(mem_getbyte(0x10) == 1);
        assert(p.video[64 * NES_VIDEO_WIDTH + NES_VIDEO_WIDTH / 2] == 0x21);
        nes_player_frame(&p, NES_KEY_B, false);
        assert(mem_getbyte(0x10) == 0);
        uint16_t row[160];
        nes_player_row(&p, 64, row);
        assert(row[0] == 0 && row[159] == 0 && row[80] == p.palette[0x21]);
        nf_input_write(0x4016, 1); nf_input_write(0x4016, 0);
        for (int j = 0; j < 100; ++j) nf_input_read(0x4016);
        assert((nf_input_read(0x4016) & 1) == 1);
        nes_player_close(&p); nes_player_close(&p);
    }
    rom[9] = 1; write_rom(path, rom, size);
    assert(!nes_player_load(&p, path)); assert(p.refresh_rate == 50);
    nes_player_frame(&p, 0, true); nes_player_close(&p); rom[9] = 0;
    write_rom(path, rom, size - 1);
    assert(nes_player_load(&p, path) && !p.loaded);
    /* CHR-RAM/trainer allocation and reset order. */
    free(rom);
    const size_t trained_size = 16 + 512 + 16384;
    rom = calloc(1, trained_size); assert(rom);
    memcpy(rom, "NES\x1a\x01\x00\x04", 7);
    memset(rom + 16, 0x5a, 512);
    memcpy(rom + 528, program, sizeof(program));
    rom[528 + 0x3ffc] = 0; rom[528 + 0x3ffd] = 0x80;
    write_rom(path, rom, trained_size);
    assert(!nes_player_load(&p, path));
    assert(mem_getbyte(0x7000) == 0x5a && mem_getbyte(0x71ff) == 0x5a);
    nes_player_close(&p);
    free(rom);
    /* Smoke-test each included mapper with a valid reset program in every
       PRG bank. This checks basic banking/init, not commercial-game accuracy. */
    static const int mappers[] = {0, 1, 2, 3, 4, 7};
    for (size_t m = 0; m < sizeof(mappers) / sizeof(mappers[0]); ++m) {
        int mapper = mappers[m];
        bool chr_ram = mapper == 2 || mapper == 7;
        size_t banked_size = 16 + 32768 + (chr_ram ? 0 : 8192);
        rom = calloc(1, banked_size); assert(rom);
        memcpy(rom, "NES\x1a\x02", 5);
        rom[5] = chr_ram ? 0 : 1; rom[6] = (uint8_t)(mapper << 4);
        for (int bank = 0; bank < 2; ++bank) {
            uint8_t *prg = rom + 16 + bank * 16384;
            memcpy(prg, program, sizeof(program));
            for (int vector = 0; vector < 3; ++vector) {
                prg[0x3ffa + vector * 2] = 0;
                prg[0x3ffb + vector * 2] = 0x80;
            }
        }
        write_rom(path, rom, banked_size);
        assert(!nes_player_load(&p, path));
        nes_player_frame(&p, NES_KEY_A, true);
        nes_player_frame(&p, NES_KEY_A, true);
        assert(mem_getbyte(0x10) == 1);
        nes_player_close(&p); free(rom);
    }
    unlink(path);
    puts("NES header, allocation recovery, CPU/PPU, joypad, trainer and reload tests passed");
}
