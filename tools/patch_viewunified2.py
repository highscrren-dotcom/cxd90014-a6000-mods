#!/usr/bin/env python3
"""Build viewUnified2.so.patched (3.30) with thin trampolines to /usr/lib/libsoviet.so.

The reference file is only read. The patched image keeps the exact same size
and ELF headers. Trampoline code sits in the print-only .rodata cave starting
at 0x39634C and strictly stops before 0x39680F. Every blx that used to print
those strings becomes nop.w.
"""

from __future__ import annotations

import hashlib
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = (
    ROOT
    / "firmware/unpacked-3.21/firmware.tar_unpacked/0700_part_image/dev"
    / "nflasha15_unpacked_unpacked/lib/viewUnified2.so"
)
OUT = SRC.with_name("viewUnified2.so.patched")
ASM = Path(__file__).with_name("viewunified2_hooks.S")
LD = Path(__file__).with_name("viewunified2_hooks.ld")

FILE_SIZE = 4_953_524
SHA256 = "7fbfa8539717ba3dca0cb5a82cf976b50a2b97443972fe321a064cbb09a75588"
CAVE = 0x39634C
# Next string after ModeDialStatus ERROR. Code must stop before it.
CAVE_LIMIT = 0x39680F
STATE = 0x4CAFE0
STATE_LIMIT = 0x4CB000
BASE_VMA = 0x00000000

# File bytes of every blx 0xE7E9C whose format string sits in the cave.
NOP_SITES = {
    0x1700A6: bytes.fromhex("77f7faee"),
    0x1700D0: bytes.fromhex("77f7e4ee"),
    0x170116: bytes.fromhex("77f7c2ee"),
    0x1701D4: bytes.fromhex("77f762ee"),
    0x1701E0: bytes.fromhex("77f75cee"),
    0x170202: bytes.fromhex("77f74cee"),
    0x17020E: bytes.fromhex("77f746ee"),
    0x170230: bytes.fromhex("77f734ee"),
    0x17023C: bytes.fromhex("77f72eee"),
    0x170262: bytes.fromhex("77f71cee"),
    0x170284: bytes.fromhex("77f70aee"),
    0x1702CE: bytes.fromhex("77f7e6ed"),
    0x1702F0: bytes.fromhex("77f7d4ed"),
    0x170300: bytes.fromhex("77f7cced"),
    0x17031E: bytes.fromhex("77f7beed"),
    0x170330: bytes.fromhex("77f7b4ed"),
    0x170342: bytes.fromhex("77f7aced"),
    0x170358: bytes.fromhex("77f7a0ed"),
    0x17036E: bytes.fromhex("77f796ed"),
    0x170380: bytes.fromhex("77f78ced"),
    0x1703B0: bytes.fromhex("77f774ed"),
    0x1703C2: bytes.fromhex("77f76ced"),
    0x1703D4: bytes.fromhex("77f762ed"),
    0x1703E6: bytes.fromhex("77f75aed"),
    0x170412: bytes.fromhex("77f744ed"),
    0x170424: bytes.fromhex("77f73aed"),
    0x1704B2: bytes.fromhex("77f7f4ec"),
}
NOP_W = bytes.fromhex("aff30080")

# Exact 13 trampoline sites verified against stock 3.21 viewUnified2.so
TRAMPOLINES = (
    (0x19F0E6, bytes.fromhex("d4f81407"), "hook_dial"),
    (0x12E730, bytes.fromhex("98b500af"), "hook_stlrec_entry"),
    (0x139744, bytes.fromhex("b0b582b0"), "hook_stlrec_dial"),
    (0x12E890, bytes.fromhex("98b500af"), "hook_stlrec_exit"),
    (0x147BBC, bytes.fromhex("b0b50546"), "hook_stlrec_dtor"),
    (0x2D66EC, bytes.fromhex("2de9f043"), "hook_fval"),
    (0x2BBE1E, bytes.fromhex("1af0f3fa"), "hook_fval_dtor"),
    (0x182400, bytes.fromhex("2de9f843"), "hook_func_event"),
    (0x244E60, bytes.fromhex("2de9f041"), "hook_aperture_shift"),
    (0x1B2DC8, bytes.fromhex("90b585b0"), "hook_step"),
    (0x1B2B60, bytes.fromhex("2de9f04f"), "hook_getAp"),
    (0x2D3800, bytes.fromhex("2de9f04f"), "hook_scale"),
    (0x19B3E8, bytes.fromhex("b0b586b0"), "hook_icon"),
)

