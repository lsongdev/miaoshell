# Nofrendo core subset

Source: [ducalex/retro-go](https://github.com/ducalex/retro-go/tree/4ced120669750ca7228fd0414211430c1d923166/retro-core/components/nofrendo), commit `4ced120669750ca7228fd0414211430c1d923166` (2026-10-18 checkout).

Only the CPU, PPU, APU, memory, console, input, palettes and mappers 0/1/2/3/4/7 are included. There is no dependency on the Retro-Go runtime, launcher, ROM database, save-state system or bundled test ROMs. XiaoMiao's `src/emulators/nes_rom.c` supplies the memory loader. The `nes_player` adapter is the application's public boundary; the upstream core is single-instance.

The original copyright headers and `CREDITS` are preserved. Upstream supplies GPLv2 `COPYING`, while source headers specify GNU Library GPLv2. `COPYING.LGPL` preserves that license text, obtained from [arduino-nofrendo](https://github.com/moononournation/arduino-nofrendo/blob/7506ab5be2416357c279802e33d9d6e7a0b92c7e/COPYING.LGPL). Preserve these notices and source when redistributing; do not label this component as MIT/Apache.

Local changes:

- Stream PPU output through one 272-byte scanline and a context-aware line callback. The player retains only the 136×128 indexed image used by the LCD instead of a 272×240 native framebuffer; skipped frames still execute the PPU without changing the displayed image.

- Namespace `input_t` and `input_*` as `nf_input_t` and `nf_input_*` to avoid collisions with the shell's input module. This is a symbol ownership choice, not an upstream defect.
- Limit the mapper registry to the six included mappers. Remove the console's unused file-loader entry and ROM file/SRAM declarations; the application validates and owns the image buffer.
- Honor ESP-IDF's `IRAM_ATTR`; keep the standalone host fallback. Use PlatformIO's local library manifest and `-O3`.
- Check APU sample-buffer and dummy CPU-memory allocation failures before exposing a partially initialized core. `test/test_nes.c` injects failure at each allocation and immediately reloads.
- Read 16-bit CPU instruction operands as bytes. The upstream `PAGE_READWORD` cast to `uint16 *` reads odd addresses; the original test ROM in `test/test_nes.c` triggered UBSan's misaligned load at opcode `STA $4016`. Byte reads avoid alignment and aliasing assumptions.
- Saturate joypad reads at eight bits and return one afterward. Upstream's incrementing read index can eventually shift a 32-bit integer by 32 or more. Repeated serial reads are covered by the host test. Preserve the A-bit while the strobe is held, and clear strobe on reset.
- Wrap `mem_getword()` addresses to 16 bits; reading a word at `$FFFF` must not index the page table at `$10000`. Initialize dummy memory deterministically and make the GCC diagnostic pragma compatible with Clang.

These are local portability/robustness fixes. No upstream repository was modified. The host tests establish basic core behavior; they do not establish compatibility with all commercial games or frame rate on the handheld.
