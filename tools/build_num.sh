#!/bin/bash

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
PROJECT_ROOT="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
CONFIG_FILE="$PROJECT_ROOT/sdesktop.conf"

if [ ! -f "$CONFIG_FILE" ]; then
    echo "error: $CONFIG_FILE not found"
    exit 1
fi

. "$CONFIG_FILE"

BUILD_FILE="$PROJECT_ROOT/.build"
OUT_FILE="$PROJECT_ROOT/$S5_RESOURCE_PCHECK/std.px"

# build number
if [ -f "$BUILD_FILE" ]; then
    n=$(cat "$BUILD_FILE")
else
    n=0
fi

n=$((n+1))
echo $n > "$BUILD_FILE"

# date
YEAR=$(date +%y)
MONTH_STR=$(date +%b)
DAY=$(date +%d)

# month mapping
case $MONTH_STR in
    Jan) M="JY" ;;
    Feb) M="FY" ;;
    Mar) M="MH" ;;
    Apr) M="AL" ;;
    May) M="MY" ;;
    Jun) M="JE" ;;
    Jul) M="JY" ;;
    Aug) M="AT" ;;
    Sep) M="SR" ;;
    Oct) M="OR" ;;
    Nov) M="NR" ;;
    Dec) M="DR" ;;
esac

VER1="0.1.0"
VER2="0-1"
#                  VER....
BUILD="${YEAR}${M}.${VER2}.${n}"

echo "[BUILDGEN] build = $BUILD"

# write header
cat > "$OUT_FILE" <<EOF
@SetImp "std"

@Include "pcheck.px"
@Include "components.px"

@Define sDver "$VER1" //normal version number
@Define sDverb "$VER2" //build styled version
@Define sDbuild "$BUILD"

EOF
