"""Capture the production follow page, caching and transitions to existing pages."""
from pathlib import Path
import shutil
import subprocess
import pytest


@pytest.fixture(scope="module")
def flight_render_binary(tmp_path_factory):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    native = firmware / "tests/native"
    binary = tmp_path_factory.mktemp("flight-render") / "flight-render"
    subprocess.run([compiler, "-std=c++11", "-O2", "-I", str(native), "-I", str(firmware / "include"),
                    str(native / "flight_render_behavior.cpp"), "-o", str(binary)], check=True)
    return binary


@pytest.mark.parametrize("scenario", ["map", "times", "relief", "cockpit", "stale", "transitions", "dateline", "polar", "globe_cache", "no_coverage", "estimated", "estimate_long", "zoom", "zoom_response", "cockpit_missing", "cockpit_northamerica", "idle", "idle_local", "idle_transition"])
@pytest.mark.parametrize("atlas", [False, True])
def test_flight_render(flight_render_binary, scenario, atlas, tmp_path):
    args=[str(flight_render_binary), scenario]
    if atlas:
        args += [str(tmp_path / "preview.ppm"), str(Path(__file__).resolve().parents[2] / "assets/flight/atlas.bin")]
        if scenario=="relief":
            args.append(str(Path(__file__).resolve().parents[2]/"assets/flight/relief.bin"))
    subprocess.run(args, check=True)
