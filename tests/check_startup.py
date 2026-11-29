"""Exercise local startup from an isolated artifact. Never contact a game server."""
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
from pathlib import Path


def main(executable):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp) / "package"
        shutil.copytree(executable.parent, root)
        exe = root / executable.name

        env = os.environ.copy()
        if os.name == "nt":
            # os.environ normalizes Windows keys; its plain dict copy does not.
            windows = Path(os.environ["SystemRoot"])
            env["PATH"] = os.pathsep.join(map(str, (windows / "System32", windows)))

        def check(code, message, args=("--check",)):
            result = subprocess.run([str(exe), *args], cwd=root, env=env, timeout=20,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            if result.returncode != code or message not in result.stdout:
                status = result.returncode & 0xffffffff  # Preserve a Windows loader/crash status.
                raise RuntimeError(f"Expected exit {code} and {message!r}; got {result.returncode} "
                                   f"(0x{status:08X}): {result.stdout or '[no console output]'}")

        check(0, "No ports opened")
        config = root / "config.json"
        settings = json.loads(config.read_text(encoding="utf-8"))
        # Existing configs without https_port keep the default. A literal needs no DNS.
        settings["server"] = {"address": "192.0.2.10", "port": 16999}
        config.write_text(json.dumps(settings), encoding="utf-8")
        check(0, "192.0.2.10:443")
        # A bad file sink must fall back to the console, not crash the destructor.
        (root / "proxy.log").unlink()
        (root / "proxy.log").mkdir()
        settings["server"].update(address="gtps.example.net", https_port=8443)
        config.write_text(json.dumps(settings), encoding="utf-8")
        check(0, "gtps.example.net:8443")
        settings["server"]["https_port"] = 65536
        config.write_text(json.dumps(settings), encoding="utf-8")
        check(1, "server.https_port")
        # Exercise normal bootstrap too: a port conflict must exit cleanly before HTTPS starts.
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as held:
            if os.name == "nt":
                held.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            held.bind(("127.0.0.1", 0))
            settings["server"].update(port=held.getsockname()[1], https_port=443)
            config.write_text(json.dumps(settings), encoding="utf-8")
            check(1, "Cannot start local game listener", args=())
        config.unlink()
        (root / "resources/key.pem").unlink()
        check(1, "resources/key.pem")


if __name__ == "__main__":
    try:
        main(Path(sys.argv[1]).resolve(strict=True))
    except Exception as error:
        if os.environ.get("GITHUB_ACTIONS") == "true":
            # Show the actual startup failure on the Actions/checks page, not just "exit code 1".
            detail = str(error).replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")
            print(f"::error title=Packaged startup failed::{detail}", flush=True)
        raise
