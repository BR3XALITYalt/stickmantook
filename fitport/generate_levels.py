#!/usr/bin/env python3
"""Extract the original Stickman Hook start/middle/finish pools for Project Velcro."""
from __future__ import annotations

import argparse
import math
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUNDLE = ROOT / "bundle.js"
HEIGHT = 402

CONTEXTS = {"START": 175, "MIDDLE": 207, "FINISH": 251}


def skip_quoted(source: str, offset: int, quote: str) -> int:
    offset += 1
    while offset < len(source):
        if source[offset] == "\\":
            offset += 2
            continue
        if source[offset] == quote:
            return offset + 1
        offset += 1
    return offset


def skip_comment(source: str, offset: int) -> int:
    if source.startswith("//", offset):
        end = source.find("\n", offset + 2)
        return len(source) if end < 0 else end + 1
    if source.startswith("/*", offset):
        end = source.find("*/", offset + 2)
        return len(source) if end < 0 else end + 2
    return offset


def webpack_module(source: str, module_id: int) -> str:
    marker = source.find("}([")
    if marker < 0:
        raise ValueError("Could not locate webpack module table")
    offset = marker + 3
    current = 0
    while offset < len(source):
        while offset < len(source) and (source[offset].isspace() or source[offset] == ","):
            offset += 1
        if not source.startswith("function", offset):
            break
        body = source.find("{", offset)
        if body < 0:
            break
        depth = 1
        cursor = body + 1
        while cursor < len(source) and depth:
            char = source[cursor]
            if char in ("'", '"', chr(96)):
                cursor = skip_quoted(source, cursor, char)
                continue
            if char == "/" and cursor + 1 < len(source) and source[cursor + 1] in ("*", "/"):
                cursor = skip_comment(source, cursor)
                continue
            if char == "{":
                depth += 1
            elif char == "}":
                depth -= 1
            cursor += 1
        if current == module_id:
            return source[offset:cursor]
        current += 1
        offset = cursor
    raise ValueError(f"Webpack module {module_id} was not found")


def context_entries(source: str, context_id: int) -> list[tuple[str, int]]:
    module = webpack_module(source, context_id)
    pattern = re.compile(r'"\./([^"]+\.json)"\s*:\s*(\d+)')
    entries = [(match.group(1), int(match.group(2))) for match in pattern.finditer(module)]
    if not entries:
        raise ValueError(f"Webpack context {context_id} contained no JSON entries")
    # Webpack emits keys in filename order. The game uses keys().map() directly,
    # without calling sort().
    return entries


def array_text(module: str, name: str) -> str:
    match = re.search(rf"\b{name}\s*:\s*\[", module)
    if not match:
        return ""
    opening = module.find("[", match.start())
    depth = 1
    cursor = opening + 1
    quote = ""
    escaped = False
    while cursor < len(module) and depth:
        char = module[cursor]
        if quote:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = ""
            cursor += 1
            continue
        if char in ("'", '"', chr(96)):
            quote = char
        elif char == "[":
            depth += 1
        elif char == "]":
            depth -= 1
        cursor += 1
    if depth:
        raise ValueError(f"Unclosed {name} array")
    return module[opening + 1:cursor - 1]


def top_level_objects(source: str) -> list[str]:
    result = []
    depth = 0
    start = -1
    quote = ""
    escaped = False
    for index, char in enumerate(source):
        if quote:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = ""
            continue
        if char in ("'", '"', chr(96)):
            quote = char
        elif char == "{":
            if depth == 0:
                start = index
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0 and start >= 0:
                result.append(source[start:index + 1])
                start = -1
    return result


def numeric_field(source: str, name: str, default: float = 0.0) -> float:
    match = re.search(
        rf"\b{re.escape(name)}\s*:\s*([-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?)",
        source,
    )
    return float(match.group(1)) if match else default


def load_part(source: str, filename: str, module_id: int) -> dict:
    module = webpack_module(source, module_id)
    spawn = re.search(r"spawnPoint\s*:\s*\{\s*x\s*:\s*([^,]+),\s*y\s*:\s*([^}]+)\}", module)
    spawn_x = float(spawn.group(1)) if spawn else 0.0
    spawn_y = float(spawn.group(2)) if spawn else 0.0
    finish = re.search(r"finishLine\s*:\s*([-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?)", module)
    if not finish:
        raise ValueError(f"{filename} has no finishLine")
    hooks = []
    for item in top_level_objects(array_text(module, "hooks")):
        hooks.append((round(numeric_field(item, "x") * HEIGHT),
                      round(numeric_field(item, "y") * HEIGHT)))
    bumpers = []
    for item in top_level_objects(array_text(module, "bumpers")):
        options_match = re.search(r"\bbounce\s*:\s*\{([^{}]*)\}", item)
        options = options_match.group(1) if options_match else ""
        force = numeric_field(options, "force", 0.0)
        bounce = numeric_field(options, "bounce", 1.2)
        angle_match = re.search(
            r"\bangle\s*:\s*([-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?)",
            options,
        )
        bounce_angle = (round(float(angle_match.group(1)) * 256 / (2 * math.pi)) & 255) if angle_match else 255
        # Compact behavior byte: bit 7 marks bounceForce; lower seven bits
        # store the multiplier or force in Q5 units.
        bounce_code = (0x80 | min(127, round(force * 32))) if force else min(127, round(bounce * 32))
        bumpers.append((
            round(numeric_field(item, "x") * HEIGHT),
            round(numeric_field(item, "y") * HEIGHT),
            round(numeric_field(item, "w", 0.15) * HEIGHT),
            round(numeric_field(item, "h", 0.04) * HEIGHT),
            round(numeric_field(item, "rotation") * 256 / (2 * math.pi)) & 255,
            bounce_code,
            bounce_angle,
        ))
    obstacles = top_level_objects(array_text(module, "obstacles"))
    source_id = int(re.search(r"(\d+)", filename).group(1))
    return {
        "file": filename,
        "source_id": source_id,
        "spawn": (round(spawn_x * HEIGHT), round(spawn_y * HEIGHT)),
        "finish": round(float(finish.group(1)) * HEIGHT),
        "hooks": hooks,
        "bumpers": bumpers,
        "obstacles": len(obstacles),
    }


