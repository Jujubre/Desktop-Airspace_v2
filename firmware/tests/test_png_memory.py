"""Decode overlapping scanlines exactly, including filters, errors and Adam7.

Large native maps must stay below 2 MB of live decoder allocations; copying the
native RGBA image would exceed that budget even before RGB conversion.
"""
from pathlib import Path
import shutil
import struct
import subprocess
import zlib
import pytest


@pytest.fixture(scope="module")
def png_decoder(tmp_path_factory):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    binary = tmp_path_factory.mktemp("png") / "decoder"
    subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra",
                    "-DLODEPNG_NO_COMPILE_ALLOCATORS", "-DLODEPNG_NO_COMPILE_ENCODER",
                    "-DLODEPNG_NO_COMPILE_DISK", "-I", str(firmware / "include"),
                    str(firmware / "tests/native/png_memory.cpp"),
                    str(firmware / "src/third_party/lodepng/lodepng.cpp"),
                    "-o", str(binary)], check=True)
    return binary


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def paeth(a, b, c):
    p = a + b - c
    distances = [abs(p - a), abs(p - b), abs(p - c)]
    return [a, b, c][distances.index(min(distances))]


def filtered(rows, channels, force_filter=None):
    result = bytearray()
    previous = bytes(len(rows[0])) if rows else b""
    for y, row in enumerate(rows):
        mode = y % 5 if force_filter is None else force_filter
        result.append(mode)
        for i, value in enumerate(row):
            a = row[i - channels] if i >= channels else 0
            b = previous[i]
            c = previous[i - channels] if i >= channels else 0
            predictor = [0, a, b, (a + b) // 2, paeth(a, b, c)][mode] if mode < 5 else 0
            result.append((value - predictor) & 255)
        previous = row
    return bytes(result)


@pytest.mark.parametrize("channels,interlaced,mode", [
    (3, False, None), (4, False, None),
    *[(4, False, mode) for mode in range(5)],
    (3, True, None), (4, True, None), (4, False, 5),
])
def test_png_pixels_and_peak_memory(png_decoder, tmp_path, channels, interlaced, mode):
    size = 35 if interlaced or mode == 5 else 576
    rows = [bytes((x * 7 + y * 13 + c * 37) & 255
                  for x in range(size) for c in range(channels)) for y in range(size)]
    if interlaced:
        raw = b""
        for x0, y0, dx, dy in [(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8),
                              (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)]:
            sub = [b"".join(rows[y][x * channels:(x + 1) * channels]
                            for x in range(x0, size, dx)) for y in range(y0, size, dy)]
            raw += filtered(sub, channels)
    else:
        raw = filtered(rows, channels, mode)
    png = (b"\x89PNG\r\n\x1a\n" +
           chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 2 if channels == 3 else 6, 0, 0, interlaced)) +
           chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
    source, expected = tmp_path / "map.png", tmp_path / "pixels.raw"
    source.write_bytes(png)
    expected.write_bytes(b"".join(rows))
    subprocess.run([str(png_decoder), str(source), str(expected),
                    "36" if mode == 5 else "0", "2000000"], check=True)
