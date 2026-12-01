#!/usr/bin/env bash
set -euo pipefail

source_dir="$(realpath "${1:?source directory required}")"
stage_dir="$(realpath -m "${2:?staging directory required}")"
libdir="${3:?library directory required}"
libdir="${libdir#/usr/}"

if [[ "$libdir" == "$3" && "$libdir" == /* ]]; then
    echo "Library directory must be under /usr: $3" >&2
    exit 2
fi

build_dir="$source_dir/build"
mkdir -p "$build_dir/fcitx" "$build_dir/qt" "$build_dir/tray"

cmake -S "$source_dir/ime/fcitx5" -B "$build_dir/fcitx" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBDIR="$libdir"
cmake --build "$build_dir/fcitx" --parallel "$(nproc)"

(
    cd "$build_dir/qt"
    qmake6 "$source_dir/layoutly.pro"
    make --jobs="$(nproc)"
)

(
    cd "$build_dir/tray"
    qmake6 "$source_dir/qt/tray.pro"
    make --jobs="$(nproc)"
)

gcc -std=c11 -Wall -Wextra -I"$source_dir/core" \
    $(pkg-config --cflags gtk4) "$source_dir/gnome/main.c" \
    -L"$build_dir/fcitx" -llayoutly_core \
    $(pkg-config --libs gtk4) \
    -o "$build_dir/layoutly-gnome"

mkdir -p "$stage_dir"
DESTDIR="$stage_dir" cmake --install "$build_dir/fcitx"
install -Dm755 "$build_dir/qt/layoutly-qt" "$stage_dir/usr/bin/layoutly-qt"
install -Dm755 "$build_dir/tray/layoutly-tray" "$stage_dir/usr/bin/layoutly-tray"
install -Dm755 "$build_dir/layoutly-gnome" "$stage_dir/usr/bin/layoutly-gnome"
install -Dm755 "$source_dir/pkgbuild/layoutly" "$stage_dir/usr/bin/layoutly"
install -Dm755 "$source_dir/pkgbuild/layoutly-activate" \
    "$stage_dir/usr/bin/layoutly-activate"
install -Dm755 "$source_dir/ime/ibus/engine.py" \
    "$stage_dir/usr/lib/layoutly/ibus-engine"
install -Dm644 "$source_dir/ime/ibus/layoutly.xml" \
    "$stage_dir/usr/share/ibus/component/layoutly.xml"
install -Dm644 "$source_dir/pkgbuild/layoutly-activate.service" \
    "$stage_dir/usr/lib/systemd/user/layoutly-activate.service"
install -Dm644 "$source_dir/pkgbuild/layoutly-tray.service" \
    "$stage_dir/usr/lib/systemd/user/layoutly-tray.service"

for desktop in layoutly layoutly-gnome layoutly-hyprland layoutly-kde-plasma; do
    install -Dm644 "$source_dir/pkgbuild/$desktop.desktop" \
        "$stage_dir/usr/share/applications/$desktop.desktop"
done

install -Dm644 "$source_dir/pkgbuild/layoutly.svg" \
    "$stage_dir/usr/share/icons/hicolor/scalable/apps/layoutly.svg"
install -Dm644 "$source_dir/LICENSE" \
    "$stage_dir/usr/share/licenses/layoutly/LICENSE"
install -Dm644 "$source_dir/README.md" \
    "$stage_dir/usr/share/doc/layoutly/README.md"
