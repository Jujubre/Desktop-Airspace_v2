"""Keep network admission usable with DMA buffers while respecting both heaps."""
from pathlib import Path
import shutil
import subprocess
import pytest

def test_tls_memory_headroom(tmp_path):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    binary = tmp_path / "tls-memory"
    subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", str(firmware / "include"), str(firmware / "tests/native/tls_memory.cpp"),
                    "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
