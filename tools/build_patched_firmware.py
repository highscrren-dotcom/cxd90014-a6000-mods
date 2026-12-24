#!/usr/bin/env python3
"""Build Firmware_ILCE6000_patched.dat from viewUnified2.so.patched.

The stock unpack is only read. Every output goes under build/. The original
FirmwareData_ILCE6000V321.dat, nflasha3, partconf, the darwin image, updater.img
and the stock nflasha15 TPZL are not opened for write. Nothing is sent to the
camera.

nflasha15 is mounted at /usr (mount.conf), so the camera path
/usr/lib/viewUnified2.so is the ext2 path /lib/viewUnified2.so. e2cp is not
required: the patched library has the same length as the stock one, and its
bytes are written into the file's existing data blocks. The inode, directory
entry and superblock stay as they were.

nflasha15 is a TPZL container. Unchanged 64 KiB pages are copied from the
factory streams. Only pages whose ext2 bytes changed are recompressed, padded
with 0x00 to 512 bytes, and stored with that padded length in the TOC, which
is how the factory container is shaped. part_image.sum is updated in the
build tree only. fwtool.py pack (commit cdba742, the same one that unpacked
3.21) wraps the tar and the untouched updater.img. A pack of the untouched
inputs reproduces the official .dat byte for byte; this script does not
overwrite that file.

The first 512 bytes of nflasha5 (WBI1) are cleared in the patched tar and
that row's CRC is rewritten. uc_crc32sum.elf rejects a sum row whose file is
missing, so the member stays in the archive. The stock recovery images keep
the factory nflasha5.

pack has no version flag. writeFdat reads fdat.version from config.yaml and
stores it as hex versionMajor/versionMinor. The stock config stays 3.21.
This script publishes three release files: stock recovery 3.31, the patched
image at 3.32, and stock recovery 3.33. 3.31 is the stock prep image above
3.30. 3.33 is the rollback after 3.32. Both
recoveries are the untouched firmware.tar and updater.img.
"""

from __future__ import annotations

import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import zlib
from pathlib import Path

import repack_lzpt

ROOT = Path(__file__).resolve().parents[1]
UNPACK = ROOT / "firmware/unpacked-3.21"
DEV = UNPACK / "firmware.tar_unpacked/0700_part_image/dev"
EXT2_SRC = DEV / "nflasha15_unpacked"
STOCK_SO = DEV / "nflasha15_unpacked_unpacked/lib/viewUnified2.so"
PATCHED_SO = STOCK_SO.with_name("viewUnified2.so.patched")
STOCK_TPZL = DEV / "nflasha15"
STOCK_WBI = DEV / "nflasha5"
STOCK_NFLASHA3 = DEV / "nflasha3"
STOCK_SUM = UNPACK / "firmware.tar_unpacked/0701_part_image_sum/part_image.sum"
STOCK_TAR = UNPACK / "firmware.tar"
STOCK_UPDATER = UNPACK / "updater.img"
STOCK_DAT = ROOT / "firmware/FirmwareData_ILCE6000V321.dat"
CONFIG = UNPACK / "config.yaml"
PARTINF = UNPACK / "firmware.tar_unpacked/0300_partconf/partinf.conf"
PARTCONF_SUM = UNPACK / "firmware.tar_unpacked/0301_partconf_sum/partconf.sum"
DARWIN = UNPACK / "firmware.tar_unpacked/0640_darwin/darwin_core.bin"
DARWIN_SUM = UNPACK / "firmware.tar_unpacked/0641_darwin_sum/darwin.sum"
PFORMAT_NORMAL = UNPACK / "updater.img_unpacked/bin/pformat_normal.elf"
PFORMAT_SAFE = UNPACK / "updater.img_unpacked/bin/pformat_safe.elf"
LOADER_WRITER = UNPACK / "updater.img_unpacked/bin/loader_writer.sh"
FWTOOL = ROOT / "vendor/fwtool.py/fwtool.py"
FWTOOL_COMMIT = "cdba742b73eed5981480c326aeb30033aabf0223"

BUILD = ROOT / "build"
EXT2_OUT = BUILD / "nflasha15.ext2.patched"
REPACK_OUT = BUILD / "nflasha15.repack"
SUM_OUT = BUILD / "firmware/0701_part_image_sum/part_image.sum"
TAR_OUT = BUILD / "firmware.patched.tar"
PACK_DIR = BUILD / "fwtool-pack"
VERIFY_DIR = BUILD / "patched-verify"
RELEASE = ROOT / "release"
# fwtool parses both sides as hex and readFdat prints them with %x.%02x.
# 3.31 is stock prep above the current 3.30 camera. 3.32 is the two-layer
# PANORAMA Soviet Mode patch (+ /lib/libsoviet.so). 3.33 rolls back from 3.32.
PREP_VERSION = "3.31"
PATCH_VERSION = "3.32"
ROLLBACK_VERSION = "3.33"
PREP_NAME = "Firmware_ILCE6000_stock_recovery_3.31.dat"
PATCHED_NAME = "Firmware_ILCE6000_patched_3.32.dat"
ROLLBACK_NAME = "Firmware_ILCE6000_stock_recovery_3.33.dat"
PREP_CONFIG = BUILD / "pack-config-3.31.yaml"
PATCH_CONFIG = BUILD / "pack-config-3.32.yaml"
ROLLBACK_CONFIG = BUILD / "pack-config-3.33.yaml"
PREP_OUT = BUILD / PREP_NAME
DAT_OUT = BUILD / PATCHED_NAME
ROLLBACK_OUT = BUILD / ROLLBACK_NAME
RELEASE_NAMES = (PREP_NAME, PATCHED_NAME, ROLLBACK_NAME)
OBSOLETE_RELEASE = (
    "Firmware_ILCE6000_ORIGINAL_321.dat",
    "Firmware_ILCE6000_patched.dat",
    "Firmware_ILCE6000_patched_3.22.dat",
    "Firmware_ILCE6000_patched_3.24.dat",
)

