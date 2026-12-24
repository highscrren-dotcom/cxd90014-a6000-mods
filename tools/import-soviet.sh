#!/bin/bash
# Find a mounted SD card that still has SOVIET_LENS.csv, write EXIF, then
# rename the log so the next import does not touch those frames again.
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SCRIPT="$ROOT/tools/apply_soviet_exif.py"
found=0

add_dirs() {
    local pattern
    for pattern in "$@"; do
        [ -d "$pattern" ] || continue
        local entry
        for entry in "$pattern"/*; do
            [ -d "$entry" ] || continue
            if [ -f "$entry/SOVIET_LENS.csv" ]; then
                printf '%s\n' "$entry"
            fi
        done
    done
}

cards=$(
    {
        if [ -n "${USER:-}" ]; then
            add_dirs "/run/media/$USER" "/media/$USER"
        fi
        add_dirs /run/media /media /mnt
    } | awk '!seen[$0]++'
)

if [ -z "$cards" ]; then
    echo "Карта с SOVIET_LENS.csv не примонтирована." >&2
    exit 1
fi

while IFS= read -r sd; do
    echo "Найдена карта с логом оптики: $sd"
    python3 "$SCRIPT" --archive "$sd"
    found=1
done << EOF
$cards
EOF

exit $((1 - found))
