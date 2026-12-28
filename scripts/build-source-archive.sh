#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Build a reproducible source archive from the committed tree.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
version=$(sed -n 's/^project(LuzRoja VERSION \([^ ]*\).*/\1/p' "$root/CMakeLists.txt")
if [ -z "$version" ]; then
    printf '%s\n' 'Could not read the project version from CMakeLists.txt.' >&2
    exit 1
fi
out_dir=${1:-"$root/dist"}
epoch=${SOURCE_DATE_EPOCH:-1798416000}
name="luzroja-$version"
stage=$(mktemp -d "${TMPDIR:-/tmp}/luzroja-archive-XXXXXX")
trap 'rm -rf "$stage"' EXIT INT TERM
mkdir -p "$stage/$name" "$out_dir"
git -C "$root" archive --format=tar HEAD | tar -x -C "$stage/$name"
tar --sort=name --mtime="@$epoch" --owner=0 --group=0 --numeric-owner \
    -cf - -C "$stage" "$name" | gzip -n -9 > "$out_dir/$name.tar.gz"
printf '%s\n' "$out_dir/$name.tar.gz"
