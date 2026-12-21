# No One Lives Forever 2 — Raspberry Pi 5 port

A native **ARM64 Linux** source port for running *No One Lives Forever 2: A Spy in H.A.R.M.'s Way* on the Raspberry Pi 5 with Raspberry Pi OS Bookworm (64-bit).

This fork adapts [MatzeLoCal/NOLF2](https://github.com/MatzeLoCal/NOLF2), based on the upstream 0.2 OpenGL implementation, to Linux. It uses SDL2 for the platform layer, desktop OpenGL for graphics, FreeType for fonts and a native audio mixer. It does not require Wine, Proton, Box64, DirectX or the macOS Metal renderer.

> **Source code only.** A legally obtained, installed copy of NOLF2 is required. The retail game, voices, textures, levels and other commercial game assets are not included. The port is experimental; single-player gameplay has been tested on a Raspberry Pi 5, but a complete campaign playthrough and every configuration have not been verified.

## Features and Linux adaptations

- Native AArch64 engine and game modules, with a separate CMake/Ninja Linux build and Cortex-A76 tuning.
- SDL2 window management, fullscreen desktop mode, mouse capture and keyboard input, including repair of in-game key rebinding.
- Desktop OpenGL rendering with Mesa/V3D; water/polygrid, texture and rendering compatibility fixes.
- SDL audio output, WAV playback and MP3 decoding through libmpg123; resource paths and original dialogue data handling adapted to Linux.
- Backported interactive music improvements: tempo maps, time signatures and measure-aligned music transitions.
- Native loading of the client shell, object module and ClientFX module, with isolated ELF exports.
- FreeType-backed font rendering and compatibility fixes for case-sensitive paths, 16-bit wide characters and legacy source code.
- HUD adjustments for different resolutions and aspect ratios: dialogue subtitles, blue location/time captions, white reward notifications, loading screens and intelligence documents/letters.
- Input handling fixes for interactive messages, popups and activation prompts; a targeted scripted-trigger fix for level `c08s04`.
- Backported gameplay and ARM64 correctness fixes for snowmobile acceleration, landing damage, projectile debris, 64-bit damage flags and the widescreen hiding indicator; REZ-manager and legacy C++ compiler compatibility fixes.
- Selected newer upstream improvements adapted to OpenGL rather than Metal: model colour tint and pickup glow; batched snowfall/grass rendering; world visibility checks for depth-disabled glow sprites to avoid synchronous GPU depth reads.
- Widescreen cutscenes use horizontal FOV expansion (Hor+) rather than stretching or cropping the original 4:3 framing.
- Linux profile deletion and associated save-directory handling, plus restoration of the pause caption while reading intelligence.
- Additional ARM64 and gameplay robustness fixes, including finite-value checks for weapons, AI, movement and world intersections.
- Experimental GLSL normal-map shading for water/polygrids and subtle animated synthetic ripples; this is not a full reconstruction of the original Direct3D water shader.
- Sky-portal clipping limits sky rendering to the projected bounds of visible sky portals, with a conservative fallback.
- The display menu enumerates SDL modes and useful window sizes, applies windowed/fullscreen resolution and VSync changes, and persists the actual window mode in `nolf2-linux-video.cfg`.

The later rendering and mission backports remain experimental. The last item targets avoidable rendering stalls, including the reported slowdown in *The Proving Grounds*; actual FPS improvements depend on the scene, resolution and hardware. Snow and grass can add rendering cost.

## Requirements

- Raspberry Pi 5 and Raspberry Pi OS **Bookworm, 64-bit**, with an active desktop session.
- A working hardware-accelerated Mesa/V3D desktop OpenGL driver (the renderer uses the OpenGL compatibility API, not OpenGL ES or Vulkan).
- Clang 14 or 16, CMake 3.20 or newer, Ninja, Flex and Bison.
- Enough free space for the source, build products and a separate retail game installation. On a 4 GB Pi, start with two parallel build jobs.
- A retail NOLF2 installation, preferably updated to version 1.3, with its original data and resources.

Verify the OS architecture and graphics driver:

```bash
uname -m
getconf LONG_BIT
```

The expected results are `aarch64` and `64`.

## Build from source

### 1. Install dependencies

```bash
sudo apt update
sudo apt install git cmake ninja-build clang-14 build-essential pkg-config \
    python3 flex bison libsdl2-dev libgl-dev libfreetype6-dev libmpg123-dev \
    fonts-dejavu-core mesa-utils file
```

Clang 14 has been used for the Raspberry Pi build. To use Clang 16 instead, install `clang-16` and change both compiler variables and the build-directory name below.

### 2. Clone the Pi branch

```bash
git clone --branch raspberry-pi5 https://github.com/fac3l3ss79/NOLF2-pi5.git
cd NOLF2-pi5
```

Use the `raspberry-pi5` branch, not the original upstream macOS branch. The Linux configuration lives in [linuxbuild/](linuxbuild/).

### 3. Configure and compile

```bash
CC=clang-14 CXX=clang++-14 cmake -S linuxbuild -B build-rpi5-clang14 \
    -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS=-mcpu=cortex-a76 \
    -DCMAKE_CXX_FLAGS=-mcpu=cortex-a76

cmake --build build-rpi5-clang14 --parallel 4 \
    --target EXE_Lithtech NOLF2_ClientShellDLL NOLF2_ObjectDLL NOLF2_ClientFXDLL
```

Use `--parallel 2` if compilation runs out of memory. Alternatively, the helper script performs the same build:

```bash
CC=clang-14 CXX=clang++-14 BUILD_DIR="$PWD/build-rpi5-clang14" JOBS=4 \
    bash linuxbuild/build-rpi5.sh
```

The helper defaults to Clang 16 if the compiler variables are omitted. Do not mix compilers in the same CMake build directory.

The expected native build products are:

| File, relative to the build directory | Purpose |
| --- | --- |
| `client/Lithtech` | Engine executable |
| `ClientShellDLL/libCShell.so` | Client shell |
| `ObjectDLL/libObject.lto` | Game object module (native ELF, despite its extension) |
| `ClientFxDLL/libClientFx.so` | Client effects |

You can verify the architecture with:

```bash
file build-rpi5-clang14/client/Lithtech \
    build-rpi5-clang14/ClientShellDLL/libCShell.so \
    build-rpi5-clang14/ObjectDLL/libObject.lto \
    build-rpi5-clang14/ClientFxDLL/libClientFx.so
```

Each should identify an ARM aarch64 ELF executable or shared object.

## Prepare the game data

Copy your own installed NOLF2 folder to a writable directory on the Pi, for example `~/Games/NOLF2` (or `~/Jogos/NOLF2`). Keep the original data structure and retain all files from the installation and the official update. Do not copy just the executable.

In particular, keep the game's resource archives (`GAME.REZ`, `GAME2.REZ`, `Update_v1x3.rez`, `Engine.REZ` where supplied), loose data directories such as `Game` and `Voices` where present, and the original `cres.dll` resource file. The latter is read as data for interface strings, not executed as a Windows DLL. The archive names can vary in case between retail installations.

The native modules replace the Windows game-code DLLs at runtime; they do not replace the retail data. A writable game directory is important for profiles and saves. Back up these files before changing builds.

## Play

Run from the source directory, adjusting the game path if needed:

```bash
BUILD_DIR="$PWD/build-rpi5-clang14" \
    bash linuxbuild/run.sh "$HOME/Games/NOLF2"
```

The script selects the native modules, resolves the REZ files and changes into the retail game directory. If no saved video mode or environment override exists, the default is 1024x768 windowed. The `BUILD_DIR` variable is essential if your build uses a different name from the script's default `build-rpi5`.

**Fullscreen:**

```bash
LT_FULLSCREEN=1 BUILD_DIR="$PWD/build-rpi5-clang14" \
    bash linuxbuild/run.sh "$HOME/Games/NOLF2"
```

**Smaller window for testing or performance:**

```bash
LT_WINDOW_SIZE=800x600 BUILD_DIR="$PWD/build-rpi5-clang14" \
    bash linuxbuild/run.sh "$HOME/Games/NOLF2"
```

Fullscreen desktop mode follows the desktop's resolution. The in-game Display menu can select a window size or a fullscreen mode; a supported non-native mode can use exclusive fullscreen where the SDL backend allows it, otherwise the engine falls back to desktop fullscreen. There is no separate internal render-resolution scaler. The last applied window mode is stored in the game directory in `nolf2-linux-video.cfg`. Explicit launch switches override the saved preference; to force a window, use `LT_FULLSCREEN=0 LT_WINDOW_SIZE=1024x768`. VSync is subject to driver support.

For FPS comparisons, keep the same actual drawable resolution, graphics settings and saved-game location.

### Optional: copy the native binaries into the game directory

If maintaining a standalone installation, copy all four build products together:

```bash
GAME_DIR="$HOME/Games/NOLF2"
BUILD_DIR="$PWD/build-rpi5-clang14"

cp "$BUILD_DIR/client/Lithtech" "$GAME_DIR/"
cp "$BUILD_DIR/ClientShellDLL/libCShell.so" "$GAME_DIR/"
cp "$BUILD_DIR/ObjectDLL/libObject.lto" "$GAME_DIR/"
cp "$BUILD_DIR/ClientFxDLL/libClientFx.so" "$GAME_DIR/"
```

The repository launcher expects the build-directory layout unless it has been customised for a standalone installation. Do not assume that copying the launcher into the retail folder will make it find the binaries. The source-directory launch commands above are the recommended approach for fresh builds.

## Optional settings and performance

Set the environment variable before the launch command. Normally no overrides are required. The switches below are present in the published source or its upstream baseline. Always rebuild and use matching native modules before testing them.

| Variable | Purpose |
| --- | --- |
| `LT_FULLSCREEN=1` / `LT_FULLSCREEN=0` | Force fullscreen desktop / windowed startup |
| `LT_WINDOW_SIZE=1024x768` | Override the startup window dimensions |
| `LT_CINEMA_HORPLUS=0` | Restore the previous cinematic FOV calculation |
| `LT_PG_NO_BUMP=1` | Disable the experimental water normal-map shader |
| `LT_PG_RIPPLES=0` | Disable the added synthetic ripples |
| `LT_SKYPORTALS=0` | Disable the new sky-portal clipping for comparison |
| `SDL_VIDEODRIVER=x11` | Try X11/XWayland if the default SDL video backend fails |
| `LT_SAVE_CONFIG=1` | Opt into writing the engine configuration; back it up first |
| `LT_TRACE_SUBTITLES=1` | Log subtitle layout diagnostics |
| `LT_TRACE_MISSIONTEXT=1` | Log blue mission/location caption positioning |
| `LT_REWARD_Y=85` | Reward-caption anchor; 85 is already the default in the reward patch |
| `LT_NO_VOLFX=1` | Disable the added snowfall and grass effects |
| `LT_NOZ_READBACK=1` | Restore the previous depth-buffer readback for glow sprites (diagnostics) |
| `LT_NO_MODELHOOK=1` | Disable the added model-lighting callback |
| `LT_NO_OBJECTCOLOR=1` | Disable the added model colour tint |
| `LT_NO_MUSIC=1` | Disable music for audio diagnostics |
| `LT_MUSIC_IMMEDIATE=1` | Test the older immediate music-transition behaviour |
| `LT_NO_TRIGGER_LATCH=1` | Disable the targeted scripted-trigger backport for diagnostics |
| `LT_NO_SOUND_3D=1` | Disable 3D positional audio for diagnostics |

For example, to test performance without the added volumetric effects:

```bash
LT_FULLSCREEN=1 LT_NO_VOLFX=1 BUILD_DIR="$PWD/build-rpi5-clang14" \
    bash linuxbuild/run.sh "$HOME/Games/NOLF2"
```

## Troubleshooting

| Symptom | Check or workaround |
| --- | --- |
| Missing build product | Check `BUILD_DIR` and all four output files. Run the launcher from the source checkout. |
| Cannot open attributes or other resources | Check the retail archives, update and loose data directories; archive names and paths are case-sensitive on Linux. |
| Empty UI strings / missing `cres.dll` | Restore the original language-specific resource DLL from your own installation. |
| Profile manager fails to initialise | Check that the retail folder is writable by your user and that the game resources and profile directory are present. |
| No spoken dialogue | Verify the original dialogue data, including any loose WAV files under `Voices` or their resource archives. An incomplete retail copy cannot be repaired by recompiling the engine. |
| Black window or low FPS | Run `glxinfo -B` in the desktop session; check that the renderer is V3D rather than llvmpipe. Try a smaller window. |
| Popup, subtitle or caption clipping | Use the latest matching engine and client shell. Include the display resolution and whether the issue is in windowed or fullscreen mode when reporting it. |
| Excessive audio noise near a waterfall | Try `LT_MUTE_SOUNDS=waterfall_lg_dist` or test with `LT_NO_SOUND_3D=1`. |

For voice diagnostics, this command lists loose WAV and MP3 files without changing anything:

```bash
find "$HOME/Games/NOLF2" -type f \( -iname '*.wav' -o -iname '*.mp3' \) | head -30
```

For bugs, capture the terminal output:

```bash
BUILD_DIR="$PWD/build-rpi5-clang14" \
    bash linuxbuild/run.sh "$HOME/Games/NOLF2" 2>&1 | tee run-rpi5.log
```

Include the commit (`git rev-parse --short HEAD`), scene/mission, reproduction steps, resolution, compiler version, `uname -m`, `glxinfo -B`, and relevant log output. Never attach retail assets or private save/configuration data without checking their contents.

## Updating

```bash
git pull --ff-only
cmake --build build-rpi5-clang14 --parallel 4 \
    --target EXE_Lithtech NOLF2_ClientShellDLL NOLF2_ObjectDLL NOLF2_ClientFXDLL
```

If using a standalone copy, reinstall the engine and all matching modules after rebuilding. Keep backups. Do not merge the upstream Metal branch blindly: its rendering changes require Linux/OpenGL adaptation.

## Known limitations

- Experimental single-player port; complete campaign progression, all scripted events, game saves, multiplayer and all hardware/driver combinations have not been exhaustively tested.
- Some fullscreen HUD positioning, interaction prompts and display-menu behaviour still require testing. Fullscreen mode switching depends on SDL and the compositor.
- Water normal maps, synthetic ripples and sky-portal clipping are experimental. Water may still look flatter than the original. Sky clipping is not general-purpose world occlusion culling.
- The latest integrated patches were checked against this fork and selected logic was tested independently; a complete combined native ARM64 rebuild and retail gameplay regression test are still needed.
- Snow and grass rendering is an OpenGL approximation; full per-flake dynamic lighting has not been implemented. Ordinary smoke/fire use a separate particle renderer.
- The faster glow-sprite visibility method may handle occlusion by movable models differently from the older depth-buffer method.
- Linux text input is currently limited to the supported legacy character-message path; non-ASCII input may need further work.
- The original macOS-specific launcher is not required on Raspberry Pi.

## Credits and provenance

- Monolith Productions and the original developers of NOLF2 and the LithTech engine.
- [MatzeLoCal/NOLF2](https://github.com/MatzeLoCal/NOLF2) for the Apple Silicon source port; this fork starts from its pre-Metal OpenGL 0.2 revision (`7c4c935`) and selectively adapts subsequent improvements.
- Raspberry Pi 5/Linux port, integration and hardware testing: [fac3l3ss79](https://github.com/fac3l3ss79).

The public source tree has an unresolved licensing history, as noted in the upstream README. No definitive open-source licence is asserted here. Consult the upstream project's licensing notice and establish the applicable permissions before redistributing source or binaries. NOLF2 and its assets remain the property of their respective rights holders. No retail game assets are distributed by this port.
