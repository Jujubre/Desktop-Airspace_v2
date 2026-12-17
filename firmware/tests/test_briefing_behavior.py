"""Exercise Montreal source samples, spatial matching, caches and briefing navigation."""
from pathlib import Path
import os
import shutil
import subprocess
import pytest

@pytest.fixture(scope="module")
def briefing_binary(tmp_path_factory):
    compiler=shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware=Path(__file__).resolve().parents[1]
    deps=Path(os.environ.get("PLATFORMIO_LIBDEPS_DIR",str(firmware.parent / ".pio/libdeps")))
    binary=tmp_path_factory.mktemp("native-briefing") / "briefing-behavior"
    subprocess.run([compiler,"-std=c++17","-O2","-Wall","-Wextra","-Werror",
                    "-I",str(deps / "spotpear_s3_touch_lcd_28d/ArduinoJson/src"),
                    "-I",str(firmware / "include"),str(firmware / "tests/native/briefing_behavior.cpp"),
                    "-o",str(binary)],check=True)
    return binary

@pytest.mark.parametrize("scenario",["cooperative_json","montreal_pireps","canadian_pireps","canadian_sigmet","geometry","dateline","validity_cache","limits_and_unknowns","navigation_time"])
def test_briefing_behavior(briefing_binary,scenario):
    subprocess.run([str(briefing_binary),scenario,str(Path(__file__).parent / "fixtures")],check=True)
