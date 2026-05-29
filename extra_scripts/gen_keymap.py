#!/usr/bin/env python3
import json
import os
import sys
from datetime import datetime

HID_TABLE = {
    **{c: ("raw", 0x04 + ord(c) - ord('a')) for c in "abcdefghijklmnopqrstuvwxyz"},
    **{str(d): ("raw", 0x1E + d - 1) for d in range(1, 10)},
    "0": ("raw", 0x27),
    "`":  ("raw", 0x35),
    "-":  ("raw", 0x2D),
    "=":  ("raw", 0x2E),
    "[":  ("raw", 0x2F),
    "]":  ("raw", 0x30),
    "\\": ("raw", 0x31),
    ";":  ("raw", 0x33),
    "'":  ("raw", 0x34),
    ",":  ("raw", 0x36),
    ".":  ("raw", 0x37),
    "/":  ("raw", 0x38),
    " ":  ("raw", 0x2C),
    "NONE": ("none", 0),
    "":     ("none", 0),
    "ESC":    ("raw", 0x29),
    "BKSP":   ("raw", 0x2A),
    "TAB":    ("raw", 0x2B),
    "ENTER":  ("raw", 0x28),
    "CAPS":   ("raw", 0x39),
    "SPACE":  ("raw", 0x2C),
    "LCTRL":  ("raw", 0xE0),
    "LSHIFT": ("raw", 0xE1),
    "LALT":   ("raw", 0xE2),
    "LGUI":   ("raw", 0xE3),
    "RCTRL":  ("raw", 0xE4),
    "RSHIFT": ("raw", 0xE5),
    "RALT":   ("raw", 0xE6),
    "RGUI":   ("raw", 0xE7),
    "MENU":   ("raw", 0x65),
    "FN":     ("fn",  0x00),
    "F1":  ("raw", 0x3A), "F2":  ("raw", 0x3B), "F3":  ("raw", 0x3C),
    "F4":  ("raw", 0x3D), "F5":  ("raw", 0x3E), "F6":  ("raw", 0x3F),
    "F7":  ("raw", 0x40), "F8":  ("raw", 0x41), "F9":  ("raw", 0x42),
    "F10": ("raw", 0x43), "F11": ("raw", 0x44), "F12": ("raw", 0x45),
    "PRTSC": ("raw", 0x46),
    "SCRLK": ("raw", 0x47),
    "PAUSE": ("raw", 0x48),
    "INS":   ("raw", 0x49),
    "HOME":  ("raw", 0x4A),
    "PGUP":  ("raw", 0x4B),
    "DEL":   ("raw", 0x4C),
    "END":   ("raw", 0x4D),
    "PGDN":  ("raw", 0x4E),
    "RIGHT": ("raw", 0x4F),
    "LEFT":  ("raw", 0x50),
    "DOWN":  ("raw", 0x51),
    "UP":    ("raw", 0x52),
}


def key_to_entry(key: str) -> str:
    k = key.strip()
    if k not in HID_TABLE:
        print(f"  [WARN] Key not recognized: '{k}' -> NONE", file=sys.stderr)
        return "{0, 0}"
    ktype, code = HID_TABLE[k]
    if ktype == "none":
        return "{0, 0}"
    elif ktype == "fn":
        return "{3, 0x00}"
    else:
        return f"{{1, 0x{code:02X}}}"


def generate(json_path: str, out_path: str):
    with open(json_path, encoding="utf-8") as f:
        km = json.load(f)

    rows    = km["rows"]
    cols    = km["cols"]
    keymap  = km["keymap"]
    name    = km.get("name", "Unknown")
    version = km.get("version", "?")

    if len(keymap) != rows:
        print(f"[ERROR] keymap.json: rows={rows} but got {len(keymap)}", file=sys.stderr)
        sys.exit(1)

    lines = []
    lines.append("// AUTO-GENERATED — DO NOT EDIT MANUALLY")
    lines.append(f"// Source  : {os.path.basename(json_path)}")
    lines.append(f"// Layout  : {name}  v{version}")
    lines.append(f"// Matrix  : {rows} rows x {cols} cols")
    lines.append(f"// Created : {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}")
    lines.append("")
    lines.append(f"static const KeyEntry keymap[NUM_ROWS][NUM_COLS] = {{")
    lines.append("")

    for r, row_keys in enumerate(keymap):
        row_keys = list(row_keys)
        while len(row_keys) < cols:
            row_keys.append("NONE")
        row_keys = row_keys[:cols]

        key_names = "  ".join(str(k) if k else "NONE" for k in row_keys)
        lines.append(f"  // Row {r}: {key_names}")

        entries = [key_to_entry(k) for k in row_keys]
        lines.append("  { " + ", ".join(entries) + " },")
        lines.append("")

    lines.append("};")
    lines.append("")

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))

    print(f"  [gen_keymap] OK {out_path}  ({rows}x{cols}  \"{name}\")")


def _run():
    script_dir  = os.path.dirname(os.path.abspath(__file__))
    project_dir = os.path.dirname(script_dir)

    json_path = os.path.join(project_dir, "keymap.json")
    out_path  = os.path.join(project_dir, "src", "keymap_generated.h")

    if not os.path.exists(json_path):
        print(f"[ERROR] Not found: {json_path}", file=sys.stderr)
        sys.exit(1)

    print(f"[gen_keymap] Reading: {json_path}")
    generate(json_path, out_path)


if __name__ == "__main__":
    _run()
else:
    try:
        Import("env")
        _run()
    except Exception:
        pass
