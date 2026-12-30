#!/usr/bin/env bash
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Copyright (c) 2026 sulfurLabs
#
# PROJECT: sDesktop
# FILE: buildimage.sh
#

set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
PROJECT_ROOT="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
CONFIG_FILE="$PROJECT_ROOT/sdesktop.conf"

if [ ! -f "$CONFIG_FILE" ]; then
    echo "error: $CONFIG_FILE not found"
    exit 1
fi

. "$CONFIG_FILE"

SRC_DCONFIG="$PROJECT_ROOT/$S5_RESOURCE_DCONFIG"
SRC_PCHECK="$PROJECT_ROOT/$S5_RESOURCE_PCHECK"
PCHECK_ROOT="${S5_SYSTEM_RESOURCE_SULFUROS#/}/libp"
OUT_DIR="$PROJECT_ROOT/build"
OUT_DCONFIG="$OUT_DIR/$S5_ARCHIVE_DCONFIG"
OUT_PCHECK="$OUT_DIR/$S5_ARCHIVE_PCHECK"

CPIO="cpio"
if [ "$(uname -s)" = "Darwin" ] && command -v gcpio >/dev/null 2>&1; then
    CPIO="gcpio"
fi

if [ ! -d "$SRC_DCONFIG" ]; then
    echo "error: $SRC_DCONFIG not found"
    exit 1
fi

if [ ! -d "$SRC_PCHECK" ]; then
    echo "error: $SRC_PCHECK not found"
    exit 1
fi

TMP_DIR=""

cleanup() {
    if [ -n "$TMP_DIR" ] && [ -d "$TMP_DIR" ]; then
        rm -rf "$TMP_DIR"
    fi
}

trap cleanup EXIT
trap 'exit 1' HUP INT TERM

TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/sdesktop-image.XXXXXX")"

make_archive() {
    src="$1"
    dest="$2"
    root="$3"
    stage="$TMP_DIR/stage"
    archive="$TMP_DIR/archive.cpio"

    rm -rf "$stage"
    mkdir -p "$stage/$root"
    cp -R "$src"/. "$stage/$root"/

    (
        cd "$stage"

        find . \
            \( -name ".DS_Store" \
            -o -name "._*" \
            -o -name ".Spotlight-V100" \
            -o -name ".Trashes" \
            -o -name ".fseventsd" \
            -o -name ".TemporaryItems" \
            -o -name ".VolumeIcon.icns" \
            -o -name ".AppleDouble" \) -prune -o -print \
        | sort \
        | "$CPIO" -o -H newc -R 0:0
    ) > "$archive"

    mkdir -p "$(dirname -- "$dest")"
    mv "$archive" "$dest"
}

make_archive "$SRC_DCONFIG" "$OUT_DCONFIG" "users/pc/.config/desktop"
make_archive "$SRC_PCHECK" "$OUT_PCHECK" "$PCHECK_ROOT"