# Retired / untouched sites that MUST remain 100% stock bytes in both stock & patched
MUST_STAY_STOCK = (
    (0x147FD4, bytes.fromhex("40f2aa23")),  # ViewStlrec::ProductAction movw r3, #0x2aa
    (0x147FD8, bytes.fromhex("b0b50446")),  # ViewStlrec::ProductAction prologue (retired hook_key)
    (0x1AA9B6, bytes.fromhex("9a4204d0")),  # CmnViewRemoteUtil close (retired wheel_close)
    (0x1AA9F8, bytes.fromhex("9a4204d0")),  # CmnViewRemoteUtil open (retired wheel_open)
    (0x2BE428, bytes.fromhex("f0b58fb0")),  # Playback ACT_LabelFVal::update
    (0x2C327A, bytes.fromhex("fbf779f8")),  # Playback ACT_LabelFVal destructor
)

# Confirm displaced bl 0x2D6408 target in ACT_IconIris::~ACT_IconIris is an empty stub
EMPTY_DTOR_STUB = (0x2D6408, bytes.fromhex("80b500af80bd"))

CAVE_MARKERS = {
    0x39634C: b"[ViewRootPowerSw]hasPanel",
    0x39650C: b"[ViewRootPowerSw] Backup Read Success Bk",
    0x396671: b"[ViewRootPowerSw]PROGRAM Open",
    0x3967E9: b"[ViewRootPowerSw]ModeDialStatus ERROR",
}

EXPECTED_HOST_OFFSETS = (
    0x000E8D20,  # +0x04 dlopen@plt (ARM)
    0x000E72E4,  # +0x08 dlsym@plt (ARM)
    0x000EA2E8,  # +0x0C snprintf@plt (ARM)
    0x000E6F14,  # +0x10 ViewBase::getWidget@plt (ARM)
    0x000E8268,  # +0x14 Check_PAS_Panel@plt (ARM)
    0x001EBFB5,  # +0x18 PAS_FooterGuide zero-arg factory (Thumb)
    0x002F51C1,  # +0x1C PAS_FooterGuide::~PAS_FooterGuide D1 (Thumb)
    0x000E7090,  # +0x20 Widget::getParent@plt (ARM)
    0x000E8F1C,  # +0x24 Widget::setParent@plt (ARM)
    0x000E6900,  # +0x28 LayoutableWidgetBase::setDispState@plt (ARM)
    0x000E7664,  # +0x2C GEN_Label::setTextDirect@plt (ARM)
    0x000EA7C4,  # +0x30 GEN_Label::setAutoLine@plt (ARM)
    0x000E8ECC,  # +0x34 GEN_Label::setLineGap@plt (ARM)
    0x000E77B8,  # +0x38 GEN_Label::setFontSize@plt (ARM)
    0x000EA418,  # +0x3C GEN_Label::setSize@plt (ARM)
    0x000EAC08,  # +0x40 GEN_Icon::setSize@plt (ARM)
    0x000E80C0,  # +0x44 Widget::setSize@plt (ARM)
    0x000E9668,  # +0x48 Widget::setLocalPos@plt (ARM)
    0x000E821C,  # +0x4C Widget::getLocalPos@plt (ARM)
    0x002D6655,  # +0x50 ACT_IconIris style update (Thumb)
    0x002D66ED,  # +0x54 ACT_IconIris::update (Thumb)
    0x000E9D28,  # +0x58 CmnViewProcessDataMgr::C1@plt (ARM)
    0x000E7EA8,  # +0x5C CmnViewProcessDataMgr::D1@plt (ARM)
    0x001C0EB5,  # +0x60 getExposureModeActVal (Thumb)
    0x004ABF14,  # +0x64 icon_table
    0x004CAFE8,  # +0x68 active_flag_ptr
)


