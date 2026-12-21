#!/usr/bin/env bash
# Usage: run.sh /path/to/retail/NOLF2 [engine options ...]
set -euo pipefail
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
build=$(realpath "${BUILD_DIR:-$repo/build-rpi5}")
if [[ $# -lt 1 ]]; then echo "Usage: $0 /path/to/retail/NOLF2 [engine options ...]" >&2; exit 2; fi
game=$(realpath "$1"); shift
if [[ ! -d "$game" ]]; then echo "Game directory not found: $game" >&2; exit 1; fi
engine="$build/client/Lithtech"
export LT_LOAD_CSHELL=1 LT_CSHELL_MODULE="$build/ClientShellDLL/libCShell.so" LT_OBJECT_MODULE="$build/ObjectDLL/libObject.lto" LT_CLIENTFX_MODULE="$build/ClientFxDLL/libClientFx.so"
for path in "$engine" "$LT_CSHELL_MODULE" "$LT_OBJECT_MODULE" "$LT_CLIENTFX_MODULE"; do
    if [[ ! -f "$path" ]]; then echo "Missing build product: $path" >&2; exit 1; fi
done
# Resolve different original retail archive filename casing on ext4.
cd "$game"
args=()
shopt -s nullglob nocaseglob
for name in GAME.rez GAME2.rez Update_v1x3.rez Game; do
    matches=()
    for item in *; do
        if [[ ${item,,} == ${name,,} ]]; then matches+=("$item"); fi
    done
    if ((${#matches[@]} > 1)); then echo "Ambiguous data-file name: $name" >&2; exit 1; fi
    if ((${#matches[@]} == 1)); then
        args+=(-rez "${matches[0]}")
    elif [[ $name == GAME.rez || $name == GAME2.rez ]]; then
        echo "Missing required archive: $name" >&2; exit 1
    fi
done
# The engine adds engine.rez itself; include an differently-cased copy only if necessary.
if [[ ! -f engine.rez ]]; then
    for item in *; do
        if [[ ${item,,} == engine.rez ]] && [[ -f $item ]]; then args+=(-rez "$item"); break; fi
    done
fi
# The SDL engine defaults to 1024x768 windowed, or its saved in-game mode.
# Explicit LT_FULLSCREEN / LT_WINDOWED / LT_WINDOW_SIZE override that preference.
# Do not inject default overrides here, or the game's saved mode is ignored.
export LT_FALLBACK_FONT=${LT_FALLBACK_FONT:-/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf}
exec "$engine" "${args[@]}" "$@"