# Camera mount: mount.conf has "/dev/nflasha15 /usr raw".
FS_PATH = "/lib/viewUnified2.so"
SOVIET_FS_PATH = "/lib/libsoviet.so"
SOVIET_SO = BUILD / "libsoviet.so"
SO_SIZE = 4_953_524
STOCK_SO_SHA = "7fbfa8539717ba3dca0cb5a82cf976b50a2b97443972fe321a064cbb09a75588"
STOCK_DAT_SHA = "29aef21ab9b5c2e98388974ac9749c2cbfb1815273b444e62f2e41398aa8892f"
STOCK_TPZL_CRC = 0xDF198ECD
STOCK_TPZL_SIZE = 0x050264E1
MEMBER_TPZL = "0700_part_image/dev/nflasha15"
MEMBER_WBI = "0700_part_image/dev/nflasha5"
MEMBER_SUM = "0701_part_image_sum/part_image.sum"
SUM_ROW_CRC = "df198ecd"
SUM_ROW_SIZE = "050264e1"
WBI_ROW_CRC = "9cb10112"
WBI_ROW_SIZE = "02855780"
WBI_HEADER = 512

PROTECTED = (
    STOCK_DAT,
    STOCK_NFLASHA3,
    STOCK_TPZL,
    STOCK_SUM,
    STOCK_SO,
    STOCK_TAR,
    STOCK_UPDATER,
    PARTINF,
    PARTCONF_SUM,
    DARWIN,
    DARWIN_SUM,
    PFORMAT_NORMAL,
    PFORMAT_SAFE,
    LOADER_WRITER,
    CONFIG,
)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def snapshot(paths: tuple[Path, ...]) -> dict[Path, str]:
    return {path: sha256_file(path) for path in paths}


def require_build_path(path: Path) -> Path:
    path = path.resolve()
    root = BUILD.resolve()
    if path != root and root not in path.parents:
        raise SystemExit(f"refusing to write outside build/: {path}")
    return path


def write_bytes(path: Path, data: bytes) -> None:
    path = require_build_path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


class Ext2Image:
    """Just enough ext2 to overwrite one same-sized regular file in place."""

    def __init__(self, img: bytearray):
        if len(img) < 2048:
            raise SystemExit("ext2 image is too small")
        sb = img[1024 : 1024 + 0x68]
        magic = struct.unpack_from("<H", sb, 0x38)[0]
        if magic != 0xEF53:
            raise SystemExit(f"ext2 magic is {magic:#x}, not 0xef53")
        self.img = img
        self.blocks = struct.unpack_from("<I", sb, 4)[0]
        self.first_data_block = struct.unpack_from("<I", sb, 0x14)[0]
        log_block = struct.unpack_from("<I", sb, 0x18)[0]
        self.block_size = 1024 << log_block
        self.ipg = struct.unpack_from("<I", sb, 0x28)[0]
        rev = struct.unpack_from("<I", sb, 0x4C)[0]
        self.inode_size = struct.unpack_from("<H", sb, 0x58)[0] if rev >= 1 else 128
        incompat = struct.unpack_from("<I", sb, 0x60)[0]
        if self.block_size != 1024 or self.inode_size != 128 or self.first_data_block != 1:
            raise SystemExit(
                f"unexpected ext2 geometry block {self.block_size} "
                f"inode {self.inode_size} first {self.first_data_block}"
            )
        # FILETYPE only. Extents, journal-as-incompat and 64-bit groups are absent.
        if incompat != 0x2:
            raise SystemExit(f"unexpected ext2 incompat features {incompat:#x}")

    def _pointers(self, block_id: int) -> tuple[int, ...]:
        if block_id <= 0 or block_id >= self.blocks:
            raise SystemExit(f"block pointer {block_id} is outside the filesystem")
        off = block_id * self.block_size
        count = self.block_size // 4
        return struct.unpack_from("<" + "I" * count, self.img, off)

    def inode_offset(self, ino: int) -> int:
        group = (ino - 1) // self.ipg
        index = (ino - 1) % self.ipg
        gd = (self.first_data_block + 1) * self.block_size + group * 32
        inode_table = struct.unpack_from("<I", self.img, gd + 8)[0]
        return inode_table * self.block_size + index * self.inode_size

    def inode_fields(self, ino: int) -> tuple[int, int, int]:
        off = self.inode_offset(ino)
        mode, _uid, size = struct.unpack_from("<HHI", self.img, off)
        size_high = struct.unpack_from("<I", self.img, off + 108)[0]
        if size_high:
            raise SystemExit(f"inode {ino} has a high size word")
        return mode, size, off

    def dirents(self, ino: int):
        _mode, size, off = self.inode_fields(ino)
        data = self.read_file(self.block_ids(off, size), size)
        cursor = 0
        while cursor + 8 <= len(data):
            child, rec_len, name_len, _file_type = struct.unpack_from("<IHBB", data, cursor)
            if rec_len < 8 or cursor + rec_len > len(data):
                raise SystemExit(f"broken directory entry in inode {ino}")
            if child and name_len:
                name = data[cursor + 8 : cursor + 8 + name_len].decode("ascii")
                yield name, child
            cursor += rec_len

    def lookup(self, path: str) -> int:
        ino = 2
        for part in path.strip("/").split("/"):
            match = None
            for name, child in self.dirents(ino):
                if name == part:
                    match = child
                    break
            if match is None:
                raise SystemExit(f"{path} is not in the ext2 image (missing {part})")
            ino = match
        return ino

    def block_ids(self, ino_off: int, size: int) -> list[int]:
        ptrs = struct.unpack_from("<15I", self.img, ino_off + 40)
        if ptrs[14] != 0:
            raise SystemExit("triple-indirect file is not this library")
        need = (size + self.block_size - 1) // self.block_size
        ids: list[int] = []

        def take(block_id: int) -> None:
            if block_id <= 0 or block_id >= self.blocks:
                raise SystemExit(f"file block {block_id} is outside the filesystem")
            ids.append(block_id)

        for pointer in ptrs[:12]:
            if len(ids) >= need:
                break
            if pointer == 0:
                raise SystemExit("hole in the library block map")
            take(pointer)
        if len(ids) < need:
            if ptrs[12] == 0:
                raise SystemExit("library needs a single-indirect block")
            for pointer in self._pointers(ptrs[12]):
                if len(ids) >= need:
                    break
                if pointer == 0:
                    raise SystemExit("hole in the single-indirect map")
                take(pointer)
        if len(ids) < need:
            if ptrs[13] == 0:
                raise SystemExit("library needs a double-indirect block")
            for indirect in self._pointers(ptrs[13]):
                if len(ids) >= need:
                    break
                if indirect == 0:
                    raise SystemExit("hole in the double-indirect map")
                for pointer in self._pointers(indirect):
                    if len(ids) >= need:
                        break
                    if pointer == 0:
                        raise SystemExit("hole in a double-indirect leaf")
                    take(pointer)
        if len(ids) != need:
            raise SystemExit(f"mapped {len(ids)} blocks, file needs {need}")
        return ids

    def read_file(self, ids: list[int], size: int) -> bytes:
        out = bytearray()
        for index, block_id in enumerate(ids):
            off = block_id * self.block_size
            piece = self.img[off : off + self.block_size]
            if index == len(ids) - 1:
                piece = piece[: size - index * self.block_size]
            out += piece
        if len(out) != size:
            raise SystemExit(f"read {len(out)} bytes, inode size is {size}")
        return bytes(out)

    def write_file(self, ids: list[int], data: bytes) -> None:
        if len(ids) != (len(data) + self.block_size - 1) // self.block_size:
            raise SystemExit("block map does not match the patched file")
        for index, block_id in enumerate(ids):
            piece = data[index * self.block_size : (index + 1) * self.block_size]
            off = block_id * self.block_size
            self.img[off : off + len(piece)] = piece


