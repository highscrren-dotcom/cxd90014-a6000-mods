#!/bin/bash
# Печатает команды ручной прошивки и чек-лист.
# pmca-console и updatershell отсюда не вызываются: прошивку набирает человек.
set -euo pipefail

if [ "$#" -gt 0 ]; then
    echo "Прошивка из этого скрипта не запускается." >&2
    echo >&2
fi

cat << 'EOF'
Чек-лист перед прошивкой:
1) Батарея 100%
2) USB Mass Storage
3) Надежный кабель

Поднять камеру заводским образом 3.31 (выше текущей 3.30): pmca-console firmware -f release/Firmware_ILCE6000_stock_recovery_3.31.dat
Прошить патч 3.32 (PANORAMA Soviet Mode + libsoviet.so): pmca-console firmware -f release/Firmware_ILCE6000_patched_3.32.dat
Откат на заводскую после 3.32: pmca-console firmware -f release/Firmware_ILCE6000_stock_recovery_3.33.dat
EOF

if [ "$#" -gt 0 ]; then
    exit 1
fi
