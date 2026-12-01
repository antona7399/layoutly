#!/usr/bin/env bash
set -euo pipefail

version="${1:?version required}"
if [[ ! "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Version must be numeric semantic version: $version" >&2
    exit 2
fi
repo_dir="$(cd -- "$(dirname -- "$0")/../.." && pwd)"
source_dir="/tmp/layoutly-$version"
archive="/tmp/layoutly-$version.tar.gz"
stage_dir="/tmp/layoutly-debian-stage"
output_dir="$repo_dir/build/release-assets"
libdir="lib/$(dpkg-architecture -qDEB_HOST_MULTIARCH)"

mkdir -p "$output_dir"
curl -fsSL "https://github.com/antona7399/layoutly/archive/refs/tags/v${version}.tar.gz" \
    -o "$archive"
tar -xzf "$archive" -C /tmp

"$repo_dir/packaging/build-linux-tree.sh" "$source_dir" "$stage_dir" "$libdir"

package_dir="$stage_dir/DEBIAN"
mkdir -p "$package_dir"

shared_objects=(
    -e "$stage_dir/usr/bin/layoutly-qt"
    -e "$stage_dir/usr/bin/layoutly-tray"
    -e "$stage_dir/usr/bin/layoutly-gnome"
)
while IFS= read -r -d '' file; do
    shared_objects+=(-e "$file")
done < <(find "$stage_dir/usr/lib" -type f \
    \( -name '*.so' -o -name '*.so.*' \) -print0)

library_paths="$(
    for ((i = 1; i < ${#shared_objects[@]}; i += 2)); do
        ldd_output="$(
            LD_LIBRARY_PATH="$stage_dir/usr/$libdir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
                ldd "${shared_objects[i]}"
        )" || exit
        if grep -q 'not found' <<< "$ldd_output"; then
            echo "Unresolved shared library in ${shared_objects[i]}:" >&2
            echo "$ldd_output" >&2
            exit 1
        fi
        printf '%s\n' "$ldd_output"
    done | awk '/=> \// {print $3} /^\// {print $1}' | sort -u
)"

runtime_deps=()
while IFS= read -r path; do
    [[ -n "$path" ]] || continue
    case "$path" in
        "$stage_dir"/*) continue ;;
    esac
    real_path="$(readlink -f "$path")"
    if ! owner="$(dpkg-query -S "$real_path" 2>/dev/null)"; then
        echo "Cannot identify Debian package for shared library: $real_path" >&2
        exit 1
    fi
    package="${owner%%: *}"
    package="${package%:$(dpkg --print-architecture)}"
    runtime_deps+=("$package")
done <<< "$library_paths"

mapfile -t runtime_deps < <(printf '%s\n' "${runtime_deps[@]}" | sort -u)
depends="$(IFS=', '; echo "${runtime_deps[*]}")"
depends+=", fcitx5, hunspell, ibus, python3-gi, qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qt6-wayland"

cat > "$package_dir/control" <<EOF
Package: layoutly
Version: $version
Section: utils
Priority: optional
Architecture: amd64
Maintainer: AutoEdit contributors
Depends: $depends
Description: Keyboard layout correction for Linux desktops
 AutoEdit detects text typed with the wrong keyboard layout and provides
 desktop integrations for GNOME, KDE Plasma, and Hyprland.
EOF

dpkg-deb --root-owner-group --build "$stage_dir" \
    "$output_dir/layoutly_${version}_amd64.deb"
