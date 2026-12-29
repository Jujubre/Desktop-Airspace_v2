"""Exercise the production renderer with a captured LCD framebuffer."""
from pathlib import Path
import shutil
import subprocess

import pytest


@pytest.fixture(scope="module")
def render_binary(tmp_path_factory):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    native = firmware / "tests" / "native"
    binary = tmp_path_factory.mktemp("native-render") / "render-behavior"
    subprocess.run(
        [compiler, "-std=c++11", "-O2", "-I", str(native), "-I", str(firmware / "include"),
         str(native / "render_behavior.cpp"), "-o", str(binary)], check=True,
    )
    return binary


@pytest.mark.parametrize("scenario", [
    "incremental", "aircraft_changes", "scene_cache", "setup_feedback", "guided_setup", "page_transitions", "moving_page_return", "weather_page", "briefing_page", "weather_symbols", "utf8_text", "detail_scroll", "model_scroll", "detail_identity", "c_grtc_accents", "map_crop", "pinch_overlay", "raster_zoom", "route_feedback", "blend_accuracy", "triangle_spans", "highlight_matching", "highlight_cache", "highlight_mid_build", "highlight_revert",
])
def test_render_behavior(render_binary, scenario):
    subprocess.run([str(render_binary), scenario], check=True)
