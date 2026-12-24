#!/usr/bin/env python3
"""TPZL (LZPT) unpack/pack for ILCE-6000 nflasha15.

Dry run of this file alone: reads the stock partition and the already unpacked
ext2 image, writes build/nflasha15.repack, and checks that it inflates back to
the same bytes and stays within the 0x06400000 partition limit. The stock
nflasha15, part_image.sum and the ext2 image are not modified.

tools/build_patched_firmware.py imports assemble_tpzl and overwrites
build/nflasha15.repack with the patched filesystem. After that build the file
is not the dry-run image.
"""

from __future__ import annotations

import hashlib
import io
import os
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PART = (
    ROOT
    / "firmware/unpacked-3.21/firmware.tar_unpacked/0700_part_image/dev/nflasha15"
)
EXT2 = PART.with_name("nflasha15_unpacked")
OUT = ROOT / "build" / "nflasha15.repack"
LIMIT = 0x06400000
BLOCK_SHIFT = 16
ALIGN = 512
SUBBLOCK_SIZE = 4096
SUBBLOCKS_PER_PAGE = (1 << BLOCK_SHIFT) // SUBBLOCK_SIZE
LENGTHS = tuple(range(3, 17)) + (32, 64)
LENGTH_INDEX = {length: index for index, length in enumerate(LENGTHS)}


