"""Every visible pixel matches the original atlas in all 112 orientations."""
from pathlib import Path
import shutil
import subprocess
import pytest

def test_packed_sprite_atlas(tmp_path):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    native = Path(__file__).resolve().parent / "native"
    binary = tmp_path / "sprite-atlas"
    subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                    str(native / "sprite_atlas.cpp"), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
