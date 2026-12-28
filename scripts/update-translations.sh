#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Refresh the Qt Linguist source file from the C++ and QML sources.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
lupdate_bin=${LUPDATE:-}
if [ -z "$lupdate_bin" ]; then
    for candidate in lupdate-qt6 lupdate6 lupdate; do
        if command -v "$candidate" >/dev/null 2>&1; then
            lupdate_bin=$candidate
            break
        fi
    done
fi
if [ -z "$lupdate_bin" ]; then
    printf '%s\n' 'lupdate (Qt 6 Linguist tools) is required.' >&2
    exit 1
fi
cd "$root"
"$lupdate_bin" -locations none -no-obsolete src qml -ts translations/luzroja_es.ts