def inflate(stream: io.BytesIO) -> bytes:
    kind = stream.read(1)
    if kind == b"":
        raise EOFError("truncated LZ77 block")
    if kind == b"\x0f":
        pad = stream.read(1)
        if pad == b"":
            raise EOFError("truncated literal subheader")
        if pad != b"\x00":
            raise ValueError(f"unexpected literal subheader {pad.hex()}")
        raw = stream.read(2)
        if len(raw) < 2:
            raise EOFError("truncated literal header")
        size = raw[0] | (raw[1] << 8)
        data = stream.read(size)
        if len(data) != size:
            raise EOFError("truncated literal payload")
        return data
    if kind != b"\xf0":
        raise ValueError(f"unknown LZ77 type {kind.hex()}")
    out = bytearray()
    while True:
        flagb = stream.read(1)
        if flagb == b"":
            raise EOFError("truncated LZ77 flags")
        flags = flagb[0]
        if flags == 0:
            chunk = stream.read(8)
            if len(chunk) != 8:
                raise EOFError("truncated LZ77 literals")
            out += chunk
            continue
        for bit in range(8):
            if (flags >> bit) & 1:
                pair = stream.read(2)
                if len(pair) < 2:
                    raise EOFError("truncated LZ77 reference")
                length = LENGTHS[pair[0] >> 4]
                distance = ((pair[0] & 0xF) << 8) | pair[1]
                if distance == 0:
                    return bytes(out)
                if distance > len(out):
                    raise ValueError("LZ77 distance runs past the start")
                piece = out[-distance:]
                piece = piece * (length // len(piece) + 1)
                out += piece[:length]
            else:
                byte = stream.read(1)
                if byte == b"":
                    raise EOFError("truncated LZ77 literal")
                out += byte


def iter_entries(blob: bytes) -> tuple[int, list[tuple[int, int]]]:
    if len(blob) < 16 or blob[:4] != b"TPZL":
        raise ValueError("not a TPZL image")
    _magic, shift, toc_off, toc_size = struct.unpack_from("<4sIII", blob)
    if shift != BLOCK_SHIFT or toc_size % 8:
        raise ValueError(f"unexpected TPZL header {shift:#x} {toc_size:#x}")
    entries = [
        struct.unpack_from("<II", blob, toc_off + index * 8)
        for index in range(toc_size // 8)
    ]
    return shift, entries


def unpack_tpzl(blob: bytes) -> bytes:
    shift, entries = iter_entries(blob)
    page_size = 1 << shift
    if page_size != SUBBLOCKS_PER_PAGE * SUBBLOCK_SIZE:
        raise ValueError(f"unexpected TPZL page size {page_size}")
    out = bytearray()
    for index, (offset, size) in enumerate(entries):
        if offset % ALIGN:
            raise ValueError(f"TPZL entry {index} offset {offset:#x} is not {ALIGN}-byte aligned")
        if size > CHANGED_STREAM_LIMIT:
            raise ValueError(
                f"TPZL entry {index} size {size} exceeds LDEC max {CHANGED_STREAM_LIMIT}"
            )
        end = min(len(blob), offset + size)
        block = io.BytesIO(blob[offset:end])
        for sub_index in range(SUBBLOCKS_PER_PAGE):
            chunk = inflate(block)
            if len(chunk) != SUBBLOCK_SIZE:
                raise ValueError(
                    f"TPZL entry {index} subblock {sub_index} expanded to "
                    f"{len(chunk)} bytes, expected {SUBBLOCK_SIZE}"
                )
            out += chunk
        trailing = blob[offset + block.tell() : end]
        if any(trailing):
            raise ValueError(f"TPZL entry {index} has nonzero trailing bytes after subblock 15")
    return bytes(out)


def _best_match(data: memoryview, i: int, head: list[int], prev: list[int]) -> tuple[int, int]:
    if i + 3 > len(data):
        return 0, 0
    key = data[i] | (data[i + 1] << 8) | (data[i + 2] << 16)
    slot = (key * 0x9E3779B1) & 0xFFFF
    best_len = 0
    best_dist = 0
    node = head[slot]
    steps = 0
    limit = len(data)
    while node >= 0 and steps < 12:
        dist = i - node
        if dist <= 0 or dist > 4095:
            break
        max_len = 64 if limit - i >= 64 else limit - i
        if max_len >= 3 and data[node] == data[i]:
            length = 1
            while length < max_len and data[node + length] == data[i + length]:
                length += 1
            allowed = 0
            for candidate in LENGTHS:
                if candidate <= length:
                    allowed = candidate
                else:
                    break
            if allowed > best_len:
                best_len = allowed
                best_dist = dist
                if best_len == 64:
                    break
        node = prev[node]
        steps += 1
    return best_len, best_dist


def _compress_lz77(data: bytes) -> bytes:
    view = memoryview(data)
    count = len(view)
    head = [-1] * 65536
    prev = [-1] * count
    tokens: list[tuple[int, int]] = []
    i = 0
    while i < count:
        length, dist = _best_match(view, i, head, prev)
        key = None
        if i + 2 < count:
            key = view[i] | (view[i + 1] << 8) | (view[i + 2] << 16)
            slot = (key * 0x9E3779B1) & 0xFFFF
            prev[i] = head[slot]
            head[slot] = i
        if length >= 3:
            tokens.append((length, dist))
            end = i + length
            i += 1
            while i < end:
                if i + 2 < count:
                    key = view[i] | (view[i + 1] << 8) | (view[i + 2] << 16)
                    slot = (key * 0x9E3779B1) & 0xFFFF
                    prev[i] = head[slot]
                    head[slot] = i
                i += 1
        else:
            tokens.append((0, view[i]))
            i += 1
    tokens.append((-1, 0))
    out = bytearray(b"\xf0")
    pos = 0
    while pos < len(tokens):
        group = tokens[pos : pos + 8]
        if len(group) == 8 and all(item[0] == 0 for item in group):
            out.append(0)
            out.extend(item[1] for item in group)
            pos += 8
            continue
        flags = 0
        body = bytearray()
        for bit, item in enumerate(group):
            if item[0] == 0:
                body.append(item[1])
            elif item[0] < 0:
                flags |= 1 << bit
                body += b"\x00\x00"
            else:
                flags |= 1 << bit
                index = LENGTH_INDEX[item[0]]
                distance = item[1]
                body.append((index << 4) | ((distance >> 8) & 0xF))
                body.append(distance & 0xFF)
        # A short final group still occupies one flag byte. Unused bits stay clear
        # and are not consumed because inflate returns at the end marker.
        out.append(flags)
        out += body
        pos += 8
    return bytes(out)


def compress_subblock_4k(chunk: bytes) -> bytes:
    """Compress one 4 KiB LDEC subblock, falling back to 0x0F literal if larger."""
    if len(chunk) != SUBBLOCK_SIZE:
        raise ValueError(f"LDEC subblock must be {SUBBLOCK_SIZE} bytes, got {len(chunk)}")
    comp = _compress_lz77(chunk)
    # Match vmlinux.bin:lz77_deflate (VMA 0x4018DB04): emit raw 0x0F (4100 B) if larger.
    if len(comp) > len(chunk):
        return b"\x0f\x00" + struct.pack("<H", len(chunk)) + chunk
    return comp


def compress_block(data: bytes) -> bytes:
    """Compress one 64 KiB TPZL page as 16 independent 4 KiB LDEC subblocks."""
    page_size = 1 << BLOCK_SHIFT
    if len(data) != page_size:
        raise ValueError(f"TPZL page must be {page_size} bytes, got {len(data)}")
    return b"".join(
        compress_subblock_4k(data[off : off + SUBBLOCK_SIZE])
        for off in range(0, page_size, SUBBLOCK_SIZE)
    )


def pad_sector(piece: bytes) -> bytes:
    """Append 0x00 so the stream length is a multiple of 512.

    The factory TOC stores that padded length. The next stream begins at
    offset+size, with no gap. inflate() returns on the LZ77 end marker, so
    the zeros are not decoded.
    """
    extra = (-len(piece)) % ALIGN
    if extra:
        piece += b"\x00" * extra
    return piece


def assemble_tpzl(pieces: list[bytes], *, pad: bool = True) -> bytes:
    """Wrap compressed 64 KiB streams in a factory-shaped TPZL container.

    Streams are contiguous: the next one starts at offset+size. With pad=True
    every stream, including the last, is extended with 0x00 to a multiple of
    512 and that length is the TOC size. splice_tpzl passes pad=False: changed
    pages are already padded, and the factory tail is shorter than a sector.
    """
    toc_off = 0x18
    toc_size = len(pieces) * 8
    buf = bytearray(toc_off + toc_size)
    while len(buf) % ALIGN:
        buf.append(0)
    entries: list[tuple[int, int]] = []
    last = len(pieces) - 1
    for index, piece in enumerate(pieces):
        stored = pad_sector(piece) if pad or index != last else piece
        if index != last and len(stored) % ALIGN:
            raise ValueError(f"stream {index} length {len(stored)} is not a multiple of {ALIGN}")
        entries.append((len(buf), len(stored)))
        buf += stored
    if entries and entries[0][0] % ALIGN:
        raise ValueError("first stream is not 512-byte aligned")
    for index, (offset, size) in enumerate(entries):
        if offset % ALIGN or (index != last and size % ALIGN):
            raise ValueError(f"entry {index} is not 512-byte aligned")
        if index + 1 < len(entries) and entries[index + 1][0] != offset + size:
            raise ValueError(f"entry {index} does not meet the next stream")
    struct.pack_into("<4sIII", buf, 0, b"TPZL", BLOCK_SHIFT, toc_off, toc_size)
    for index, (offset, size) in enumerate(entries):
        struct.pack_into("<II", buf, toc_off + index * 8, offset, size)
    return bytes(buf)


# Verified against nand.ko (muminlzp_request) and ldec.ko (boss_hw_ldec_set):
# a 64 KiB TPZL page (shift=16) holds exactly 16 independent 4 KiB LDEC
# subblocks. Worst-case incompressible size is 16 * 4100 = 65600 bytes, which
# pads up to 129 * 512 = 66048 bytes.
CHANGED_STREAM_LIMIT = 129 * ALIGN
VIEW_PAGE_FIRST = 1062
VIEW_PAGE_LAST = 1138


def splice_tpzl(
    stock_blob: bytes,
    stock_ext2: bytes,
    patched_ext2: bytes,
    page_first: int = VIEW_PAGE_FIRST,
    page_last: int = VIEW_PAGE_LAST,
) -> tuple[bytes, list[int]]:
    """Keep factory LZ77 streams and recompress only pages whose ext2 bytes changed.

    Changed pages have to fall inside the viewUnified2.so page span. Their
    padded TOC size must not exceed 129 sectors (66048 bytes).
    """
    block = 1 << BLOCK_SHIFT
    if len(stock_ext2) != len(patched_ext2) or len(stock_ext2) % block:
        raise ValueError("ext2 images differ in length or are not 64 KiB aligned")
    _shift, entries = iter_entries(stock_blob)
    count = len(stock_ext2) // block
    if len(entries) != count:
        raise ValueError(f"stock TOC has {len(entries)} entries, ext2 has {count} pages")
    pieces: list[bytes] = []
    changed: list[int] = []
    for index, (offset, size) in enumerate(entries):
        is_last = index + 1 == count
        if offset % ALIGN or offset > len(stock_blob):
            raise ValueError(f"stock entry {index} is outside the container")
        if not is_last and (size % ALIGN or offset + size > len(stock_blob)):
            raise ValueError(f"stock entry {index} size {size} is not a 512-byte span")
        if not is_last and entries[index + 1][0] != offset + size:
            raise ValueError(f"stock entry {index} is not contiguous with the next")
        # The factory file stops 287 bytes before the last TOC size. Those
        # bytes were never stored; the slot end is 0x5026600 and the file
        # ends at 0x50264E1. The missing tail is filled with 0x00.
        available = stock_blob[offset : min(len(stock_blob), offset + size)]
        if len(available) < size:
            if not is_last:
                raise ValueError(f"stock entry {index} is truncated")
            available += b"\x00" * (size - len(available))
        start = index * block
        if stock_ext2[start : start + block] == patched_ext2[start : start + block]:
            pieces.append(available)
            continue
        if not page_first <= index <= page_last:
            raise ValueError(f"page {index} changed outside {page_first}..{page_last}")
        raw = compress_block(patched_ext2[start : start + block])
        padded = pad_sector(raw)
        if len(padded) > CHANGED_STREAM_LIMIT:
            raise ValueError(
                f"page {index} compresses to {len(padded)} bytes, "
                f"limit is {CHANGED_STREAM_LIMIT}"
            )
        pieces.append(padded)
        changed.append(index)
    if not changed:
        raise ValueError("no ext2 page changed; the library was not patched")
    packed = assemble_tpzl(pieces, pad=False)
    if unpack_tpzl(packed) != patched_ext2:
        raise ValueError("spliced TPZL does not inflate to the patched ext2")
    _shift, packed_entries = iter_entries(packed)
    for index, (offset, size) in enumerate(packed_entries):
        stock_off, stock_size = entries[index]
        if index in changed:
            continue
        factory = stock_blob[stock_off : min(len(stock_blob), stock_off + stock_size)]
        got = packed[offset : offset + size]
        if got[: len(factory)] != factory or any(got[len(factory) :]):
            raise ValueError(f"unchanged page {index} was not copied from the factory stream")
    return packed, changed


def pack_tpzl(ext2: bytes) -> bytes:
    block = 1 << BLOCK_SHIFT
    if len(ext2) % block:
        raise ValueError("ext2 size is not a multiple of 64 KiB")
    pieces = []
    total = len(ext2) // block
    for index in range(total):
        pieces.append(compress_block(ext2[index * block : (index + 1) * block]))
        if index % 256 == 0:
            print(f"compressed {index}/{total}", flush=True)
    return assemble_tpzl(pieces)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> None:
    print("unpack stock nflasha15")
    blob = PART.read_bytes()
    _shift, entries = iter_entries(blob)
    print(f"entries {len(entries)} file {len(blob)} crc32 {zlib.crc32(blob) & 0xFFFFFFFF:08x}")
    if any(offset % ALIGN for offset, _size in entries):
        raise SystemExit("stock TOC offset is not 512-byte aligned")
    plain = unpack_tpzl(blob)
    ext2 = EXT2.read_bytes()
    if plain != ext2:
        raise SystemExit(
            f"stock TPZL inflates to {len(plain)} bytes, ext2 is {len(ext2)}"
        )
    print(f"stock unpack matches {EXT2.name} ({len(ext2)} bytes)")
    print("repack unchanged ext2")
    packed = pack_tpzl(ext2)
    if len(packed) > LIMIT:
        raise SystemExit(f"repack is {len(packed)} bytes, limit is {LIMIT}")
    if len(packed) % ALIGN:
        raise SystemExit(f"repack length {len(packed)} is not a multiple of {ALIGN}")
    _shift, packed_entries = iter_entries(packed)
    if any(offset % ALIGN for offset, _size in packed_entries):
        raise SystemExit("repack TOC offset is not 512-byte aligned")
    last_off, last_size = packed_entries[-1]
    aligned_end = (last_off + last_size + ALIGN - 1) & ~(ALIGN - 1)
    tail = packed[last_off + last_size :]
    if any(tail) or len(packed) != aligned_end:
        raise SystemExit(
            f"last stream ends at {last_off + last_size:#x}, "
            f"file {len(packed):#x} is not zero-padded to {aligned_end:#x}"
        )
    again = unpack_tpzl(packed)
    if again != ext2:
        raise SystemExit("repack does not inflate back to the ext2 image")
    OUT.parent.mkdir(exist_ok=True)
    OUT.write_bytes(packed)
    crc = zlib.crc32(packed) & 0xFFFFFFFF
    print(
        f"wrote {OUT} size {len(packed)} ({len(packed):#x}) "
        f"crc32 {crc:08x} limit {LIMIT:#x} margin {LIMIT - len(packed)}"
    )


if __name__ == "__main__":
    main()