def encode_bw(src: int, dst: int) -> bytes:
    off = dst - (src + 4)
    if off & 1 or off < -(1 << 24) or off >= (1 << 24):
        raise ValueError(f"b.w range {src:#x} -> {dst:#x}")
    if off < 0:
        off += 1 << 25
    s = (off >> 24) & 1
    i1 = (off >> 23) & 1
    i2 = (off >> 22) & 1
    imm10 = (off >> 12) & 0x3FF
    imm11 = (off >> 1) & 0x7FF
    j1 = ((~i1) & 1) ^ s
    j2 = ((~i2) & 1) ^ s
    hw1 = 0xF000 | (s << 10) | imm10
    hw2 = 0x8000 | (j1 << 13) | (1 << 12) | (j2 << 11) | imm11
    return struct.pack("<HH", hw1, hw2)


def encode_mov16(reg: int, imm16: int, movt: bool) -> bytes:
    imm4 = (imm16 >> 12) & 0xF
    i = (imm16 >> 11) & 1
    imm3 = (imm16 >> 8) & 7
    imm8 = imm16 & 0xFF
    hw1 = (0xF2C0 if movt else 0xF240) | (i << 10) | imm4
    hw2 = (imm3 << 12) | ((reg & 0xF) << 8) | imm8
    return struct.pack("<HH", hw1, hw2)


def patch_la(blob: bytearray, la_addr: int, reg: int, target: int) -> None:
    off = la_addr - CAVE
    add = blob[off + 8 : off + 10]
    expect = bytes((0x78 | reg, 0x44))
    if add != expect:
        raise AssertionError(f"LA at {la_addr:#x} is not add r{reg}, pc ({add.hex()})")
    if (la_addr + 8) & 3:
        raise AssertionError(f"LA add at {la_addr + 8:#x} is not word aligned")
    pc = la_addr + 12
    delta = (target - pc) & 0xFFFFFFFF
    blob[off : off + 4] = encode_mov16(reg, delta & 0xFFFF, False)
    blob[off + 4 : off + 8] = encode_mov16(reg, delta >> 16, True)
    if (delta + pc) & 0xFFFFFFFF != target:
        raise AssertionError("LA delta does not resolve")


def run(cmd: list[str]) -> None:
    proc = subprocess.run(cmd, check=False, text=True, capture_output=True)
    if proc.returncode != 0:
        sys.stderr.write(proc.stdout)
        sys.stderr.write(proc.stderr)
        raise SystemExit(f"command failed: {' '.join(cmd)}")


def assemble(work: Path) -> tuple[bytes, dict[str, int]]:
    obj = work / "hooks.o"
    elf = work / "hooks.elf"
    run(
        [
            "llvm-mc",
            "-triple=thumbv7-none-eabi",
            "-mcpu=cortex-a5",
            "-filetype=obj",
            "-o",
            str(obj),
            str(ASM),
        ]
    )
    run(["lld", "-flavor", "gnu", "-T", str(LD), "-o", str(elf), str(obj)])
    syms: dict[str, int] = {}
    proc = subprocess.run(
        ["llvm-nm", str(elf)], check=True, text=True, capture_output=True
    )
    for line in proc.stdout.splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[1].lower() in {"t", "T"}:
            syms[parts[2]] = int(parts[0], 16) & ~1
    data = elf.read_bytes()
    e_shoff = struct.unpack_from("<I", data, 32)[0]
    e_shentsize = struct.unpack_from("<H", data, 46)[0]
    e_shnum = struct.unpack_from("<H", data, 48)[0]
    e_shstr = struct.unpack_from("<H", data, 50)[0]

    def shdr(index: int) -> tuple[int, ...]:
        return struct.unpack_from("<IIIIIIIIII", data, e_shoff + index * e_shentsize)

    shstr = shdr(e_shstr)[4]
    blob = None
    for index in range(e_shnum):
        name_off, _, _, addr, offset, size, *_ = shdr(index)
        name = data[shstr + name_off : data.index(b"\x00", shstr + name_off)]
        if name == b".text":
            if addr != CAVE:
                raise AssertionError(f"cave linked at {addr:#x}, expected {CAVE:#x}")
            blob = data[offset : offset + size]
    if blob is None:
        raise AssertionError("linked cave has no .text")
    return blob, syms


