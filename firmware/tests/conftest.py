import os
from pathlib import Path

import pytest


@pytest.fixture(scope="session")
def arduinojson_include():
    repo = Path(__file__).resolve().parents[2]
    deps = Path(os.environ.get("PLATFORMIO_LIBDEPS_DIR", repo / ".pio/libdeps"))
    for env in ("waveshare_s3_touch_lcd_28c", "spotpear_s3_touch_lcd_28d"):
        include = deps / env / "ArduinoJson/src"
        if (include / "ArduinoJson.h").is_file():
            return include
    pytest.fail("Run pio run to install ArduinoJson before running firmware tests")
