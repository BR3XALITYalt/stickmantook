#!/usr/bin/env python3
"""Extract the original Classic character poses and level art as compact LVGL images."""
from __future__ import annotations

import argparse
from pathlib import Path
from PIL import Image
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "images"

# TexturePacker frames from bundle.js. The six poses match the original game's
# Classic skin state map: spawn=6, hooked0=5, hooked1=1, hooked2=0, ball=13, victory=8.
PLAYER_FRAMES = [
    ("SPAWN",      (1, 272, 136, 267)),
    ("HOOKED0",    (1, 785, 169, 233)),
    ("HOOKED1",    (363, 449, 174, 188)),
    ("HOOKED2",    (301, 723, 180, 190)),
    ("BALL",       (483, 781, 134, 134)),
    ("VICTORY",    (272, 226, 107, 221)),
]


def load_rgba(name: str) -> Image.Image:
    path = ASSETS / name
    if not path.is_file():
        raise FileNotFoundError(f"Missing original asset: {path}")
    with Image.open(path) as source:
        return source.convert("RGBA")


def fit_canvas(image: Image.Image, width: int, height: int, margin: int = 1) -> Image.Image:
    bounds = image.getchannel("A").getbbox()
    if bounds is None:
        raise ValueError("Sprite has no visible pixels")
    image = image.crop(bounds)
    image.thumbnail((width - margin * 2, height - margin * 2), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    canvas.alpha_composite(image, ((width - image.width) // 2, (height - image.height) // 2))
    return canvas


def encode_indexed4(image: Image.Image) -> bytes:
    """LVGL INDEXED_4BIT: opaque 15-colour palette plus transparent index zero."""
    rgba = np.asarray(image.convert("RGBA"), dtype=np.uint8)
    alpha = rgba[:, :, 3]
    visible = alpha >= 128
    if not visible.any():
        raise ValueError("Sprite has no opaque pixels")
    rgb_pixels = rgba[:, :, :3].copy()
    rgb_pixels[~visible] = rgba[visible][0, :3]
    rgb = Image.fromarray(rgb_pixels, "RGB")
    quantized = rgb.quantize(colors=15, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    palette = quantized.getpalette()[:45]
    palette_bytes = bytearray(64)
    for index in range(15):
        r, g, b = palette[index * 3:index * 3 + 3]
        base = (index + 1) * 4
        palette_bytes[base:base + 4] = bytes((b, g, r, 255))
    indices = np.asarray(quantized, dtype=np.uint8).copy()
    indices[visible] += 1
    indices[~visible] = 0
    height, width = indices.shape
    stride = (width + 1) // 2
    pixels = bytearray(height * stride)
    for y in range(height):
        for x in range(width):
            value = int(indices[y, x])
            pixels[y * stride + x // 2] |= value << (4 if x % 2 == 0 else 0)
    return bytes(palette_bytes) + bytes(pixels)


def format_array(name: str, payload: bytes) -> str:
    rows = []
    for offset in range(0, len(payload), 12):
        rows.append("    " + ", ".join(f"0x{b:02x}" for b in payload[offset:offset + 12]) + ",")
    return f"static const u8 {name}_DATA[] __attribute__((aligned(4))) = {{\n" + "\n".join(rows) + "\n};\n"


def main(output: Path) -> None:
    atlas = load_rgba("3e903b257d861f09cba9b42a601309c2-CHAR_Classic.png")
    if atlas.size != (1024, 1024):
        raise ValueError(f"Unexpected Classic atlas size: {atlas.size}")
    images: list[tuple[str, Image.Image]] = []
    for pose, (x, y, w, h) in PLAYER_FRAMES:
        frame = atlas.crop((x, y, x + w, y + h))
        images.append((f"HOOKRUN_PLAYER_{pose}", fit_canvas(frame, 30, 40)))

    bumper_atlas = load_rgba("43373af2c85cc40390455124c8916b67-BumperLarge.png")
    # The original uses gotoAndStop(4), i.e. AN_Grap1_BumperLarge0005.
    bumper = bumper_atlas.crop((1, 442, 290, 510))
    images.append(("HOOKRUN_BUMPER", fit_canvas(bumper, 80, 20, margin=0)))

    finish_atlas = load_rgba("50a9bb3e272fc5be76bc8968f704e959-FinishPlatform.png")
    finish = finish_atlas.crop((1, 1, 402, 91))
    images.append(("HOOKRUN_FINISH", fit_canvas(finish, 84, 20, margin=0)))

    chunks = [
        "/* Generated compact LVGL 8 INDEXED_4BIT images. */",
        "#define HOOKRUN_HDR_I4(w, h) (9u | ((u32)(w) << 10) | ((u32)(h) << 21))",
        "",
    ]
    total = 0
    for name, image in images:
        payload = encode_indexed4(image)
        chunks.append(format_array(name, payload))
        chunks.append(
            f"static const Icon {name}_IMAGE = {{ "
            f"HOOKRUN_HDR_I4({image.width}, {image.height}), "
            f"sizeof({name}_DATA), {name}_DATA, 0 }};\n"
        )
        total += len(payload)
        print(f"{name}: {image.width}x{image.height}, {len(payload)} bytes (4-bit indexed)")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text("\n".join(chunks), encoding="ascii")
    print(f"Wrote {output}: {total} image bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", default=str(ROOT / "fitport" / "generated_assets.h"))
    args = parser.parse_args()
    main(Path(args.output))