def assert_original(blob: bytes, addr: int, expect: bytes) -> None:
    got = blob[addr : addr + len(expect)]
    if got != expect:
        raise AssertionError(f"{addr:#x}: expected {expect.hex()} got {got.hex()}")


def objdump(
    path: Path,
    start: int,
    stop: int,
    all_sections: bool = False,
    mattr: str | None = None,
) -> str:
    cmd = ["llvm-objdump", "-D" if all_sections else "-d", "--triple=thumbv7"]
    if mattr:
        cmd.append(f"--mattr={mattr}")
    cmd.extend([f"--start-address={start:#x}", f"--stop-address={stop:#x}", str(path)])
    proc = subprocess.run(cmd, check=True, text=True, capture_output=True)
    return proc.stdout


def main() -> None:
    assert STATE + 12 <= STATE_LIMIT, "state slot overflows 0x4CB000 wall"
    assert len(NOP_SITES) == 27, f"expected 27 NOP_SITES, got {len(NOP_SITES)}"
    assert len(TRAMPOLINES) == 13, f"expected 13 TRAMPOLINES, got {len(TRAMPOLINES)}"
    assert len(EXPECTED_HOST_OFFSETS) == 26, f"expected 26 host_offsets, got {len(EXPECTED_HOST_OFFSETS)}"
    work = ROOT / "build"
    work.mkdir(exist_ok=True)
    cave, syms = assemble(work)
    cave_buf = bytearray(cave)
    if CAVE + len(cave_buf) >= CAVE_LIMIT:
        raise AssertionError(
            f"cave ends at {CAVE + len(cave_buf):#x}, must be strictly < {CAVE_LIMIT:#x}"
        )
    patch_la(cave_buf, syms["la_state"], 0, STATE)
    patch_la(cave_buf, syms["la_base"], 0, BASE_VMA)

    original = SRC.read_bytes()
    if len(original) != FILE_SIZE:
        raise AssertionError(f"size {len(original)} != {FILE_SIZE}")
    digest = hashlib.sha256(original).hexdigest()
    if digest != SHA256:
        raise AssertionError(f"SHA-256 {digest}")
    for addr, text in CAVE_MARKERS.items():
        assert_original(original, addr, text)
    for addr, expect in NOP_SITES.items():
        assert_original(original, addr, expect)
    for addr, expect, _name in TRAMPOLINES:
        assert_original(original, addr, expect)
    assert_original(original, EMPTY_DTOR_STUB[0], EMPTY_DTOR_STUB[1])
    for addr, expect in MUST_STAY_STOCK:
        assert_original(original, addr, expect)

    patched = bytearray(original)
    patched[CAVE : CAVE + len(cave_buf)] = cave_buf
    for addr in NOP_SITES:
        patched[addr : addr + 4] = NOP_W
    for addr, _expect, name in TRAMPOLINES:
        patched[addr : addr + 4] = encode_bw(addr, syms[name])

    if len(patched) != FILE_SIZE:
        raise AssertionError("patched size changed")
    if patched[:0x34] != original[:0x34]:
        raise AssertionError("ELF header changed")
    if patched[0x4B9050:] != original[0x4B9050:]:
        raise AssertionError("bytes after the loadable image changed")

    OUT.write_bytes(patched)
    report = verify_image(Path(OUT), syms, len(cave_buf))
    sys.stdout.write(report)


