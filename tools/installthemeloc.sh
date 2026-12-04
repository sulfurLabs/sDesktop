#!/bin/sh
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Copyright (c) 2026 sulfurLabs
#
# PROJECT: sDesktop
# FILE: installthemeloc.sh
#

set -eu

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
PROJECT_ROOT="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
DEST="$PROJECT_ROOT/resources"
TMP_DIR=""
STAGE=""
BACKUP=""

cleanup() {
    #if smth goes wrong it switches back to old
    if [ -n "$BACKUP" ] && [ -d "$BACKUP" ] && [ ! -d "$DEST" ]; then
        mv "$BACKUP" "$DEST"
    fi

    if [ -n "$STAGE" ]; then
        rm -rf "$STAGE"
    fi

    if [ -n "$BACKUP" ]; then
        rm -rf "$BACKUP"
    fi

    if [ -n "$TMP_DIR" ] && [ -d "$TMP_DIR" ]; then
        rm -rf "$TMP_DIR"
    fi
}

trap cleanup EXIT
trap 'exit 1' HUP INT TERM

download() {
    if command -v curl >/dev/null 2>&1; then
        curl -fsSL -o "$2" "$1"
    elif command -v wget >/dev/null 2>&1; then
        wget -q -O "$2" "$1"
    elif command -v busybox >/dev/null 2>&1; then
        busybox wget -q -O "$2" "$1"
    else
        echo ":: error: curl or wget is required, please install it"
        exit 1
    fi
}

extract() {
    if ! command -v unzip >/dev/null 2>&1; then
        echo ":: error: unzip is required, please install it"
        exit 1
    fi

    unzip -q "$1" -d "$2"
}

#picks the folder with desktop.pui
find_theme_root() {
    search="$1"
    list="$TMP_DIR/theme-roots"
    best=""
    best_depth=0

    find "$search" -type f -name "desktop.pui" > "$list"

    while IFS= read -r found; do
        [ -n "$found" ] || continue

        dir="$(dirname "$found")"
        depth="$(printf '%s\n' "$dir" | awk -F/ '{ print NF }')"

        if [ -z "$best" ] || [ "$depth" -lt "$best_depth" ]; then
            best="$dir"
            best_depth="$depth"
        fi
    done < "$list"

    printf '%s' "$best"
}

echo "=> enter your theme ZIP URL: "
if ! read -r THEME_URL; then
    echo ":: error: could NOT read the theme URL"
    exit 1
fi

if [ -z "$THEME_URL" ]; then
    echo " + you didnt give me a link; exiting :C"
    exit 1
fi

TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/sdesktop-theme.XXXXXX")"
ZIP="$TMP_DIR/theme.zip"
EXTRACT_DIR="$TMP_DIR/extract"

echo "=> downloading theme..."
download "$THEME_URL" "$ZIP"

echo "=> extracting theme..."
mkdir -p "$EXTRACT_DIR"
extract "$ZIP" "$EXTRACT_DIR"

THEME_ROOT="$(find_theme_root "$EXTRACT_DIR")"
if [ -z "$THEME_ROOT" ] || [ ! -f "$THEME_ROOT/desktop.pui" ]; then
    echo ":: error: the archive does not contain desktop.pui at the theme root"
    exit 1
fi

echo ":: installing theme into $DEST"

PARENT="$(dirname "$DEST")"
mkdir -p "$PARENT"

STAGE="$(mktemp -d "$PARENT/.sdesktop-theme-stage.XXXXXX")"
BACKUP="$PARENT/.sdesktop-theme-backup.$$"

#makes it readable like other folders
chmod 755 "$STAGE"

#copys whole folder
cp -R "$THEME_ROOT"/. "$STAGE"/

if [ ! -f "$STAGE/desktop.pui" ]; then
    echo ":: error: failed to stage the theme"
    exit 1
fi

#now it removes the backup
if [ -d "$DEST" ]; then
    rm -rf "$BACKUP"
    mv "$DEST" "$BACKUP"
fi

if ! mv "$STAGE" "$DEST"; then
    echo ":: error: failed to install the theme"

    if [ -d "$BACKUP" ] && [ ! -d "$DEST" ]; then
        mv "$BACKUP" "$DEST"
    fi

    exit 1
fi

STAGE=""
rm -rf "$BACKUP"
BACKUP=""

echo "=> done"
echo "   theme: $DEST"
