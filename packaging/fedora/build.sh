#!/usr/bin/env bash
set -euo pipefail

version="${1:?version required}"
if [[ ! "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Version must be numeric semantic version: $version" >&2
    exit 2
fi
repo_dir="$(cd -- "$(dirname -- "$0")/../.." && pwd)"
topdir="/tmp/layoutly-rpmbuild"
output_dir="$repo_dir/build/release-assets"

mkdir -p "$topdir"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS} "$output_dir"
cp "$repo_dir/packaging/fedora/layoutly.spec" "$topdir/SPECS/layoutly.spec"
cp "$repo_dir/packaging/build-linux-tree.sh" "$topdir/SOURCES/build-linux-tree.sh"
curl -fsSL "https://github.com/antona7399/layoutly/archive/refs/tags/v${version}.tar.gz" \
    -o "$topdir/SOURCES/layoutly-${version}.tar.gz"

rpmbuild -bb \
    --define "_topdir $topdir" \
    --define "pkg_version $version" \
    "$topdir/SPECS/layoutly.spec"

rpm_file="$(find "$topdir/RPMS" -type f -name "layoutly-${version}-1*.rpm" -print -quit)"
test -n "$rpm_file"
cp "$rpm_file" "$output_dir/layoutly-${version}-1.x86_64.rpm"
