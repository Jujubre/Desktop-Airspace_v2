"""Validate persistent raster identity, integrity and interrupted files."""
from pathlib import Path
import shutil
import subprocess
import pytest

@pytest.fixture(scope="module")
def map_cache_binary(tmp_path_factory):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    binary = tmp_path_factory.mktemp("native-map-cache") / "map-cache"
    subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", str(firmware / "include"),
                    str(firmware / "tests/native/map_cache.cpp"), "-o", str(binary)], check=True)
    return binary

@pytest.mark.parametrize("scenario", ["cooperative_write", "roundtrip", "corruption", "metadata", "truncated"])
def test_map_cache(map_cache_binary, scenario):
    subprocess.run([str(map_cache_binary), scenario], check=True)
