# RetroArch for Tizen (native)

> [!NOTE]
> **This project was made entirely with AI.** Its code, build scripts and documentation were written
> by an AI assistant.

> [!WARNING]
> **Early, untested on real TVs.** Everything builds in CI, but nobody has run it on a TV yet.
> Please report what happens on yours (model, year, Tizen version) in the issues.

**English** · [Türkçe](README.tr.md)

A native port of [RetroArch](https://github.com/libretro/RetroArch) to Samsung Tizen TVs, packaged
as a `.tpk`. Unlike the web version ([retroarch-tizen](https://github.com/Sype0/retroarch-tizen),
WebAssembly in the TV browser), RetroArch and its cores here are compiled to ARM machine code
and draw straight to the screen with OpenGL ES, so there is no browser in between.

You get the real RetroArch: the XMB/Ozone/RGUI menus, shaders, save states, rewind, run-ahead,
achievements, netplay, playlists and database scanning.

## How it works

Samsung TVs only install third-party apps as web (`.wgt`) or .NET (`.tpk`) packages, so the
package is a small C# app ([`app/`](app/)) that loads `lib/libretroarch.so` and starts it.
From there everything is RetroArch's own C code plus four Tizen drivers:

| Driver | File | Does |
| --- | --- | --- |
| `tizen` video context | [`native/gfx/drivers_context/tizen_ctx.c`](native/gfx/drivers_context/tizen_ctx.c) | EGL + OpenGL ES 2/3 on a fullscreen Wayland window |
| `tizen` input | [`native/input/drivers/tizen_input.c`](native/input/drivers/tizen_input.c) | TV remote and USB keyboard |
| `tizen` joypad | [`native/input/drivers_joypad/tizen_joypad.c`](native/input/drivers_joypad/tizen_joypad.c) | Gamepads (Ecore joystick events) |
| `tizen` audio | [`native/audio/drivers/tizen_audio.c`](native/audio/drivers/tizen_audio.c) | Tizen `audio_out` with a ring buffer |

[`native/tizen/tizen_platform.c`](native/tizen/tizen_platform.c) opens the window, receives the
remote/gamepad events and runs RetroArch on its own thread. [`native/apply.py`](native/apply.py)
copies all this into an unmodified RetroArch release and registers the drivers;
[`native/Makefile.tizen`](native/Makefile.tizen) builds it (modelled on RetroArch's webOS port).

The cores are built from source with the same Tizen toolchain
([`cores/cores.txt`](cores/cores.txt)): the Linux ARM cores on libretro's buildbot use the
hard-float ABI and will not load on Tizen, which is soft-float. For the same reason the
*Core Downloader* is hidden in the menu.

## Systems

NES (FCEUmm), SNES (Snes9x), Game Boy / Color (Gambatte), Game Boy Advance (mGBA),
Mega Drive / Master System / Game Gear / Mega-CD (Genesis Plus GX), 32X (PicoDrive),
PlayStation (PCSX ReARMed, ARM dynarec), PC Engine, Neo Geo Pocket, WonderSwan, Virtual Boy
(Beetle), Atari 2600 (Stella 2014), Lynx (Handy), Doom (PrBoom), Arcade (FinalBurn Neo,
MAME 2003-Plus), Nintendo 64 (Mupen64Plus-Next, GLES).

## Installing

1. Download `RetroArch.tpk` from the [Actions](../../actions) artifacts or the
   [Releases](../../releases) page.
2. The TV only accepts packages signed with **your own Samsung certificate**. Sign it with
   Tizen Studio's Certificate Manager (Samsung certificate, TV, with your TV's DUID):

   ```sh
   tizen package -t tpk -s <your-profile> -- RetroArch.tpk
   ```

3. Turn on Developer Mode on the TV (Apps → type `12345` → on, enter your PC's IP, restart),
   then install:

   ```sh
   sdb connect <tv-ip>
   tizen install -n RetroArch.tpk -t <device-name>
   ```

To have CI sign releases for you, add your certificates as repository secrets:
`TIZEN_AUTHOR_P12` / `TIZEN_DISTRIBUTOR_P12` (base64 of the `.p12` files) and
`TIZEN_AUTHOR_PASSWORD` / `TIZEN_DISTRIBUTOR_PASSWORD`. The distributor certificate is tied to
the DUIDs it was made for.

**Requirements:** a Samsung TV with Tizen 5.0 or newer (2019+) that runs .NET apps. Tizen 4.0
(2018) TVs use an older Wayland library and are not supported yet.

## Loading games

ROMs are read from USB drives: in the menu, **Load Content** starts in `/opt/media`, where the TV
mounts them (`USBDriveA1`, …). **Import Content → Scan Directory** builds playlists from them.
Run **Online Updater → Update Databases** once before scanning; shaders and overlays are
downloaded the same way (*Update GLSL Shaders*, *Update Overlays*). They are not in the package
to keep it small.
Saves, states, screenshots and settings are kept in the app's data folder.

## Remote control

| Key | Action |
| --- | --- |
| Arrow keys | D-Pad |
| OK | B (confirm in menus) |
| Back | A (back in menus) |
| Red / 0 / Info / Tools | RetroArch menu |
| Play / Green | Start |
| Yellow | Select |
| Blue / 2 | X / Y |
| 1 / 3 | L / R |
| CH+ / CH− | Save / load state |
| Pause (or the single Play/Pause key) | A (back in menus, same as Back) |
| ⏩ / ⏪ | Fast forward / rewind (hold) |

The remote shows up in RetroArch as a gamepad called *TV Remote*, so it can be rebound in
*Settings → Input* like any controller. Menu, save/load state, fast forward and rewind
are keyboard hotkeys (F1, F2, F4, L, R) and work whichever device is player 1. A connected
gamepad becomes player 1 and the remote comes after it. A gamepad's Guide button opens the menu. To leave, use
**Quit RetroArch** in the menu.

## Building

Everything runs in GitHub Actions ([`.github/workflows/build.yml`](.github/workflows/build.yml)):
the Tizen cross compiler and rootstrap are downloaded from Tizen Studio's package server
([`ci/setup-tizen-toolchain.sh`](ci/setup-tizen-toolchain.sh)), RetroArch and each core build in
parallel jobs, and the `.tpk` is made with `dotnet build` and Tizen.NET.Sdk. Each job writes a
report of the glibc/libstdc++ versions the binaries need to its summary.

Locally (Linux x86-64):

```sh
eval "$(ci/setup-tizen-toolchain.sh ~/tizen | sed 's/^/export /')"
git clone --depth 1 -b v1.22.2 https://github.com/libretro/RetroArch.git ra
python3 native/apply.py ra
make -C ra -f Makefile.tizen -j$(nproc) TIZEN_SYSROOT=$TIZEN_SYSROOT \
     CROSS_COMPILE=$TIZEN_TOOLCHAIN/bin/arm-linux-gnueabi-
cores/build-core.sh snes9x out/
```

## Logs

RetroArch writes `logs/retroarch.log` in the app's data folder; early start-up messages go to
`stderr.log` there and to dlog (`sdb dlog RetroArch:*`).

## Credits

This is a port, not a rewrite. Almost all of the code that runs is RetroArch and the libretro
cores, by [the RetroArch contributors](https://github.com/libretro/RetroArch/graphs/contributors)
and each core's authors. The build uses unmodified upstream sources with their full history;
this repository only adds the Tizen layer.

The Tizen files are adapted from existing RetroArch code, and keep its copyright notices:

- `native/Makefile.tizen`: from `Makefile.webos`, RetroArch's LG webOS port (cscd98,
  Davey-Hughes, Ningyuan Li, pstef and others)
- `tizen_ctx.c`: from `android_ctx.c` (Hans-Kristian Arntzen, Daniel De Matteis)
- `tizen_input.c`: from `linuxraw_input.c` (Hans-Kristian Arntzen, Daniel De Matteis,
  Michael Lelli)
- `tizen_joypad.c`: from `ps4_joypad.c` (Hans-Kristian Arntzen, Daniel De Matteis, CatalystG)

## License

GPLv3, like RetroArch. The cores keep their own licenses.
