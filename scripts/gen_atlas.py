"""Packs assets/particles/*.png into a power-of-two RGBA8 atlas embedded in src/core/AtlasData.h.

Uses only the Python standard library (struct + zlib) so no external packages are needed.
"""
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC_DIR = ROOT / "assets" / "particles"
OUT_HEADER = ROOT / "src" / "core" / "AtlasData.h"

ATLAS_W = 256
ATLAS_H = 128
CELL_STRIDE = 20  # 16px max sprite + 2px transparent border on each side
COLS = ATLAS_W // CELL_STRIDE  # 12 cols x 6 rows = 72 slots

# Fixed sprite ordering matching SpriteId enum in Atlas.h
SPRITES = [
    ("Empty", "empty.png"),
    ("Sparkle0", "sparkle_0.png"),
    ("Sparkle1", "sparkle_1.png"),
    ("Sparkle2", "sparkle_2.png"),
    ("Sparkle3", "sparkle_3.png"),
    ("Sparkle4", "sparkle_4.png"),
    ("Sparkle5", "sparkle_5.png"),
    ("Soul0", "soul_0.png"),
    ("Soul1", "soul_1.png"),
    ("Soul2", "soul_2.png"),
    ("Soul3", "soul_3.png"),
    ("Soul4", "soul_4.png"),
    ("Soul5", "soul_5.png"),
    ("Soul6", "soul_6.png"),
    ("Soul7", "soul_7.png"),
    ("Soul8", "soul_8.png"),
    ("Soul9", "soul_9.png"),
    ("Soul10", "soul_10.png"),
    ("Charge0", "charge_0.png"),
    ("Charge1", "charge_1.png"),
    ("Charge2", "charge_2.png"),
    ("Charge3", "charge_3.png"),
    ("WaterCircle0", "water_circle_0.png"),
    ("WaterCircle1", "water_circle_1.png"),
    ("WaterCircle2", "water_circle_2.png"),
    ("WaterCircle3", "water_circle_3.png"),
    ("WaterCircle4", "water_circle_4.png"),
    ("SmallSlime0", "small_slime_blob_0.png"),
    ("SmallSlime1", "small_slime_blob_1.png"),
    ("SmallSlime2", "small_slime_blob_2.png"),
    ("SmallSlime3", "small_slime_blob_3.png"),
    ("MediumSlime0", "medium_slime_blob_0.png"),
    ("MediumSlime1", "medium_slime_blob_1.png"),
    ("MediumSlime2", "medium_slime_blob_2.png"),
    ("MediumSlime3", "medium_slime_blob_3.png"),
    ("BigSlime0", "big_slime_blob_0.png"),
    ("BigSlime1", "big_slime_blob_1.png"),
    ("BigSlime2", "big_slime_blob_2.png"),
    ("BigSlime3", "big_slime_blob_3.png"),
    ("Bone", "bone.png"),
    ("WitherBone", "wither_bone.png"),
    ("Emerald", "emerald.png"),
    ("Feather", "feather.png"),
    ("ColdFeather", "cold_feather.png"),
    ("WarmFeather", "warm_feather.png"),
]


