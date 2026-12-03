"""Generate the shell's 30x30 icons in tinymenu's vertical page byte format."""
from pathlib import Path

SIZE = 30


def canvas():
    return [[0] * SIZE for _ in range(SIZE)]


def rect(pixels, x0, y0, x1, y1, value=1):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            pixels[y][x] = value


def line(pixels, x0, y0, x1, y1):
    steps = max(abs(x1 - x0), abs(y1 - y0))
    for i in range(steps + 1):
        x = round(x0 + (x1 - x0) * i / max(steps, 1))
        y = round(y0 + (y1 - y0) * i / max(steps, 1))
        rect(pixels, x, y, x + 1, y + 1)


def box(pixels, x0, y0, x1, y1):
    rect(pixels, x0, y0, x1, y1)
    rect(pixels, x0 + 2, y0 + 2, x1 - 2, y1 - 2, 0)


def tile():
    pixels = canvas()
    # Rounded outline shared by the app icons.
    for y in range(SIZE):
        for x in range(SIZE):
            dx = max(5 - x, 0, x - 24)
            dy = max(5 - y, 0, y - 24)
            outer = dx * dx + dy * dy <= 25
            ix = max(5 - x, 0, x - 24)
            iy = max(5 - y, 0, y - 24)
            inner = 2 <= x <= 27 and 2 <= y <= 27 and ix * ix + iy * iy <= 9
            pixels[y][x] = int(outer and not inner)
    return pixels


def mqtt():
    pixels = tile()
    # A central broker connects a publisher and two subscribers.
    rect(pixels, 14, 8, 15, 11)
    rect(pixels, 14, 18, 15, 21)
    rect(pixels, 6, 20, 23, 21)
    box(pixels, 11, 11, 18, 18)
    rect(pixels, 12, 5, 17, 8)
    rect(pixels, 4, 20, 9, 24)
    rect(pixels, 20, 20, 25, 24)
    return pixels


def kimi():
    pixels = tile()
    # Three quota bars, increasing from left to right.
    for x, top in [(7, 17), (13, 12), (19, 7)]:
        box(pixels, x, top, x + 4, 23)
    return pixels


def codex():
    pixels = tile()
    # Terminal prompt above a usage bar.
    line(pixels, 7, 8, 12, 13)
    line(pixels, 12, 13, 7, 18)
    rect(pixels, 15, 17, 22, 18)
    box(pixels, 6, 22, 23, 25)
    rect(pixels, 8, 23, 16, 24)
    return pixels


def obd():
    pixels = tile()
    for y in range(6, 23):
        for x in range(5, 25):
            distance = (x - 14.5) ** 2 + (y - 17) ** 2
            if 56 <= distance <= 93:
                pixels[y][x] = 1
    line(pixels, 14, 17, 19, 11)
    rect(pixels, 13, 16, 16, 19)
    rect(pixels, 10, 22, 19, 23)
    return pixels


def morse():
    pixels = tile()
    # Dot/dash above a straight telegraph key and its base.
    rect(pixels, 6, 6, 8, 8)
    rect(pixels, 12, 6, 18, 8)
    rect(pixels, 6, 23, 23, 24)
    rect(pixels, 12, 17, 15, 22)
    line(pixels, 7, 17, 21, 12)
    rect(pixels, 19, 10, 23, 12)
    rect(pixels, 7, 20, 9, 22)
    return pixels


def games():
    pixels = tile()
    # Gamepad silhouette, D-pad and two action buttons.
    outline = [(9, 10), (20, 10), (23, 13), (25, 22), (23, 24),
               (20, 24), (17, 20), (12, 20), (9, 24), (6, 24),
               (4, 22), (6, 13), (9, 10)]
    for start, end in zip(outline, outline[1:]):
        line(pixels, *start, *end)
    rect(pixels, 9, 13, 10, 18)
    rect(pixels, 7, 15, 12, 16)
    rect(pixels, 19, 13, 21, 15)
    rect(pixels, 21, 17, 23, 19)
    return pixels


def snake():
    pixels = tile()
    # A bent snake with a square head and a separate food pellet.
    rect(pixels, 6, 7, 20, 10)
    rect(pixels, 6, 7, 9, 22)
    rect(pixels, 6, 19, 20, 22)
    rect(pixels, 17, 14, 20, 22)
    rect(pixels, 16, 12, 23, 17)
    rect(pixels, 21, 13, 22, 14, 0)
    rect(pixels, 23, 6, 25, 8)
    return pixels


def twenty48():
    pixels = tile()
    digits = ['111001111100111', '111101101101111',
              '101101111001001', '111101111101111']
    for (x, y), digit in zip([(5, 5), (16, 5), (5, 16), (16, 16)], digits):
        box(pixels, x, y, x + 8, y + 8)
        for row in range(5):
            for col in range(3):
                if digit[row * 3 + col] == '1':
                    pixels[y + 2 + row][x + 3 + col] = 1
    return pixels


def timer():
    pixels = tile()
    rect(pixels, 7, 5, 22, 6)
    rect(pixels, 7, 23, 22, 24)
    line(pixels, 8, 7, 20, 21)
    line(pixels, 20, 7, 8, 21)
    rect(pixels, 9, 9, 20, 10)
    rect(pixels, 12, 11, 17, 12)
    rect(pixels, 14, 16, 15, 18)
    rect(pixels, 11, 21, 18, 22)
    return pixels


def files():
    pixels = tile()
    # Folder tab and an open front cover.
    rect(pixels, 5, 8, 12, 10)
    rect(pixels, 5, 10, 23, 12)
    rect(pixels, 5, 11, 6, 23)
    rect(pixels, 5, 22, 23, 23)
    rect(pixels, 22, 11, 23, 13)
    line(pixels, 8, 14, 24, 14)
    line(pixels, 8, 14, 6, 22)
    line(pixels, 24, 14, 22, 22)
    return pixels


def stopwatch():
    pixels = tile()
    rect(pixels, 12, 4, 17, 5)
    rect(pixels, 14, 6, 15, 8)
    line(pixels, 21, 7, 23, 9)
    for y in range(8, 27):
        for x in range(5, 25):
            distance = (x - 14.5) ** 2 + (y - 17) ** 2
            if 49 <= distance <= 81:
                pixels[y][x] = 1
    line(pixels, 14, 11, 14, 17)
    line(pixels, 14, 17, 18, 17)
    return pixels


def encode(pixels):
    return [sum(pixels[y][x] << (y % 8)
                for y in range(page * 8, min(page * 8 + 8, SIZE)))
            for page in range((SIZE + 7) // 8) for x in range(SIZE)]


if __name__ == '__main__':
    output = ['#pragma once', '#include <tinymenu.h>',
              '/* Generated by scripts/generate_icons.py; 30x30, vertical page bytes. */']
    for name, draw in [('mqtt', mqtt), ('morse', morse), ('games', games),
                       ('snake', snake), ('twenty48', twenty48), ('timer', timer),
                       ('stopwatch', stopwatch), ('files', files), ('kimi', kimi), ('codex', codex),
                       ('obd', obd)]:
        data = encode(draw())
        output.append(f'static const tm_icon {name}_icon = {{')
        for start in range(0, len(data), 15):
            output.append('    ' + ', '.join(f'0x{v:02X}' for v in data[start:start + 15]) + ',')
        output.append('};')
    target = Path(__file__).resolve().parents[1] / 'src/ui/custom_icons.h'
    target.write_text('\n'.join(output) + '\n')