def assert_only_payload_changed(
    src: Path, patched: bytearray, ids: list[int], block_size: int, old: bytes, new: bytes
) -> int:
    allowed: dict[int, int] = {}
    changed = 0
    for index, (before, after) in enumerate(zip(old, new, strict=True)):
        if before != after:
            changed += 1
            block_id = ids[index // block_size]
            allowed[block_id * block_size + (index % block_size)] = after
    with src.open("rb") as handle:
        pos = 0
        while True:
            chunk = handle.read(1 << 20)
            if not chunk:
                break
            window = patched[pos : pos + len(chunk)]
            if chunk != window:
                for delta, (before, after) in enumerate(zip(chunk, window, strict=True)):
                    if before == after:
                        continue
                    img_off = pos + delta
                    expect = allowed.pop(img_off, None)
                    if expect != after:
                        raise SystemExit(f"ext2 byte {img_off:#x} changed outside the library")
            pos += len(chunk)
    if pos != len(patched):
        raise SystemExit("patched ext2 length does not match the stock image")
    if allowed:
        raise SystemExit(f"{len(allowed)} library bytes did not land in the image")
    return changed


def patch_ext2(patched_so: bytes) -> tuple[bytearray, int, int]:
    image = Ext2Image(bytearray(EXT2_SRC.read_bytes()))
    ino = image.lookup(FS_PATH)
    mode, size, ino_off = image.inode_fields(ino)
    if size != SO_SIZE or len(patched_so) != SO_SIZE:
        raise SystemExit(f"inode {ino} size {size}, patched file {len(patched_so)}")
    if (mode & 0xF000) != 0x8000 or (mode & 0o777) != 0o555:
        raise SystemExit(f"inode {ino} mode {mode:#o} is not a 0555 regular file")
    ids = image.block_ids(ino_off, size)
    current = image.read_file(ids, size)
    if hashlib.sha256(current).hexdigest() != STOCK_SO_SHA:
        raise SystemExit(f"{FS_PATH} in the ext2 image is not the stock library")
    inode_before = bytes(image.img[ino_off : ino_off + image.inode_size])
    super_before = bytes(image.img[1024 : 1024 + 0x68])
    image.write_file(ids, patched_so)
    if image.read_file(ids, size) != patched_so:
        raise SystemExit("library read-back does not match the patched file")
    if image.img[ino_off : ino_off + image.inode_size] != inode_before:
        raise SystemExit("library inode was modified")
    if image.img[1024 : 1024 + 0x68] != super_before:
        raise SystemExit("ext2 superblock was modified")
    changed = assert_only_payload_changed(EXT2_SRC, image.img, ids, image.block_size, current, patched_so)
    print(
        f"ext2 inode {ino} {FS_PATH} "
        f"(camera /usr{FS_PATH}) {changed} bytes overwritten, inode unchanged",
        flush=True,
    )
    return image.img, ino, changed


def pack_patched_ext2(ext2: bytes) -> bytes:
    if len(ext2) % (1 << repack_lzpt.BLOCK_SHIFT):
        raise SystemExit("patched ext2 is not a multiple of 64 KiB")
    total_pages = len(ext2) // (1 << repack_lzpt.BLOCK_SHIFT)
    try:
        packed, changed = repack_lzpt.splice_tpzl(
            STOCK_TPZL.read_bytes(),
            EXT2_SRC.read_bytes(),
            ext2,
            page_first=0,
            page_last=total_pages - 1,
        )
    except ValueError as exc:
        raise SystemExit(str(exc)) from exc
    if len(changed) > 32:
        raise SystemExit(f"unexpectedly many changed TPZL pages: {len(changed)} ({changed})")
    if len(packed) > repack_lzpt.LIMIT:
        raise SystemExit(f"repack is {len(packed)} bytes, limit is {repack_lzpt.LIMIT:#x}")
    _shift, entries = repack_lzpt.iter_entries(packed)
    for index, (offset, size) in enumerate(entries):
        is_last = index + 1 == len(entries)
        if offset % repack_lzpt.ALIGN or (not is_last and size % repack_lzpt.ALIGN):
            raise SystemExit(f"repack entry {index} is not 512-byte aligned")
        if not is_last and entries[index + 1][0] != offset + size:
            raise SystemExit(f"repack entry {index} does not meet the next stream")
        if index in changed and size > repack_lzpt.CHANGED_STREAM_LIMIT:
            raise SystemExit(
                f"changed page {index} is {size} bytes, "
                f"limit is {repack_lzpt.CHANGED_STREAM_LIMIT}"
            )
    last_off, last_size = entries[-1]
    if packed[last_off + last_size :] or len(packed) != last_off + last_size:
        raise SystemExit("repack has bytes after the last TOC stream")
    if repack_lzpt.unpack_tpzl(packed) != ext2:
        raise SystemExit("repack does not inflate back to the patched ext2")
    print(
        f"spliced {len(changed)} pages, copied {len(entries) - len(changed)} factory streams: "
        + ", ".join(str(page) for page in changed),
        flush=True,
    )
    return packed


def invalidate_wbi(stock: bytes) -> bytes:
    if not stock.startswith(b"WBI1"):
        raise SystemExit("nflasha5 does not start with WBI1")
    if len(stock) != int(WBI_ROW_SIZE, 16):
        raise SystemExit(f"nflasha5 size {len(stock):#x} is not {WBI_ROW_SIZE}")
    if (zlib.crc32(stock) & 0xFFFFFFFF) != int(WBI_ROW_CRC, 16):
        raise SystemExit("stock nflasha5 crc32 does not match part_image.sum")
    cleared = bytearray(stock)
    cleared[:WBI_HEADER] = b"\x00" * WBI_HEADER
    if len(cleared) != len(stock) or cleared.startswith(b"WBI1"):
        raise SystemExit("WBI header was not cleared")
    return bytes(cleared)


def replace_sum_row(text: str, device: str, old_crc: str, old_size: str, crc: int, size: int) -> str:
    marker = f"dev/{device},"
    found = 0
    out: list[str] = []
    for line in text.splitlines(keepends=True):
        body = line.rstrip("\r\n")
        newline = line[len(body) :]
        if device in body and not (body.startswith("0,") and body.endswith(marker)):
            raise SystemExit(f"unexpected {device} mention in part_image.sum: {body}")
        if body.startswith("0,") and body.endswith(marker):
            parts = body.split(",")
            if len(parts) != 12 or parts[10] != f"dev/{device}":
                raise SystemExit(f"unexpected {device} row: {body}")
            if parts[1] != old_crc or parts[2] != old_size:
                raise SystemExit(f"stock {device} sum is {parts[1]},{parts[2]}")
            parts[1] = f"{crc:08x}"
            parts[2] = f"{size:08x}"
            if len(parts[1]) != 8 or len(parts[2]) != 8:
                raise SystemExit(f"new {device} crc or size is not 8 hex digits")
            new_body = ",".join(parts)
            if len(new_body) != len(body):
                raise SystemExit(f"{device} sum row changed length")
            out.append(new_body + newline)
            found += 1
        else:
            out.append(line)
    if found != 1:
        raise SystemExit(f"found {found} {device} rows")
    result = "".join(out)
    if len(result) != len(text):
        raise SystemExit("part_image.sum length changed")
    return result


def parse_octal(field: bytes) -> int:
    field = field.split(b"\x00", 1)[0].strip()
    return int(field or b"0", 8)


def header_checksum_ok(header: bytes) -> bool:
    stored = header[148:156]
    calc = bytearray(header)
    calc[148:156] = b" " * 8
    return stored == f"{sum(calc):06o}".encode() + b"\x00 "


def header_with_size(header: bytes, size: int) -> bytes:
    if header[124:136][-1:] != b"\x00":
        raise SystemExit(f"tar size field is not NUL-terminated: {header[124:136]!r}")
    updated = bytearray(header)
    updated[124:136] = f"{size:011o}".encode() + b"\x00"
    updated[148:156] = b" " * 8
    updated[148:156] = f"{sum(updated):06o}".encode() + b"\x00 "
    if not header_checksum_ok(updated):
        raise SystemExit("rewritten tar header failed its checksum")
    return bytes(updated)


def tar_members(blob: bytes):
    offset = 0
    while offset + 512 <= len(blob):
        header = blob[offset : offset + 512]
        if header == b"\x00" * 512:
            yield None, offset, blob[offset:]
            return
        if not header_checksum_ok(header):
            raise SystemExit(f"bad tar checksum at {offset:#x}")
        size = parse_octal(header[124:136])
        name = header[:100].split(b"\x00", 1)[0]
        prefix = header[345:500].split(b"\x00", 1)[0]
        if prefix:
            name = prefix + b"/" + name
        blocks = (size + 511) // 512
        data_off = offset + 512
        end = data_off + blocks * 512
        if end > len(blob):
            raise SystemExit(f"truncated tar member {name!r}")
        payload = blob[data_off : data_off + size]
        padding = blob[data_off + size : end]
        if any(padding):
            raise SystemExit(f"tar member {name.decode()} has nonzero padding")
        yield name.decode(), (header, payload, offset, end), None
        offset = end
    raise SystemExit("tar is missing the end marker")


def splice_tar(stock: bytes, tpzl: bytes, summary: bytes, wbi: bytes) -> bytes:
    out = bytearray()
    replaced = set()
    for name, item, ending in tar_members(stock):
        if ending is not None:
            out += ending
            break
        header, payload, start, end = item
        if name == MEMBER_TPZL:
            if hashlib.sha256(payload).digest() != hashlib.sha256(STOCK_TPZL.read_bytes()).digest():
                raise SystemExit("tar nflasha15 is not the stock partition file")
            out += header_with_size(header, len(tpzl))
            out += tpzl
            if len(tpzl) % 512:
                out += b"\x00" * (512 - len(tpzl) % 512)
            replaced.add(name)
        elif name == MEMBER_WBI:
            if payload != STOCK_WBI.read_bytes():
                raise SystemExit("tar nflasha5 is not the stock partition file")
            if len(wbi) != len(payload):
                raise SystemExit("invalidated nflasha5 changed length")
            rewritten = header_with_size(header, len(wbi))
            if rewritten != header:
                raise SystemExit("nflasha5 tar header had to change")
            out += rewritten
            out += wbi
            if len(wbi) % 512:
                out += b"\x00" * (512 - len(wbi) % 512)
            replaced.add(name)
        elif name == MEMBER_SUM:
            if payload != STOCK_SUM.read_bytes():
                raise SystemExit("tar part_image.sum is not the stock file")
            rewritten = header_with_size(header, len(summary))
            if rewritten != header:
                raise SystemExit("part_image.sum tar header had to change")
            out += rewritten
            out += summary
            out += b"\x00" * (512 - len(summary) % 512)
            replaced.add(name)
        else:
            out += stock[start:end]
    if replaced != {MEMBER_TPZL, MEMBER_WBI, MEMBER_SUM}:
        raise SystemExit(f"tar splice replaced {replaced}")
    if len(out) % 512:
        raise SystemExit("spliced tar is not 512-byte aligned")
    return bytes(out)


def member_payloads(blob: bytes) -> dict[str, bytes]:
    found = {}
    ended = False
    for name, item, ending in tar_members(blob):
        if ending is not None:
            if ending != b"\x00" * 1024:
                raise SystemExit(f"tar end marker is {len(ending)} bytes, not two blocks")
            ended = True
            break
        header, payload, _start, _end = item
        if name in found:
            raise SystemExit(f"duplicate tar member {name}")
        found[name] = payload
    if not ended:
        raise SystemExit("tar walk did not reach the end marker")
    return found


def assert_tar(stock: bytes, patched: bytes, tpzl: bytes, summary: bytes, wbi: bytes) -> None:
    before = member_payloads(stock)
    after = member_payloads(patched)
    if set(before) != set(after):
        raise SystemExit("tar member names changed")
    for name, payload in before.items():
        if name == MEMBER_TPZL:
            if after[name] != tpzl:
                raise SystemExit("spliced nflasha15 payload mismatch")
        elif name == MEMBER_WBI:
            if after[name] != wbi:
                raise SystemExit("spliced nflasha5 payload mismatch")
        elif name == MEMBER_SUM:
            if after[name] != summary:
                raise SystemExit("spliced part_image.sum payload mismatch")
        elif after[name] != payload:
            raise SystemExit(f"tar member changed: {name}")
    watched = {
        "0700_part_image/dev/nflasha3": STOCK_NFLASHA3,
        "0300_partconf/partinf.conf": PARTINF,
        "0301_partconf_sum/partconf.sum": PARTCONF_SUM,
        "0640_darwin/darwin_core.bin": DARWIN,
        "0641_darwin_sum/darwin.sum": DARWIN_SUM,
    }
    for name, path in watched.items():
        if after[name] != path.read_bytes():
            raise SystemExit(f"{name} in the patched tar is not the stock file")


def version_key(version: str) -> tuple[int, int]:
    if not re.fullmatch(r"\d\.\d{2}", version):
        raise SystemExit(f"version {version} is not one digit, a dot, two digits")
    return int(version[0], 16), int(version[2:], 16)


def write_pack_config(dest: Path, version: str) -> None:
    version_key(version)
    text = CONFIG.read_text()
    old = "  version: '3.21'\n"
    new = f"  version: '{version}'\n"
    if text.count(old) != 1:
        raise SystemExit("stock config.yaml does not contain exactly one fdat version 3.21")
    dest = require_build_path(dest)
    dest.write_text(text.replace(old, new, 1))
    if fdat_version(dest.read_text()) != version:
        raise SystemExit(f"{dest.name} version was not updated")


def fdat_version(text: str) -> str:
    match = re.search(r"(?m)^  version: ['\"]?([^'\"\s]+)['\"]?\s*$", text)
    if not match:
        raise SystemExit("config.yaml has no fdat version")
    return match.group(1)


def fwtool_commit() -> str:
    head = FWTOOL.parent / ".git/HEAD"
    if not head.is_file():
        raise SystemExit(f"fwtool checkout has no commit pin at {head}")
    commit = head.read_text().strip()
    if commit != FWTOOL_COMMIT:
        raise SystemExit(f"fwtool is {commit}, this build requires {FWTOOL_COMMIT}")
    return commit


def fwtool_python() -> str:
    # The agent shell's sys.executable is the Cursor AppImage. It can import
    # this file, then fails to re-exec itself where FUSE is unavailable.
    # Session notes: the interpreter that actually runs the tools is 3.14.
    candidate = Path("/usr/bin/python3.14")
    if candidate.is_file():
        return str(candidate)
    exe = Path(sys.executable)
    if exe.name.startswith("python"):
        return str(exe)
    raise SystemExit("fwtool needs /usr/bin/python3.14")


def run_fwtool(args: list[str]) -> None:
    env = os.environ.copy()
    pydeps = str(ROOT / ".pydeps")
    previous = env.get("PYTHONPATH")
    env["PYTHONPATH"] = pydeps if not previous else pydeps + os.pathsep + previous
    subprocess.run([fwtool_python(), str(FWTOOL), *args], check=True, env=env)


def assert_protected(before: dict[Path, str]) -> None:
    after = snapshot(tuple(before))
    for path, digest in before.items():
        if after[path] != digest:
            raise SystemExit(f"protected file changed: {path}")


def assert_stock_members(tar_path: Path) -> None:
    expected = {MEMBER_TPZL: STOCK_TPZL, MEMBER_SUM: STOCK_SUM}
    with tarfile.open(tar_path, "r:") as archive:
        for name, path in expected.items():
            member = archive.extractfile(name)
            if member is None:
                raise SystemExit(f"{tar_path.name} has no {name}")
            digest = hashlib.sha256()
            for chunk in iter(lambda: member.read(1 << 20), b""):
                digest.update(chunk)
            if digest.hexdigest() != sha256_file(path):
                raise SystemExit(f"{name} in the recovery tar is not the stock file")


def pack_dat(firmware: Path, config: Path, dest: Path, expect_version: str, expect_tar: Path, stock_members: bool) -> str:
    if PACK_DIR.exists():
        shutil.rmtree(PACK_DIR)
    run_fwtool(
        [
            "pack",
            "-c",
            str(config),
            "-f",
            str(firmware),
            "-u",
            str(STOCK_UPDATER),
            "-o",
            str(require_build_path(PACK_DIR)),
        ]
    )
    produced = PACK_DIR / "firmware_packed.dat"
    if not produced.is_file():
        raise SystemExit("fwtool did not write firmware_packed.dat")
    require_build_path(dest)
    shutil.copyfile(produced, dest)
    digest = sha256_file(dest)
    if digest == STOCK_DAT_SHA:
        raise SystemExit(f"{dest.name} hash equals the original 3.21 firmware")
    if VERIFY_DIR.exists():
        shutil.rmtree(VERIFY_DIR)
    run_fwtool(["unpack", "-f", str(dest), "-o", str(require_build_path(VERIFY_DIR))])
    unpacked_tar = VERIFY_DIR / "firmware.tar"
    if sha256_file(unpacked_tar) != sha256_file(expect_tar):
        raise SystemExit(f"unpacked firmware.tar does not match {expect_tar.name}")
    if sha256_file(VERIFY_DIR / "updater.img") != sha256_file(STOCK_UPDATER):
        raise SystemExit("unpacked updater.img does not match the stock updater")
    packed_version = fdat_version((VERIFY_DIR / "config.yaml").read_text())
    if packed_version != expect_version:
        raise SystemExit(f"{dest.name} fdat version is {packed_version}, expected {expect_version}")
    if stock_members:
        assert_stock_members(unpacked_tar)
    shutil.rmtree(VERIFY_DIR)
    shutil.rmtree(PACK_DIR)
    print(f"SHA-256 {dest.name} {digest} fdat {packed_version}", flush=True)
    return digest


def publish_release(src: Path, name: str) -> None:
    if name not in RELEASE_NAMES:
        raise SystemExit(f"refusing to publish {name}")
    dest = (RELEASE / name).resolve()
    if dest.parent != RELEASE.resolve():
        raise SystemExit(f"refusing to write outside release/: {dest}")
    RELEASE.mkdir(exist_ok=True)
    shutil.copyfile(src, dest)
    if sha256_file(dest) != sha256_file(src):
        raise SystemExit(f"release copy of {name} does not match the build file")
    print(f"release/{name} {sha256_file(dest)}", flush=True)


def retire_obsolete_release() -> None:
    for name in OBSOLETE_RELEASE:
        path = (RELEASE / name).resolve()
        if path.parent != RELEASE.resolve():
            raise SystemExit(f"refusing to delete outside release/: {path}")
        if path.is_symlink() or path.is_file():
            path.unlink()
            print(f"removed release/{name}", flush=True)
    stale = BUILD / "Firmware_ILCE6000_patched.dat"
    if stale.is_file():
        require_build_path(stale).unlink()
    stale_config = BUILD / "pack-config.yaml"
    if stale_config.is_file():
        require_build_path(stale_config).unlink()


def verify_libsoviet_file(path: Path) -> str:
    if not path.is_file():
        raise SystemExit(f"missing {path} (run tools/build_libsoviet.py first)")
    undef = subprocess.run(["llvm-nm", "-u", str(path)], check=True, text=True, capture_output=True).stdout.strip()
    if undef:
        raise SystemExit(f"{path.name} has undefined symbols:\n{undef}")
    dyn = subprocess.run(["llvm-nm", "-D", "--defined-only", str(path)], check=True, text=True, capture_output=True).stdout.strip()
    dyn_lines = [line.strip() for line in dyn.splitlines() if line.strip()]
    if len(dyn_lines) != 1 or not re.search(r"^[0-9a-fA-F]+\s+T\s+soviet_init$", dyn_lines[0]):
        raise SystemExit(f"{path.name} must export ONLY soviet_init, got:\n{dyn}")
    dis = subprocess.run(["llvm-objdump", "-d", "--mattr=+hwdiv", str(path)], check=True, text=True, capture_output=True).stdout
    if re.search(r"\b(udiv|sdiv)\b", dis):
        raise SystemExit(f"{path.name} contains forbidden udiv/sdiv")
    if re.search(r"\b(vldr|vstr|vmov|vpush|vpop|vadd|vsub|vmul|vdiv|vcvt|vcmp)\b", dis):
        raise SystemExit(f"{path.name} contains forbidden VFP/NEON instructions")
    return sha256_file(path)


def verify_vu2_cave_no_hwdiv(path: Path) -> None:
    dis = subprocess.run(
        [
            "llvm-objdump", "-D", "--triple=thumbv7", "--mattr=+hwdiv",
            "--start-address=0x39634c", "--stop-address=0x39680f", str(path),
        ],
        check=True, text=True, capture_output=True,
    ).stdout
    if re.search(r"\b(udiv|sdiv)\b", dis):
        raise SystemExit(f"{path.name} cave contains forbidden udiv/sdiv")


def inject_libsoviet_ext2(ext2_path: Path, lib_path: Path) -> None:
    cmds = "\n".join([
        f"write {lib_path} {SOVIET_FS_PATH}",
        f"set_inode_field {SOVIET_FS_PATH} mode 0100755",
        f"set_inode_field {SOVIET_FS_PATH} uid 0",
        f"set_inode_field {SOVIET_FS_PATH} gid 0",
        "quit",
    ]) + "\n"
    proc = subprocess.run(
        ["debugfs", "-w", str(ext2_path)],
        input=cmds, text=True, check=False, capture_output=True,
    )
    if proc.returncode != 0:
        sys.stderr.write(proc.stdout)
        sys.stderr.write(proc.stderr)
        raise SystemExit(f"debugfs -w injection of {SOVIET_FS_PATH} failed")
    stat_out = subprocess.run(
        ["debugfs", "-R", f"stat {SOVIET_FS_PATH}", str(ext2_path)],
        text=True, check=True, capture_output=True,
    ).stdout
    if "Mode:  0755" not in stat_out or "User:     0   Group:     0" not in stat_out:
        raise SystemExit(f"unexpected {SOVIET_FS_PATH} inode attributes:\n{stat_out}")
    print(f"injected {SOVIET_FS_PATH} ({lib_path.stat().st_size} bytes, mode 0755, uid/gid 0:0)", flush=True)


def run_e2fsck(ext2_path: Path) -> None:
    proc = subprocess.run(
        ["e2fsck", "-fn", str(ext2_path)],
        text=True, check=False, capture_output=True,
    )
    if proc.returncode != 0:
        sys.stderr.write(proc.stdout)
        sys.stderr.write(proc.stderr)
        raise SystemExit(f"e2fsck -fn failed ({proc.returncode}) on {ext2_path}")
    print(f"e2fsck -fn OK: {' | '.join(proc.stdout.strip().splitlines())}", flush=True)


def roundtrip_verify_ext2(repack_bytes: bytes, ext2_bytes: bytes, vu2_sha: str, soviet_sha: str) -> None:
    unpacked = repack_lzpt.unpack_tpzl(repack_bytes)
    if unpacked != ext2_bytes:
        raise SystemExit("repack round-trip unpack does not match nflasha15.ext2.patched")
    rt_ext2 = require_build_path(BUILD / "nflasha15.ext2.roundtrip")
    rt_vu2 = require_build_path(BUILD / "viewUnified2.so.roundtrip")
    rt_sov = require_build_path(BUILD / "libsoviet.so.roundtrip")
    try:
        rt_ext2.write_bytes(unpacked)
        rt_vu2.unlink(missing_ok=True)
        rt_sov.unlink(missing_ok=True)
        subprocess.run(["debugfs", "-R", f"dump {FS_PATH} {rt_vu2}", str(rt_ext2)], check=True, capture_output=True)
        subprocess.run(["debugfs", "-R", f"dump {SOVIET_FS_PATH} {rt_sov}", str(rt_ext2)], check=True, capture_output=True)
        got_vu2 = sha256_file(rt_vu2)
        got_sov = verify_libsoviet_file(rt_sov)
        if got_vu2 != vu2_sha:
            raise SystemExit(f"round-trip {FS_PATH} SHA mismatch: {got_vu2} != {vu2_sha}")
        if got_sov != soviet_sha:
            raise SystemExit(f"round-trip {SOVIET_FS_PATH} SHA mismatch: {got_sov} != {soviet_sha}")
        verify_vu2_cave_no_hwdiv(rt_vu2)
        print(f"round-trip verified: {FS_PATH} ({got_vu2[:12]}...) + {SOVIET_FS_PATH} ({got_sov[:12]}...), 0 hwdiv", flush=True)
    finally:
        for p in (rt_ext2, rt_vu2, rt_sov):
            p.unlink(missing_ok=True)


def main() -> None:
    if sha256_file(STOCK_DAT) != STOCK_DAT_SHA:
        raise SystemExit("FirmwareData_ILCE6000V321.dat is not the 3.21 image")
    if sha256_file(STOCK_SO) != STOCK_SO_SHA:
        raise SystemExit("stock viewUnified2.so hash does not match the spec")
    patched_so = PATCHED_SO.read_bytes()
    if len(patched_so) != SO_SIZE:
        raise SystemExit(f"viewUnified2.so.patched size {len(patched_so)} != {SO_SIZE}")
    patched_sha = hashlib.sha256(patched_so).hexdigest()
    verify_vu2_cave_no_hwdiv(PATCHED_SO)
    soviet_sha = verify_libsoviet_file(SOVIET_SO)
    stock_tpzl = STOCK_TPZL.read_bytes()
    if len(stock_tpzl) != STOCK_TPZL_SIZE or (zlib.crc32(stock_tpzl) & 0xFFFFFFFF) != STOCK_TPZL_CRC:
        raise SystemExit("stock nflasha15 does not match part_image.sum")
    if not FWTOOL.is_file():
        raise SystemExit(f"missing {FWTOOL}")
    versions = (version_key(PREP_VERSION), version_key(PATCH_VERSION), version_key(ROLLBACK_VERSION))
    if versions != tuple(sorted(set(versions))):
        raise SystemExit("release versions must be strictly increasing")
    if versions[0] >= versions[1] or versions[1] >= versions[2]:
        raise SystemExit("expected 3.31 < 3.32 < 3.33")
    commit = fwtool_commit()
    before = snapshot(PROTECTED)
    print(f"fwtool {commit[:12]} inputs match; vu2={patched_sha[:12]}... libsoviet={soviet_sha[:12]}...", flush=True)

    ext2, _ino, _changed = patch_ext2(patched_so)
    write_bytes(EXT2_OUT, ext2)
    del ext2
    inject_libsoviet_ext2(EXT2_OUT, SOVIET_SO)
    run_e2fsck(EXT2_OUT)

    ext2_bytes = EXT2_OUT.read_bytes()
    packed = pack_patched_ext2(ext2_bytes)
    _shift, entries = repack_lzpt.iter_entries(packed)
    src_ext2 = EXT2_SRC.read_bytes()
    bsize = 1 << repack_lzpt.BLOCK_SHIFT
    max_changed_size = max(
        size for idx, (_off, size) in enumerate(entries)
        if src_ext2[idx * bsize : (idx + 1) * bsize] != ext2_bytes[idx * bsize : (idx + 1) * bsize]
    )
    del src_ext2
    print(f"max changed TPZL stream: {max_changed_size} bytes ({(max_changed_size + 511) // 512} sectors / 129 limit)", flush=True)
    roundtrip_verify_ext2(packed, ext2_bytes, patched_sha, soviet_sha)
    del ext2_bytes

    crc = zlib.crc32(packed) & 0xFFFFFFFF
    write_bytes(REPACK_OUT, packed)
    print(
        f"wrote {REPACK_OUT.relative_to(ROOT)} size {len(packed)} ({len(packed):#x}) "
        f"crc32 {crc:08x} mod512 {len(packed) % 512}",
        flush=True,
    )

    wbi = invalidate_wbi(STOCK_WBI.read_bytes())
    wbi_crc = zlib.crc32(wbi) & 0xFFFFFFFF
    summary = replace_sum_row(
        STOCK_SUM.read_text(), "nflasha15", SUM_ROW_CRC, SUM_ROW_SIZE, crc, len(packed)
    )
    summary = replace_sum_row(
        summary, "nflasha5", WBI_ROW_CRC, WBI_ROW_SIZE, wbi_crc, len(wbi)
    ).encode()
    write_bytes(SUM_OUT, summary)
    print(
        f"wrote {SUM_OUT.relative_to(ROOT)} nflasha15 crc32 {crc:08x} size {len(packed):08x} "
        f"nflasha5 crc32 {wbi_crc:08x}",
        flush=True,
    )

    stock_tar = STOCK_TAR.read_bytes()
    patched_tar = splice_tar(stock_tar, packed, summary, wbi)
    assert_tar(stock_tar, patched_tar, packed, summary, wbi)
    del stock_tar
    write_bytes(TAR_OUT, patched_tar)
    del patched_tar
    print(f"wrote {TAR_OUT.relative_to(ROOT)}", flush=True)

    write_pack_config(PREP_CONFIG, PREP_VERSION)
    write_pack_config(PATCH_CONFIG, PATCH_VERSION)
    write_pack_config(ROLLBACK_CONFIG, ROLLBACK_VERSION)
    pack_dat(STOCK_TAR, PREP_CONFIG, PREP_OUT, PREP_VERSION, STOCK_TAR, stock_members=True)
    pack_dat(TAR_OUT, PATCH_CONFIG, DAT_OUT, PATCH_VERSION, TAR_OUT, stock_members=False)
    pack_dat(STOCK_TAR, ROLLBACK_CONFIG, ROLLBACK_OUT, ROLLBACK_VERSION, STOCK_TAR, stock_members=True)
    assert_protected(before)
    print("protected files are unchanged", flush=True)
    publish_release(PREP_OUT, PREP_NAME)
    publish_release(DAT_OUT, PATCHED_NAME)
    publish_release(ROLLBACK_OUT, ROLLBACK_NAME)
    retire_obsolete_release()
    assert_protected(before)


if __name__ == "__main__":
    main()
