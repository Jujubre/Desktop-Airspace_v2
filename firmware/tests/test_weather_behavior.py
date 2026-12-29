"""Decode actual AWC JSON and check navigation, time, station choice and report paging."""
from pathlib import Path
import shutil
import subprocess
import pytest

@pytest.fixture(scope="module")
def weather_binary(tmp_path_factory, arduinojson_include):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    binary = tmp_path_factory.mktemp("native-weather") / "weather-behavior"
    subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", str(arduinojson_include), "-I", str(firmware / "include"),
                    str(firmware / "tests/native/weather_behavior.cpp"),
                    str(firmware / "src/geo/Geo.cpp"), "-o", str(binary)], check=True)
    return binary

@pytest.mark.parametrize("scenario", [
    "conditions", "station_selection", "taf_groups", "live_shape",
    "utc_and_pagination", "navigation", "dateline", "report_colors", "local_time", "flight_categories",
])
def test_weather_behavior(weather_binary, scenario):
    fixture = Path(__file__).parent / "fixtures/weather-taf-cyul.json"
    subprocess.run([str(weather_binary), scenario, str(fixture)], check=True)
