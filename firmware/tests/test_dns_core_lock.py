from pathlib import Path
import shutil
import subprocess
import pytest


def test_pending_ntp_callback_and_existing_core_lock(tmp_path):
    compiler=shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware=Path(__file__).resolve().parents[1]
    native=firmware / "tests/native"
    binary=tmp_path / "dns-core-lock"
    subprocess.run([compiler,"-std=c++11","-Wall","-Wextra","-Werror","-I",str(native / "dns"),
                    str(native / "dns_core_lock.cpp"),str(firmware / "src/network/DnsCoreLock.cpp"),
                    "-o",str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