def c_array(name: str, c_type: str, values: list[str]) -> str:
    if not values:
        values = ["{0}"]
    return f"static const {c_type} {name}[{len(values)}] = {{\n    " + ",\n    ".join(values) + "\n};\n"


def build_header(source: str) -> str:
    pools = {}
    for kind, context_id in CONTEXTS.items():
        entries = context_entries(source, context_id)
        filenames = [name for name, _ in entries]
        if filenames != sorted(filenames):
            raise ValueError(f"{kind} webpack context is not in filename order")
        loaded = [load_part(source, name, module_id) for name, module_id in entries]
        if kind == "START":
            # Seven starts use custom wall meshes, omitted from this lightweight port.
            loaded = [part for part in loaded if part["obstacles"] == 0]
        elif any(part["obstacles"] for part in loaded):
            raise ValueError(f"{kind} pool unexpectedly contains obstacles")
        if not 20 <= len(loaded) <= 50:
            raise ValueError(f"{kind} pool has {len(loaded)} entries, expected 20-50")
        pools[kind] = loaded

    hook_data, bumper_data, part_data = {}, {}, {}
    for kind, parts in pools.items():
        hook_rows, bumper_rows, descriptors = [], [], []
        for part in parts:
            hook_offset = len(hook_rows)
            bumper_offset = len(bumper_rows)
            hook_rows.extend(f"{{{x},{y}}}" for x, y in part["hooks"])
            bumper_rows.extend(
                f"{{{x},{y},{w},{h},{rotation},{bounce},{angle}}}"
                for x, y, w, h, rotation, bounce, angle in part["bumpers"]
            )
            spawn_x, spawn_y = part["spawn"] if kind == "START" else (0, 0)
            descriptors.append(
                f"{{{spawn_x},{spawn_y},{part['finish']},{hook_offset},{bumper_offset},"
                f"{len(part['hooks'])},{len(part['bumpers'])},{part['source_id']}}}"
            )
        hook_data[kind] = hook_rows
        bumper_data[kind] = bumper_rows
        part_data[kind] = descriptors

    max_hooks = max(len(p["hooks"]) for p in pools["START"]) + \
                max(len(p["hooks"]) for p in pools["MIDDLE"]) + \
                max(len(p["hooks"]) for p in pools["FINISH"])
    max_bumpers = max(len(p["bumpers"]) for p in pools["START"]) + \
                  max(len(p["bumpers"]) for p in pools["MIDDLE"]) + \
                  max(len(p["bumpers"]) for p in pools["FINISH"])

    chunks = [
        "/* Generated from the original game's START/MIDDLE/FINISH webpack pools. */",
        f"#define START_PART_COUNT {len(pools['START'])}",
        f"#define MIDDLE_PART_COUNT {len(pools['MIDDLE'])}",
        f"#define FINISH_PART_COUNT {len(pools['FINISH'])}",
        f"#define MAX_LEVEL_HOOKS {max_hooks}",
        f"#define MAX_LEVEL_BUMPERS {max_bumpers}",
        "",
    ]
    for kind in ("START", "MIDDLE", "FINISH"):
        chunks.append(c_array(f"{kind}_PARTS", "PartDef", part_data[kind]))
        chunks.append(c_array(f"{kind}_HOOKS", "HookPoint", hook_data[kind]))
        chunks.append(c_array(f"{kind}_BUMPERS", "BumperSpec", bumper_data[kind]))
    hook_count = sum(len(p["hooks"]) for pool in pools.values() for p in pool)
    bumper_count = sum(len(p["bumpers"]) for pool in pools.values() for p in pool)
    chunks.append(f"/* Pool totals: {hook_count} hooks, {bumper_count} bumpers. */")
    return "\n".join(chunks) + "\n"


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", default=str(ROOT / "fitport" / "generated_level_parts.h"))
    args = parser.parse_args()
    source = BUNDLE.read_text(encoding="utf-8")
    header = build_header(source)
    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(header, encoding="ascii")
    print(f"Wrote {output}: {len(header)} source bytes")


if __name__ == "__main__":
    main()
