#!/usr/bin/env python3
"""Read Backup.bin through pmca's temporary updater shell.

This reboots the camera into firmware-update mode, the same way as
`pmca-console.py updatershell`. Stay at the camera and confirm the prompt
on its screen. The script only reads the backup; it does not change keys.
"""

import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "vendor", "sony-pmca-re"))
sys.path.insert(0, ROOT)


def main(argv):
    if "--yes" not in argv:
        print("Камера уйдёт в режим обновления прошивки и попросит подтверждение на экране.")
        print("Это только чтение Backup.bin. Запускай, когда смотришь на тушку:")
        print("  tools/camera.sh dump-backup --yes backup_original.bin")
        return 2
    args = [arg for arg in argv if arg != "--yes"]
    if len(args) != 1:
        print("usage: dump_backup.py --yes backup_original.bin")
        return 2
    out_path = os.path.abspath(args[0])
    from pmca.commands.usb import updaterShellCommand
    from pmca.platform.backend.usb import UsbPlatformBackend

    holder = {}

    def complete(device):
        backend = UsbPlatformBackend(device)
        backend.start()
        try:
            holder["data"] = backend.getBackupData()
        finally:
            backend.stop()

    updaterShellCommand(complete=complete)
    data = holder.get("data")
    if not data:
        print("Backup.bin не получен.")
        return 1
    with open(out_path, "wb") as handle:
        handle.write(data)
    print("Записан %s (%d байт). Камеру можно выключить и включить снова." % (out_path, len(data)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
