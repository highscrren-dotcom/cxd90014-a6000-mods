#!/usr/bin/env python3
"""Compile, link, test, and verify freestanding /usr/lib/libsoviet.so."""

from __future__ import annotations

import hashlib
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC_DIR = ROOT / "src/soviet"
BUILD = ROOT / "build"
OUT_SO = BUILD / "libsoviet.so"
TEST_BIN = BUILD / "test_soviet"
MAX_SO_BYTES = 32 * 1024

SOURCES = (
    SRC_DIR / "soviet_profiles.c",
    SRC_DIR / "libsoviet.c",
)

CFLAGS = (
    "--target=armv7a-none-linux-gnueabi",
    "-mcpu=cortex-a5",
    "-mthumb",
    "-mfloat-abi=soft",
    "-fPIC",
    "-fvisibility=hidden",
    "-O2",
    "-ffreestanding",
    "-fno-builtin",
    "-fno-stack-protector",
    "-fno-asynchronous-unwind-tables",
    "-Wall",
    "-Wextra",
    "-Werror",
)

LDFLAGS = (
    "-shared",
    "-nostdlib",
    "-Bsymbolic",
    "--hash-style=both",
    "--no-rosegment",
    "-z", "norelro",
    "-z", "noexecstack",
    "-z", "max-page-size=0x8000",
    "-soname", "libsoviet.so",
)

VFP_RE = re.compile(r"\b(vldr|vstr|vmov|vpush|vpop|vadd|vsub|vmul|vdiv|vcvt|vcmp)\b")
HWDIV_RE = re.compile(r"\b(udiv|sdiv)\b")


def run(cmd: list[str]) -> str:
    proc = subprocess.run(cmd, check=False, text=True, capture_output=True)
    if proc.returncode != 0:
        sys.stderr.write(proc.stdout)
        sys.stderr.write(proc.stderr)
        raise SystemExit(f"command failed ({proc.returncode}): {' '.join(cmd)}")
    return proc.stdout


def run_host_tests() -> None:
    BUILD.mkdir(parents=True, exist_ok=True)
    run([
        "gcc",
        "-Wall", "-Wextra", "-Werror", "-O2",
        "-DSOVIET_HOST_TEST",
        f"-I{SRC_DIR}",
        str(SRC_DIR / "soviet_profiles.c"),
        str(SRC_DIR / "libsoviet.c"),
        str(SRC_DIR / "test_soviet.c"),
        "-o", str(TEST_BIN),
    ])
    out = run([str(TEST_BIN)])
    print(out.strip(), flush=True)


def build_arm_so() -> None:
    BUILD.mkdir(parents=True, exist_ok=True)
    objs: list[Path] = []
    for src in SOURCES:
        obj = BUILD / f"{src.stem}.arm.o"
        run(["clang", *CFLAGS, f"-I{SRC_DIR}", "-c", str(src), "-o", str(obj)])
        objs.append(obj)
    run(["ld.lld", *LDFLAGS, *(str(o) for o in objs), "-o", str(OUT_SO)])


def verify_arm_so() -> None:
    size = OUT_SO.stat().st_size
    if size <= 0 or size >= MAX_SO_BYTES:
        raise SystemExit(f"libsoviet.so size {size} out of bounds (1..{MAX_SO_BYTES - 1})")

    undef = run(["llvm-nm", "-u", str(OUT_SO)]).strip()
    if undef:
        raise SystemExit(f"libsoviet.so has undefined symbols:\n{undef}")

    dyn_syms = run(["llvm-nm", "-D", "--defined-only", str(OUT_SO)]).strip()
    dyn_lines = [line.strip() for line in dyn_syms.splitlines() if line.strip()]
    if len(dyn_lines) != 1 or not re.search(r"^[0-9a-fA-F]+\s+T\s+soviet_init$", dyn_lines[0]):
        raise SystemExit(
            f"libsoviet.so must export ONLY Thumb soviet_init, got:\n{dyn_syms}"
        )

    # Confirm soviet_init has Thumb function symbol bit set in raw ELF st_value
    sym_info = run(["llvm-readelf", "-s", str(OUT_SO)])
    m = re.search(r"\s([0-9a-fA-F]{8})\s+\d+\s+FUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+soviet_init\b", sym_info)
    if not m or (int(m.group(1), 16) & 1) != 1:
        raise SystemExit(f"soviet_init is not a Thumb (odd st_value) global FUNC:\n{sym_info}")

    phdrs = run(["llvm-readelf", "-l", str(OUT_SO)])
    loads = re.findall(r"^\s*LOAD\s+.*?(R E|RW)\s+(0x[0-9a-fA-F]+)\s*$", phdrs, re.M)
    if len(loads) != 2 or loads[0] != ("R E", "0x8000") or loads[1] != ("RW", "0x8000"):
        raise SystemExit(f"unexpected PT_LOAD layout:\n{phdrs}")
    if "GNU_RELRO" in phdrs:
        raise SystemExit(f"libsoviet.so must not emit PT_GNU_RELRO:\n{phdrs}")

    relocs = run(["llvm-readelf", "-r", str(OUT_SO)])
    for line in relocs.splitlines():
        if re.match(r"^[0-9a-fA-F]{8}\s+", line) and "R_ARM_RELATIVE" not in line:
            raise SystemExit(f"unexpected relocation in libsoviet.so:\n{line}")

    dis = run(["llvm-objdump", "-d", "--mattr=+hwdiv", str(OUT_SO)])
    bad_hw = [line.strip() for line in dis.splitlines() if HWDIV_RE.search(line)]
    if bad_hw:
        raise SystemExit("forbidden udiv/sdiv in libsoviet.so:\n" + "\n".join(bad_hw))
    bad_vfp = [line.strip() for line in dis.splitlines() if VFP_RE.search(line)]
    if bad_vfp:
        raise SystemExit("forbidden VFP/NEON in libsoviet.so:\n" + "\n".join(bad_vfp))

    digest = hashlib.sha256(OUT_SO.read_bytes()).hexdigest()
    print(f"build/libsoviet.so size={size} sha256={digest}", flush=True)
    print("gates OK: 0 undef, Thumb soviet_init, 2 PT_LOAD (0x8000), no RELRO, R_ARM_RELATIVE only, 0 hwdiv, 0 VFP", flush=True)


def main() -> None:
    run_host_tests()
    build_arm_so()
    verify_arm_so()


if __name__ == "__main__":
    main()
