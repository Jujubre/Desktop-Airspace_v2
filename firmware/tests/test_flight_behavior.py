"""Exercise the production follow-mode decoder, identity, dates and rate policy."""
from pathlib import Path
import shutil
import subprocess
import pytest


@pytest.fixture(scope="module")
def flight_binary(tmp_path_factory):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    include = firmware.parent / ".pio/libdeps/spotpear_s3_touch_lcd_28d/ArduinoJson/src"
    binary = tmp_path_factory.mktemp("native-flight") / "flight-behavior"
    subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", str(include), "-I", str(firmware / "include"),
                    str(firmware / "tests/native/flight_behavior.cpp"), "-o", str(binary)], check=True)
    return binary


@pytest.mark.parametrize("scenario", [
    "arrival_evidence", "arrival_session", "arrival_ui", "atlas", "identity_and_date", "stale_and_missing", "fresh_and_lock", "ambiguous",
    "activation_window", "midnight_recovery", "session_persistence", "polling", "route_fixture", "geometry", "globe_geometry", "cached_snapshot", "oceanic_budget", "adsc", "coverage_and_discovery", "adsc_acquisition", "airframes", "estimation", "airframes_schedule", "flight_controls_and_places",
])
def test_flight_behavior(flight_binary, scenario):
    fixture = Path(__file__).parent / "fixtures" / ("flight-adsc-avio.json" if scenario in ("adsc", "adsc_acquisition") else "flight-route-ac870.json")
    if scenario in ("airframes", "midnight_recovery", "session_persistence"):
        fixture=Path(__file__).parent / "fixtures/flight-airframes-af174.json"
    if scenario=="atlas":
        fixture=Path(__file__).resolve().parents[2] / "assets/flight/atlas.bin"
    subprocess.run([str(flight_binary), scenario, str(fixture)], check=True)
