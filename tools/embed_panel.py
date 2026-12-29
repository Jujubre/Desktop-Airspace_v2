"""Compress the standalone settings page into the environment build directory."""
import gzip
from pathlib import Path

Import("env")
source = Path(env.subst("$PROJECT_DIR")) / "firmware/include/web/SettingsPanel.inc"
html = source.read_bytes().strip()
assert html.startswith(b'R"HTML(') and html.endswith(b')HTML"')
data = gzip.compress(html[7:-6], mtime=0)
build = Path(env.subst("$BUILD_DIR"))
build.mkdir(parents=True, exist_ok=True)
target = build / "SettingsPanel.gz.inc"
content = ",".join(map(str, data))
if not target.exists() or target.read_text() != content:
    target.write_text(content)
env.Append(CPPPATH=[str(build)])
