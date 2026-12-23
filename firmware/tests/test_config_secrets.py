"""Verify credential redaction, explicit updates and patched JSON conversions."""
from pathlib import Path
import os
import shutil
import subprocess
import pytest


@pytest.fixture(scope="module")
def secrets_binary(tmp_path_factory):
    compiler = shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware = Path(__file__).resolve().parents[1]
    deps = Path(os.environ.get("PLATFORMIO_LIBDEPS_DIR", str(firmware.parent / ".pio/libdeps")))
    include = deps / "spotpear_s3_touch_lcd_28d/ArduinoJson/src"
    binary = tmp_path_factory.mktemp("native-secrets") / "config-secrets"
    subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", str(include), "-I", str(firmware / "include"),
                    str(firmware / "tests/native/config_secrets.cpp"), "-o", str(binary)], check=True)
    return binary


@pytest.mark.parametrize("scenario", ["redaction", "empty_secrets", "secret_update", "airframes_auth", "setup_progress", "partial_toggles", "patched_numeric"])
def test_config_secrets(secrets_binary, scenario):
    subprocess.run([str(secrets_binary), scenario], check=True)
