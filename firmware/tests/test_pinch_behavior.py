"""Use production touch decoding/pinch tracking and radar projection on the host."""
from pathlib import Path
import shutil
import subprocess
import pytest

@pytest.fixture(scope="module")
def pinch_binary(tmp_path_factory):
    compiler=shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware=Path(__file__).resolve().parents[1]
    native=firmware / "tests/native"
    binary=tmp_path_factory.mktemp("native-pinch") / "pinch-behavior"
    subprocess.run([compiler,"-std=c++17","-O2","-Wall","-Wextra","-Werror",
                    "-I",str(native),"-I",str(firmware / "include"),
                    str(native / "pinch_behavior.cpp"),str(firmware / "src/radar/RadarEngine.cpp"),
                    str(firmware / "src/geo/Geo.cpp"),"-o",str(binary)],check=True)
    return binary

@pytest.mark.parametrize("scenario", [
    "decode","config","commit","noise_and_limits","identities_and_rotation","cancellation","radar_integration","flight_globe",
])
def test_pinch_behavior(pinch_binary,scenario):
    subprocess.run([str(pinch_binary),scenario],check=True)
