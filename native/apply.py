#!/usr/bin/env python3
"""Adds the Tizen port to a RetroArch source tree.

usage: apply.py <retroarch-dir>

Copies the Tizen drivers and Makefile.tizen into the tree and registers the
drivers in RetroArch's driver lists. Each edit checks that its anchor exists,
so a RetroArch update that moves things fails here instead of building a
port without its drivers.
"""
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

FILES = [
    "tizen/tizen_platform.c",
    "tizen/tizen_platform.h",
    "tizen/tizen_egl.c",
    "tizen/tizen_egl.h",
    "tizen/exports.map",
    "tizen/glibc_compat.h",
    "gfx/drivers_context/tizen_ctx.c",
    "input/drivers/tizen_input.c",
    "input/drivers_joypad/tizen_joypad.c",
    "audio/drivers/tizen_audio.c",
    "Makefile.tizen",
]

# (file, anchor, extern declaration, list entry)
REGISTRATIONS = [
    ("gfx/video_driver.c",
     "static const gfx_ctx_driver_t *gfx_ctx_gl_drivers[] = {",
     "extern const gfx_ctx_driver_t gfx_ctx_tizen;",
     "&gfx_ctx_tizen,"),
    ("input/input_driver.c",
     "input_driver_t *input_drivers[] = {",
     "extern input_driver_t input_tizen;",
     "&input_tizen,"),
    ("input/input_driver.c",
     "input_device_driver_t *joypad_drivers[] = {",
     "extern input_device_driver_t tizen_joypad;",
     "&tizen_joypad,"),
    ("audio/audio_driver.c",
     "audio_driver_t *audio_drivers[] = {",
     "extern audio_driver_t audio_tizen;",
     "&audio_tizen,"),
]


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    ra = sys.argv[1]

    for rel in FILES:
        dst = os.path.join(ra, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(os.path.join(HERE, rel), dst)

    for rel, anchor, extern, entry in REGISTRATIONS:
        path = os.path.join(ra, rel)
        with open(path, encoding="utf-8") as f:
            src = f.read()
        if entry in src:
            continue  # already applied
        if src.count(anchor) != 1:
            sys.exit(f"{rel}: expected exactly one '{anchor}'")
        src = src.replace(
            anchor,
            f"#ifdef TIZEN\n{extern}\n#endif\n{anchor}\n#ifdef TIZEN\n   {entry}\n#endif",
        )
        with open(path, "w", encoding="utf-8") as f:
            f.write(src)
        print(f"registered {entry} in {rel}")


if __name__ == "__main__":
    main()
