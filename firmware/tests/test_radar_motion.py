"""Run the production radar engine against delayed fixes and page-return timing."""
from pathlib import Path
import shutil
import subprocess
import pytest

@pytest.fixture(scope="module")
def motion_binary(tmp_path_factory):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    native = firmware / "tests" / "native"
    binary = tmp_path_factory.mktemp("native-motion") / "radar-motion"
    subprocess.run([compiler, "-std=c++17", "-O2", "-I", str(native),
                    "-I", str(firmware / "include"), str(native / "radar_motion.cpp"),
                    str(firmware / "src/radar/RadarEngine.cpp"),
                    str(firmware / "src/geo/Geo.cpp"), "-o", str(binary)], check=True)
    return binary

@pytest.mark.parametrize("scenario", ["return_motion", "late_tick", "missed_report", "turn_and_scope"])
def test_radar_motion(motion_binary, scenario):
    subprocess.run([str(motion_binary), scenario], check=True)
