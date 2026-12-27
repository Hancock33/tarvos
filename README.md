<img src="yabause/src/retro_arena/tarvos-logo.png" alt="Tarvos logo: a ringed planet with bull's horns" width="200">

# Tarvos

Tarvos is a Sega Saturn emulator for Linux with hardware-accelerated renderers.
It is a fork of YabaSanshiro by devMiyax, which is itself a fork of
[Yabause](https://github.com/Yabause/yabause). It is not made or supported by
either project, so please report problems here and not to them. It was called
YabaSanshiro up to version 1.9.6.27.

This is a cut-down version of the YabaSanshiro 1.9 series. It keeps one
front end, `retro_arena`: a full-screen SDL3 program that is started from the 
command line and has its own gamepad-driven menu. The Qt, Android and other front
ends are not included.

## Features

- SH-2 dynamic recompiler for x86_64, arm64 and 32-bit ARM
- OpenGL ES renderer, plus an experimental Vulkan renderer for x86_64 and arm64
- Rendering above the Saturn's native resolution
- Built-in BIOS emulation, so a BIOS file is optional
- CHD, CUE/BIN, CCD, MDS and ISO disc images
- Save states, controller mapping and per-game settings from the in-game menu

## Building

### Requirements

- CMake 4.0 or newer
- A compiler with C23 and C++23 support
- pkg-config
- SDL3, EGL, OpenGL and OpenGL ES 2 development files
- zlib and libpng (downloaded and built if missing)
- NASM, for the recompiler on x86_64
- For Vulkan: the Vulkan headers and loader, shaderc and glm

OpenAL and Xrandr are also used when they are found.

### Compiling

```sh
git clone https://github.com/Hancock33/tarvos.git
cd tarvos/yabause
cmake . \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SHARED_LIBS=OFF \
  -DYAB_PORTS=retro_arena \
  -DYAB_WANT_DYNAREC_DEVMIYAX=ON
cmake --build . --parallel
```

The program is written to `src/retro_arena/tarvos`.

### Build options

| Option | Default | Purpose |
| --- | --- | --- |
| `YAB_PORTS` | `qt` | Front end to build. Must be set to `retro_arena`, the only one here |
| `YAB_WANT_DYNAREC_DEVMIYAX` | `OFF` | Build the SH-2 recompiler |
| `YAB_WANT_VULKAN` | `OFF` | Add the Vulkan renderer alongside OpenGL |
| `YAB_INPUT_CONFIG_PATH` | empty | EmulationStation input file to read. Empty means `~/.emulationstation/es_temporaryinput.cfg` |
| `YAB_GIT_SHA1` | empty | Commit hash to report. Set it when building outside a git checkout |
| `HOST_CC` | detected | Compiler for build-time tools when cross-compiling |

## Usage

```sh
tarvos -i /path/to/game.chd
```

| Option | Purpose |
| --- | --- |
| `-i`, `--iso FILE` | Disc image to run |
| `-b`, `--bios FILE` | Use a BIOS file instead of the built-in emulation |
| `-r`, `--resolution_mode N` | `0` native (display), `1` 4x, `2` 2x, `3` original (Saturn) |
| `-rr`, `--rotate_resolution_mode N` | Resolution of rotating backgrounds: `0` original, `1` 2x, `2` 720p, `3` 1080p, `4` native |
| `-a`, `--keep_aspect_rate` | Start with a 4:3 picture |
| `-s`, `--scps_sync_per_frame N` | Sound CPU syncs per frame (default `1`) |
| `-sm`, `--scsp_mode N` | Pace the sound CPU by `0` emulated time (x86_64 default) or `1` real time (ARM default) |
| `-nf`, `--no_frame_skip` | Disable frame skipping |
| `-R`, `--renderer NAME` | `opengl` (default) or `vulkan` |
| `-vf`, `--video NAME` | `ntsc` 60 Hz (default), `pal` 50 Hz, or `auto` to follow the first region on the disc |
| `-p1`, `--pad1 NAME` | Player 1's pad: `digital` (default), `analog` for the 3D Control Pad, or `auto` to use analog only if the disc lists that pad |
| `-p2`, `--pad2 NAME` | The same for player 2 |
| `-a1`, `--analog1` | Same as `--pad1 analog` |
| `-a2`, `--analog2` | Same as `--pad2 analog` |
| `-c`, `--check SECONDS` | Play unattended that long, report speed, sound, picture and save states, then quit |
| `-v`, `--version` | Print the version |
| `-h`, `--help` | Print the option list. Must be the first option |

Unknown options are reported and ignored.

The resolution and aspect ratio options only set the starting values for a game.
Once a game has a saved settings file, that file takes priority.

If Vulkan is requested but is not built in, or no driver is found, the emulator
falls back to OpenGL.

### Checking games

`tools/check_games.sh` runs `--check` on a list of games with each renderer. Copy
it to the Pi or PC that runs the emulator and start it there:

```sh
sh check_games.sh /path/to/roms/*.chd
```

A game fails if it runs below 97% speed, makes no sound, shows the same picture
for 20 seconds, or if its memory differs after saving and loading a state. The
check presses Start and A in turn and uses its own backup memory, so it leaves
your saves alone.

### Menu

Press Escape, or Select on a mapped controller, to open the menu. From there you
can map controllers, save and load states, change discs, show the frame rate and
change the video settings.

### Files

Everything is stored in `~/.yabasanshiro/`. The folder keeps its old name so that
existing saves and settings carry on working.

| File | Contents |
| --- | --- |
| `backup.bin` | Saturn backup memory (in-game saves) |
| `keymapv2.json` | Controller mapping |
| `<disc image name>.config` | Settings for one game |
| `<game ID>_<slot>.yss` | Save states |

## Source layout

| Path | Contents |
| --- | --- |
| `yabause/src/` | Emulator core and the OpenGL renderer |
| `yabause/src/retro_arena/` | Front end, menu and input |
| `yabause/src/sh2_dynarec_devmiyax/` | SH-2 recompiler |
| `yabause/src/vulkan/` | Vulkan renderer |
| `yabause/src/musashi/` | 68000 core for the sound CPU |
| `yabause/src/libchdr/` | CHD support |
| `yabause/CMake/` | CMake modules |

## Credits

- The [Yabause](https://github.com/Yabause/yabause) team, for the original emulator
- devMiyax, for YabaSanshiro, its renderers and its recompiler
- The tico-yabasanshiro project, which the Vulkan renderer was ported from

## License

Tarvos as a whole is distributed under the GNU General Public License, version 3.
See [LICENSE](LICENSE). The Vulkan renderer and some fixes come from
tico-yabasanshiro, which uses that version.

Files from Yabause and YabaSanshiro keep their own notices, which allow version 2
([COPYING.txt](yabause/COPYING.txt)) or any later version. Bundled libraries keep
their own licenses, found in their files or directories.

No BIOS or games are included.
