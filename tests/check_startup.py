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
            windows = Path(env["SystemRoot"])
            env["PATH"] = os.pathsep.join(map(str, (windows / "System32", windows)))

        def check(code, message, args=("--check",)):
            result = subprocess.run([str(exe), *args], cwd=root, env=env, timeout=20,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            if result.returncode != code or message not in result.stdout:
                raise RuntimeError(f"{args} returned {result.returncode}: {result.stdout}")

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
    main(Path(sys.argv[1]).resolve(strict=True))