def decode_rgba_png(path: Path) -> tuple[int, int, bytes]:
    raw = path.read_bytes()
    if raw[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"Not a PNG: {path}")
    pos = 8
    w = h = bit_depth = color_type = 0
    idat = bytearray()
    while pos < len(raw):
        length = struct.unpack(">I", raw[pos : pos + 4])[0]
        ctype = raw[pos + 4 : pos + 8]
        data = raw[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            w, h, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", data)
            if bit_depth != 8 or color_type != 6 or interlace != 0:
                raise ValueError(f"Unsupported PNG format in {path}: depth={bit_depth} type={color_type} interlace={interlace}")
        elif ctype == b"IDAT":
            idat.extend(data)
        elif ctype == b"IEND":
            break
    decomp = zlib.decompress(bytes(idat))
    stride = w * 4
    out = bytearray(w * h * 4)
    in_pos = 0
    for y in range(h):
        ftype = decomp[in_pos]
        in_pos += 1
        row = bytearray(decomp[in_pos : in_pos + stride])
        in_pos += stride
        prev = out[(y - 1) * stride : y * stride] if y > 0 else bytes(stride)
        for i in range(stride):
            a = row[i - 4] if i >= 4 else 0
            b = prev[i]
            c = prev[i - 4] if i >= 4 else 0
            if ftype == 0:
                pass
            elif ftype == 1:
                row[i] = (row[i] + a) & 0xFF
            elif ftype == 2:
                row[i] = (row[i] + b) & 0xFF
            elif ftype == 3:
                row[i] = (row[i] + ((a + b) >> 1)) & 0xFF
            elif ftype == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                row[i] = (row[i] + pr) & 0xFF
            else:
                raise ValueError(f"Unknown filter {ftype} in {path}")
        out[y * stride : (y + 1) * stride] = row
    return w, h, bytes(out)


def main() -> None:
    atlas = bytearray(ATLAS_W * ATLAS_H * 4)
    rects = []
    for idx, (enum_name, filename) in enumerate(SPRITES):
        w, h, pixels = decode_rgba_png(SRC_DIR / filename)
        if w > 16 or h > 16:
            raise ValueError(f"Sprite {filename} too large: {w}x{h}")
        col = idx % COLS
        row = idx // COLS
        ox = col * CELL_STRIDE + 2
        oy = row * CELL_STRIDE + 2
        for y in range(h):
            dst_off = ((oy + y) * ATLAS_W + ox) * 4
            src_off = y * w * 4
            atlas[dst_off : dst_off + w * 4] = pixels[src_off : src_off + w * 4]
        u0 = (ox + 0.05) / ATLAS_W
        v0 = (oy + 0.05) / ATLAS_H
        u1 = (ox + w - 0.05) / ATLAS_W
        v1 = (oy + h - 0.05) / ATLAS_H
        rects.append((enum_name, ox, oy, w, h, u0, v0, u1, v1))

    # Store RLE or zlib-free raw bytes? 128KB raw is small, or pack per-sprite bytes?
    # Packing per-sprite raw RGBA bytes is only ~26 KB in C++ source and builds the 256x128 atlas at runtime in <0.1 ms!
    lines = [
        "// Auto-generated by scripts/gen_atlas.py from MIT-licensed Visuality particle textures.",
        "// Original textures: Copyright (c) 2021 Alexey Belyaev (MIT License).",
        "#pragma once",
        "",
        "#include <array>",
        "#include <cstdint>",
        "",
        "namespace visuality::atlas_data {",
        "",
        f"inline constexpr int kAtlasWidth  = {ATLAS_W};",
        f"inline constexpr int kAtlasHeight = {ATLAS_H};",
        f"inline constexpr int kSpriteCount = {len(SPRITES)};",
        "",
        "struct SpriteEntry {",
        "    int   x, y, w, h;",
        "    float u0, v0, u1, v1;",
        "    int   offset;",
        "};",
        "",
    ]
    packed = bytearray()
    entries = []
    for enum_name, ox, oy, w, h, u0, v0, u1, v1 in rects:
        off = len(packed)
        for y in range(h):
            row_off = ((oy + y) * ATLAS_W + ox) * 4
            packed.extend(atlas[row_off : row_off + w * 4])
        entries.append((enum_name, ox, oy, w, h, u0, v0, u1, v1, off))

    lines.append("inline constexpr std::array<SpriteEntry, kSpriteCount> kSprites = {{")
    for enum_name, ox, oy, w, h, u0, v0, u1, v1, off in entries:
        lines.append(
            f"    {{{ox}, {oy}, {w}, {h}, {u0:.7f}f, {v0:.7f}f, {u1:.7f}f, {v1:.7f}f, {off}}}, // {enum_name}"
        )
    lines.append("}};")
    lines.append("")
    lines.append(f"inline constexpr std::array<std::uint8_t, {len(packed)}> kSpritePixels = {{")
    for i in range(0, len(packed), 24):
        chunk = ", ".join(str(b) for b in packed[i : i + 24])
        lines.append(f"    {chunk},")
    lines.append("};")
    lines.append("")
    lines.append("} // namespace visuality::atlas_data")
    lines.append("")
    OUT_HEADER.write_text("\n".join(lines), encoding="utf-8")
    print(f"Generated {OUT_HEADER} ({len(SPRITES)} sprites, {len(packed)} raw RGBA bytes)")


if __name__ == "__main__":
    main()
