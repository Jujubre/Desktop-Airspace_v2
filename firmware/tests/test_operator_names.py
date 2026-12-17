"""Verify registry-backed recovery without changing aircraft ownership."""
from pathlib import Path
import shutil
import subprocess
import pytest

@pytest.fixture(scope="module")
def operator_binary(tmp_path_factory):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    binary = tmp_path_factory.mktemp("native-operators") / "operator-names"
    subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", str(firmware / "include"),
                    str(firmware / "tests/native/operator_names.cpp"), "-o", str(binary)], check=True)
    return binary

@pytest.mark.parametrize("scenario", ["c_grtc", "identity", "registry", "unicode"])
def test_operator_names(operator_binary, scenario):
    subprocess.run([str(operator_binary), scenario], check=True)
