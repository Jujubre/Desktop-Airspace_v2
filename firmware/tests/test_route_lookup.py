"""Exercise route cache outcomes, visible states and production model merging."""
from pathlib import Path
import shutil
import subprocess
import pytest

@pytest.fixture(scope="module")
def route_binary(tmp_path_factory):
    compiler=shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware=Path(__file__).resolve().parents[1]
    native=firmware / "tests/native"
    binary=tmp_path_factory.mktemp("native-route") / "route-lookup"
    subprocess.run([compiler,"-std=c++17","-O2","-Wall","-Wextra","-Werror",
                    "-I",str(native),"-I",str(firmware / "include"),
                    str(native / "route_lookup.cpp"),str(firmware / "src/radar/RadarEngine.cpp"),
                    str(firmware / "src/geo/Geo.cpp"),"-o",str(binary)],check=True)
    return binary

@pytest.mark.parametrize("scenario",["normalization","cache","states","model_lifecycle"])
def test_route_lookup(route_binary,scenario):
    subprocess.run([str(route_binary),scenario],check=True)
