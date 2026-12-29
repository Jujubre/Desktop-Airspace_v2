"""Run the production connection controller and gesture helpers on the host."""
from pathlib import Path
import shutil
import subprocess

import pytest


@pytest.fixture(scope="module")
def setup_binary(tmp_path_factory):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is needed for setup behavior tests")
    firmware = Path(__file__).resolve().parents[1]
    native = firmware / "tests" / "native"
    binary = tmp_path_factory.mktemp("native-setup") / "setup-behavior"
    subprocess.run(
        [compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror",
         "-I", str(native), "-I", str(firmware / "include"),
         str(native / "setup_behavior.cpp"),
         str(firmware / "src" / "network" / "WifiSetup.cpp"),
         "-o", str(binary)], check=True,
    )
    return binary


@pytest.mark.parametrize("scenario", [
    "first_boot", "guided_setup", "handoff_timeout", "handoff_loss", "handoff_no_phone", "unfinished_reboot", "missing_network", "bad_password", "connection_loss",
    "manual_setup", "hotspot_failure", "clock_wrap", "hotspot_timeout",
    "failed_join_timeout", "manual_stop", "gestures",
])
def test_setup_behavior(setup_binary, scenario):
    subprocess.run([str(setup_binary), scenario], check=True)
