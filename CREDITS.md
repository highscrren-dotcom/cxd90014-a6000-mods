# Credits & Acknowledgments

This repository contains **only original source code, build scripts, SWD recovery configs, and technical documentation**. No Sony copyrighted firmware images or proprietary binaries are included.

All firmware unpacking, USB flashing, and Android app SDK foundations come from the open-source projects created by **@ma1co** (all licensed under the MIT License) and included here as pinned Git submodules:

| Upstream Project | Author | License | Pinned Commit | Role in This Repo |
| --- | --- | --- | --- | --- |
| [ma1co/fwtool.py](https://github.com/ma1co/fwtool.py) | ma1co | MIT | `cdba742b73eed5981480c326aeb30033aabf0223` | `FDAT` (`CXD90014`) unpack/pack and firmware format research |
| [ma1co/Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE) | ma1co | MIT | `a82f5baaa8e9c3d9f28f94699e860fb2e48cc8e0` | USB flashing (`pmca-console.py firmware`) and camera app installation |
| [ma1co/OpenMemories-Framework](https://github.com/ma1co/OpenMemories-Framework) | ma1co | MIT | `f8df3504d8684433a331ee869e64f67cc8be9730` | Java SDK and Sony stubs used by `SovietLensApp` |

Additional tools referenced in the workflow:

- [OpenMemories-Tweak](https://github.com/ma1co/OpenMemories-Tweak) (ma1co, MIT) — unlocking protected settings and video limit on Sony cameras.
- [Flipper Zero](https://github.com/flipperdevices/flipperzero-firmware) (`dap_link.fap` CMSIS-DAP bridge) & [OpenOCD](https://openocd.org/) — hardware SWD unbrick recovery (`tools/swd/`).
- [ExifTool](https://exiftool.org/) — desktop EXIF tagging for vintage lenses (`tools/apply_soviet_exif.py`).
