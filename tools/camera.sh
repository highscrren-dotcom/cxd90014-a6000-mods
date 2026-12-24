#!/bin/bash
# Talks to a Sony camera that is already in USB MTP or mass-storage mode.
# dump-backup reboots the body into the updater. Do not run it unattended.
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
PMCA="$ROOT/vendor/sony-pmca-re"
PY=/usr/bin/python3.14
export PYTHONPATH="$ROOT/.pydeps${PYTHONPATH:+:$PYTHONPATH}"
APK="$ROOT/SovietLensApp/dist/SovietLensAssistant.apk"

ensure_venv() {
    if ! "$PY" -c 'import usb, yaml, axmlparserpy' >/dev/null 2>&1; then
        echo "Нет библиотек pmca в $ROOT/.pydeps" >&2
        exit 1
    fi
}

usage() {
    cat << EOF
Использование:
  tools/camera.sh info
  tools/camera.sh install-tweak
  tools/camera.sh install-apk
  tools/camera.sh dump-backup --yes backup_original.bin
EOF
}

cmd=${1:-}
case "$cmd" in
    info)
        ensure_venv
        (cd "$PMCA" && "$PY" pmca-console.py info)
        ;;
    install-tweak)
        ensure_venv
        (cd "$PMCA" && "$PY" pmca-console.py install -a com.github.ma1co.openmemories.tweak)
        ;;
    install-apk)
        ensure_venv
        if [ ! -f "$APK" ]; then
            echo "Сначала собери APK: SovietLensApp/docker-build.sh" >&2
            exit 1
        fi
        (cd "$PMCA" && "$PY" pmca-console.py install -f "$APK")
        ;;
    dump-backup)
        ensure_venv
        shift
        "$PY" "$ROOT/tools/dump_backup.py" "$@"
        ;;
    *)
        usage
        exit 1
        ;;
esac