def verify_image(path: Path, syms: dict[str, int], cave_len: int) -> str:
    image = path.read_bytes()
    digest = hashlib.sha256(image).hexdigest()
    lines = [
        f"wrote {path}",
        f"size {len(image)} sha256 {digest}",
        f"cave {cave_len} bytes {CAVE:#x}..{CAVE + cave_len:#x} (headroom {CAVE_LIMIT - (CAVE + cave_len)} bytes)",
    ]
    for addr, _expect, name in TRAMPOLINES:
        text = objdump(path, addr, addr + 4)
        compact = " ".join(text.split())
        target = f"{syms[name]:x}"
        if "b.w" not in compact or target not in compact:
            raise AssertionError(f"trampoline {name} missing in\n{text}")
        lines.append(f"  {name:18s} {addr:#08x} -> {syms[name]:#08x}")

    cave_end_code = syms["host_offsets"]
    cave_text = objdump(path, CAVE, cave_end_code, all_sections=True)
    compact = " ".join(cave_text.split())
    hwdiv_text = objdump(path, CAVE, cave_end_code, all_sections=True, mattr="+hwdiv")
    if "udiv" in hwdiv_text or "sdiv" in hwdiv_text:
        raise AssertionError(f"forbidden hardware divide in cave:\n{hwdiv_text}")

    if "str.w r0, [r4, #0x714]" in compact or "str r0, [r4, #0x714]" in compact:
        raise AssertionError(f"forbidden [r4, #0x714] store still present in cave:\n{cave_text}")

    for needle in (
        "blx 0xe8d20",
        "blx 0xe72e4",
        "movw r0, #0x3001",
        "dmb sy",
        "b.w 0x12e734",
        "b.w 0x139748",
        "b.w 0x12e894",
        "b.w 0x147bc0",
        "b.w 0x2d66f0",
        "b.w 0x2bbe22",
        "movw r0, #0x2004",
        "movt r0, #0x1101",
        "b.w 0x182404",
        "b.w 0x244e64",
        "b.w 0x1b2dcc",
        "b.w 0x1b2b64",
        "b.w 0x2d3804",
        "b.w 0x19b3ec",
    ):
        if needle not in compact:
            raise AssertionError(f"missing {needle} in cave")

    if compact.count("dmb sy") != 3:
        raise AssertionError(f"expected exactly 3 dmb sy barriers in cave:\n{cave_text}")

    # Confirm retired 3.28 sites (0x147FD8, 0x1AA9B6, 0x1AA9F8) & Playback-only
    # ACT_LabelFVal (0x2BE428 / 0x2C327A) remain 100% stock bytes
    for addr, expect in MUST_STAY_STOCK:
        assert_original(image, addr, expect)

    off_table = struct.unpack_from("<26I", image, syms["host_offsets"])
    if off_table != EXPECTED_HOST_OFFSETS:
        raise AssertionError(f"host_offsets mismatch:\n  got: {off_table}\n  exp: {EXPECTED_HOST_OFFSETS}")

    if b"/usr/lib/libsoviet.so\x00" not in image[CAVE : CAVE + cave_len]:
        raise AssertionError("libsoviet.so path missing in cave")
    if b"soviet_init\x00" not in image[CAVE : CAVE + cave_len]:
        raise AssertionError("soviet_init symbol missing in cave")

    for nop_addr in sorted(NOP_SITES):
        nop_text = objdump(path, nop_addr, nop_addr + 4)
        if "nop.w" not in nop_text:
            raise AssertionError(f"missing nop.w at {nop_addr:#x}:\n{nop_text}")
    lines.append("gates OK: 13 trampolines, 26 host_offsets, 27 nop.w, dmb sy, no [r4,#0x714] poison, 0 hwdiv, cave fits")
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    main()
