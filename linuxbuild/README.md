# Experimental native Raspberry Pi 5 port

Base: MatzeLoCal/NOLF2 tag `0.2`, commit
`7c4c935788efdc659a5fa4baccf25fe39d323fb6` (last tagged release before the
Apple Metal renderer replaced portable OpenGL). This is a compatibility patch
against that revision, **not** against the current main branch. It does not
include the game's retail data or executable from the original release.

## Install on Raspberry Pi OS Bookworm (64-bit desktop)

Confirm `uname -m` prints `aarch64` and `getconf LONG_BIT` prints `64`.

```
sudo apt update
sudo apt install git cmake ninja-build clang-16 build-essential pkg-config \
    python3 flex bison libsdl2-dev libgl-dev libfreetype6-dev libmpg123-dev \
    fonts-dejavu-core mesa-utils file
```

From the patched repository root (the patch adds this directory):

```
JOBS=3 ./linuxbuild/build-rpi5.sh 2>&1 | tee build-rpi5.log
```

On 4 GB RAM use `JOBS=2`; on 8 GB `JOBS=4` is a reasonable starting point.
The script configures CMake separately from the vestigial Windows/macOS build,
with Clang, ARM Cortex-A76 tuning, Release mode, and no D3D/DirectX. The
standalone dedicated server is not needed for this single-player client.

## Run with your own retail installation

Use a *copy* of your legally obtained, installed and ideally 1.3-updated NOLF2
retail folder (not an installer image alone). It must contain GAME.rez and
GAME2.rez; the launch script includes Update_v1x3.rez and Game if present,
resolving their actual spelling. Retain the game's other original data files.

```
./linuxbuild/run.sh "$HOME/Games/NOLF2" 2>&1 | tee run-rpi5.log
```

It runs from the game directory, defaults to a 1024x768 window if no saved
mode or explicit override exists, and sets the three native module paths; the original Windows DLLs are NOT loaded as Linux
code. The original cres.dll is read as a data resource for the interface text.
The stock config is not automatically saved over (upstream opt-in is
`LT_SAVE_CONFIG=1`). The Display menu separately saves its actual window mode
to `nolf2-linux-video.cfg`; explicit startup environment switches override it. Back up game saves/configuration before enabling it.

Optional settings:

```
LT_WINDOW_SIZE=800x600 ./linuxbuild/run.sh "$HOME/Games/NOLF2"
LT_FULLSCREEN=1 ./linuxbuild/run.sh "$HOME/Games/NOLF2"
SDL_VIDEODRIVER=x11 ./linuxbuild/run.sh "$HOME/Games/NOLF2"
LT_NO_MUSIC=1 ./linuxbuild/run.sh "$HOME/Games/NOLF2"
SDL_AUDIODRIVER=dummy ./linuxbuild/run.sh "$HOME/Games/NOLF2"
```

If the OpenGL context cannot be created, run `glxinfo -B` from the actual desktop
and check for the V3D renderer, not llvmpipe. The renderer is desktop OpenGL
2.1 compatibility, **not GLES or Vulkan**. On a Wayland session the `x11`
SDL backend requires XWayland; try it only if the default backend fails.

For the current feature list, experimental renderer switches, Clang 14 build
instructions, and update procedure, see the [main README](../README.md).

## Implementation changes

* Reuse the pre-Metal OpenGL rendering and original ARM64-safe engine paths.
* SDL2 window, event loop, pointer lock and Windows VK / DIK translation.
* FreeType rasterises the game's own TTF files into the existing ARGB4444
  atlas; DejaVu Sans is the fallback.
* SDL2 uses the original mixer and libmpg123 decodes MP3 voice data.
* GNU ELF version scripts isolate the duplicated game-module state.
* Generated Flex/Bison animation parser source replaces missing generated
  files; case-insensitive Clang VFS handles legacy inconsistent include names.
* Fix POSIX loader flags, static-link dependencies, varargs copying and a
  16-bit wide string helper.

## Limitations

The game content is not included. Native Linux compilation and linking do not
prove the retail game will play without errors. Pi desktop input, V3D rendering,
audio, saved games, campaign progression, multiplayer and performance need
actual hardware/assets testing. The SDL text-input bridge currently only
forwards ASCII to the game's Win32-style character messages. This port uses an
older upstream revision with selected later fixes backported to OpenGL; it
does not include the Metal renderer.
Upstream's licensing notice is unresolved; this patch only provides the changes
needed for compatibility against the referenced public source tree. Consult
upstream's README before redistributing binaries or source.

If compilation fails, preserve `build-rpi5.log`. If launch fails or crashes,
provide `run-rpi5.log`, `uname -m`, `glxinfo -B`, and `file
build-rpi5/client/Lithtech`; do not share retail asset files.

## Historical verification of the initial Linux patch

The results below describe the initial port, not a new verification of every
later change. The latest combined changes still need an ARM64 build and
retail-game regression test.

* Linux x86-64: Clang 19 build of the engine and all three modules completed;
  the modules load via dlopen and their required export names are present.
* A startup test using SDL's offscreen OpenGL driver created a 640x480 window,
  initialized the engine and reached the resource-loader; with no retail
  files it correctly reported LT_CANTLOADGAMERESOURCES (0x1B) and exited 1.
* Cross-compilation: Clang 19, Cortex-A76, Debian Bookworm AArch64 libc and
  libraries (SDL2 2.26.5, FreeType 2.12.1, mpg123 1.31.2), GNU AArch64
  binutils and GCC 12 runtime; all four products compiled and linked as
  AArch64 ELF. The cross sysroot did not include every transitive system DSO,
  so the cross engine link allowed unresolved *shared-library* dependencies;
  the actual native build script does not use this flag. The three game
  modules linked with `--no-undefined`.
* The native build script targets Clang 16 on Bookworm; that exact compiler
  and a real Pi desktop are not tested here. Native x86-64 used Clang 19.
