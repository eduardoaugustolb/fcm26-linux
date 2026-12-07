#!/usr/bin/env bash
# Build a self-contained FCM26 Linux AppImage.
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
build_dir="$root/build/appimage"
appdir="$build_dir/FCM26.AppDir"
output_dir="${OUTPUT_DIR:-$root/dist}"
output="$output_dir/FCM26-Linux-x86_64.AppImage"
cache_dir="${XDG_CACHE_HOME:-$HOME/.cache}/fcm26/appimage"
appimagetool="${APPIMAGETOOL:-}"

die() {
    echo "erro: $*" >&2
    exit 1
}

need() {
    command -v "$1" >/dev/null 2>&1 || die "$1 não encontrado"
}

[[ "$(uname -m)" == "x86_64" ]] || die "este empacotador atualmente suporta apenas x86_64"
need make
need pkg-config
need python3
need curl
need tar
pkg-config --exists sdl2 freetype2 || die "SDL2 e FreeType2 não estão instalados"

cd "$root"
make -j"$(nproc)" fcm26-sdl CXXFLAGS="-std=c++20 -O2 -DNDEBUG -Wall -Wextra"

rm -rf "$appdir"
mkdir -p "$appdir/usr/bin" "$appdir/usr/lib" "$appdir/usr/share/fcm26" \
    "$appdir/usr/share/applications" "$appdir/usr/share/icons/hicolor/256x256/apps" \
    "$output_dir"

install -m 0755 "$root/fcm26-sdl" "$appdir/usr/bin/fcm26-sdl"

# Copy non-glibc shared libraries and all transitive dependencies. The loader
# and glibc itself stay host-provided so the AppImage remains compatible with
# the target distribution's glibc.
copy_dependencies() {
    local binary=$1
    local queue=("$binary")
    local seen=()

    while ((${#queue[@]})); do
        local current=${queue[0]}
        queue=("${queue[@]:1}")
        while read -r _ soname path _; do
            [[ -n "$path" && -f "$path" ]] || continue
            case "$(basename "$path")" in
                ld-linux*|libc.so*|libm.so*|libdl.so*|libpthread.so*|librt.so*|\
                libresolv.so*|libutil.so*|libnsl.so*|libanl.so*|libBrokenLocale.so*)
                    continue ;;
            esac
            local target="$appdir/usr/lib/$(basename "$path")"
            if [[ ! -e "$target" ]]; then
                cp -L "$path" "$target"
                chmod 0755 "$target"
            fi
            [[ -z "$soname" || -e "$appdir/usr/lib/$soname" ]] || {
                cp -L "$path" "$appdir/usr/lib/$soname"
                chmod 0755 "$appdir/usr/lib/$soname"
            }
            local key
            for key in "${seen[@]}"; do
                [[ "$key" == "$path" ]] && continue 2
            done
            seen+=("$path")
            queue+=("$path")
        done < <(ldd "$current" 2>/dev/null || true)
    done
}
copy_dependencies "$appdir/usr/bin/fcm26-sdl"

cat > "$appdir/AppRun" <<'APPRUN'
#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd -- "$(dirname -- "$(readlink -f "$0")")" && pwd)
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

if [[ -d "$HERE/usr/share/fcm26/assets" ]]; then
    export FCM26_ASSETS="$HERE/usr/share/fcm26/assets"
fi

# Keep saves and local data out of the read-only AppImage mount. Remember the
# launch directory so an AppImage started from a project checkout can still
# find its local extracted/datasets/assets tree.
launch_dir=$PWD
# Resolve a relative data-directory argument before changing the working directory.
data_argument=${1:-}
if [[ -n "$data_argument" && -d "$data_argument" ]]; then
    data_argument=$(readlink -f -- "$data_argument")
fi
runtime_dir="${XDG_DATA_HOME:-$HOME/.local/share}/fcm26"
mkdir -p "$runtime_dir"
cd "$runtime_dir"

data_dir=""
for candidate in \
    "$runtime_dir/extracted/datasets/assets" \
    "$launch_dir/extracted/datasets/assets" \
    "$launch_dir/extracted/assets/assets" \
    "$HOME/extracted/datasets/assets" \
    "$HOME/extracted/assets/assets"; do
    if [[ -f "$candidate/ClubsBinary.csd" ]]; then
        data_dir="$candidate"
        break
    fi
done

if [[ -n "$data_dir" ]]; then
    exec "$HERE/usr/bin/fcm26-sdl" "$data_dir" "$@"
fi
if [[ -n "$data_argument" ]]; then
    exec "$HERE/usr/bin/fcm26-sdl" "$data_argument" "${@:2}"
fi
exec "$HERE/usr/bin/fcm26-sdl" "$@"
APPRUN
chmod 0755 "$appdir/AppRun"

cat > "$appdir/fcm26.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=FCM26 Linux
Comment=Native Linux port of Football Club Manager 26
Exec=fcm26-sdl
Icon=fcm26
Terminal=false
Categories=Game;SportsGame;
DESKTOP
install -m 0644 "$appdir/fcm26.desktop" "$appdir/usr/share/applications/fcm26.desktop"

# Generate a deterministic project-owned icon; no original game artwork is
# redistributed by the packaging script.
python3 - "$appdir/fcm26.png" <<'PY'
import struct
import sys
import zlib

width = height = 256
pixels = bytearray()
for y in range(height):
    pixels.append(0)
    for x in range(width):
        border = x < 8 or x >= 248 or y < 8 or y >= 248
        center = (x - 128) ** 2 + (y - 128) ** 2 < 78 ** 2
        pixels.extend((18, 48, 78, 255) if border else ((241, 178, 35, 255) if center else (28, 92, 145, 255)))

def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

png = b"\x89PNG\r\n\x1a\n"
png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(bytes(pixels), 9))
png += chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png)
PY
install -m 0644 "$appdir/fcm26.png" \
    "$appdir/usr/share/icons/hicolor/256x256/apps/fcm26.png"

if [[ -z "$appimagetool" ]]; then
    mkdir -p "$cache_dir"
    appimagetool="$cache_dir/appimagetool-x86_64.AppImage"
    if [[ ! -x "$appimagetool" ]]; then
        url="https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-x86_64.AppImage"
        echo "Baixando appimagetool em $cache_dir"
        curl -fL --retry 3 -o "$appimagetool.tmp" "$url"
        chmod 0755 "$appimagetool.tmp"
        mv "$appimagetool.tmp" "$appimagetool"
    fi
fi
[[ -x "$appimagetool" ]] || die "appimagetool inválido: $appimagetool"

rm -f "$output"
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$appimagetool" --no-appstream \
    "$appdir" "$output"
chmod 0755 "$output"

echo "AppImage criado: $output"
echo "Tamanho: $(du -h "$output" | cut -f1)"
echo "Os dados do jogo e assets protegidos permanecem fora do pacote."
