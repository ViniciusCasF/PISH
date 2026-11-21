"""Gera as fontes da tela (firmware/components/display/fonts.c).

Uso (no computador, com o Pillow instalado):
    python make_fonts.py <pasta com DejaVuSans.ttf e DejaVuSans-Bold.ttf>

Cada letra vira um bitmap de 4 bits por pixel (16 tons, para as bordas ficarem
suaves). Entram os caracteres do ASCII, os acentos do português (Latin-1,
U+00A0 a U+00FF) e as reticências (U+2026), usadas para cortar nomes longos.
"""

import os
import sys

from PIL import Image, ImageDraw, ImageFont

FONTS = [
    # nome no C, arquivo, tamanho em pixels
    ("display_font_small", "DejaVuSans.ttf", 16),
    ("display_font_medium", "DejaVuSans-Bold.ttf", 22),
    ("display_font_large", "DejaVuSans-Bold.ttf", 34),
]
CHARS = list(range(0x20, 0x7F)) + list(range(0xA0, 0x100)) + [0x2026]

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "components", "display", "fonts.c")


def render(font, code):
    ch = chr(code)
    x0, y0, x1, y1 = font.getbbox(ch, anchor="la")
    advance = round(font.getlength(ch))
    w, h = max(0, x1 - x0), max(0, y1 - y0)
    rows = []
    if w > 0 and h > 0:
        img = Image.new("L", (w, h), 0)
        ImageDraw.Draw(img).text((-x0, -y0), ch, font=font, fill=255, anchor="la")
        px = img.load()
        for y in range(h):
            row = []
            for x in range(0, w, 2):
                a = (px[x, y] + 8) // 17
                b = (px[x + 1, y] + 8) // 17 if x + 1 < w else 0
                row.append((a << 4) | b)
            rows.append(row)
    return {"code": code, "w": w, "h": h, "x": x0, "y": y0, "adv": advance, "data": [b for r in rows for b in r]}


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(1)
    out = [
        "// Gerado por firmware/tools/make_fonts.py. Não edite à mão.",
        "//",
        "// Letras rasterizadas da fonte DejaVu Sans (https://dejavu-fonts.github.io/).",
        "// Copyright (c) 2003 by Bitstream, Inc. All Rights Reserved. Bitstream Vera",
        "// is a trademark of Bitstream, Inc. DejaVu changes are in public domain.",
        "// Licença: veja fonts_LICENSE.txt, nesta pasta.",
        "",
        '#include "display_font.h"',
        "",
    ]
    total = 0
    for name, file, size in FONTS:
        font = ImageFont.truetype(os.path.join(sys.argv[1], file), size)
        ascent, descent = font.getmetrics()
        glyphs = [render(font, c) for c in CHARS]
        data = []
        out.append(f"static const uint8_t {name}_bitmap[] = {{")
        for g in glyphs:
            g["offset"] = len(data)
            data.extend(g["data"])
        for i in range(0, len(data), 20):
            out.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 20]) + ",")
        out.append("};")
        out.append("")
        out.append(f"static const display_glyph_t {name}_glyphs[] = {{")
        for g in glyphs:
            out.append(f"    {{0x{g['code']:04x}, {g['w']}, {g['h']}, {g['x']}, {g['y']}, {g['adv']}, {g['offset']}}},")
        out.append("};")
        out.append("")
        out.append(f"const display_font_t {name} = {{")
        out.append(f"    .line_height = {ascent + descent},")
        out.append(f"    .count = {len(glyphs)},")
        out.append(f"    .glyphs = {name}_glyphs,")
        out.append(f"    .bitmap = {name}_bitmap,")
        out.append("};")
        out.append("")
        total += len(data) + len(glyphs) * 12
        print(f"{name}: {file} {size} px, linha de {ascent + descent} px, {len(data)} bytes de desenho")
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    print(f"Total: cerca de {total // 1024} KB na memória flash. Gravado em {os.path.normpath(OUT)}")


if __name__ == "__main__":
    main()
