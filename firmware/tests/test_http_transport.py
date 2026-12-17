"""Keep TLS gaps from truncating JSON; accept current HTTP/1.1 body framing."""
from pathlib import Path
import shutil
import subprocess
import pytest

@pytest.fixture(scope="module")
def transport_binary(tmp_path_factory):
    compiler=shutil.which("c++")
    if not compiler:
        pytest.skip("A host C++ compiler is required")
    firmware=Path(__file__).resolve().parents[1]
    binary=tmp_path_factory.mktemp("transport") / "transport"
    subprocess.run([compiler,"-std=c++17","-O2","-Wall","-Wextra","-Werror",
                    "-I",str(firmware / "tests/native/transport_stubs"),
                    "-I",str(firmware / "include"),
                    str(firmware / "tests/native/http_transport.cpp"),"-o",str(binary)],check=True)
    return binary

@pytest.mark.parametrize("scenario",["tls_gaps","http_framing"])
def test_http_transport(transport_binary,scenario):
    subprocess.run([str(transport_binary),scenario],check=True)
