from pathlib import Path
import shutil
import subprocess
import pytest

def test_remote_identity_command_scope_versions_and_backoff(tmp_path, arduinojson_include):
    compiler=shutil.which("c++")
    if not compiler: pytest.skip("A host C++ compiler is required")
    firmware=Path(__file__).resolve().parents[1]
    binary=tmp_path / "remote-behavior"
    subprocess.run([compiler,"-std=c++17","-O2","-Wall","-Wextra","-Werror","-I",str(arduinojson_include),"-I",str(firmware / "include"),str(firmware / "tests/native/remote_behavior.cpp"),"-o",str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
