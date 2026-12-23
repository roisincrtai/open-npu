"""Run a binary queue in the workstation simulator."""

import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

SIMULATOR = Path(__file__).resolve().parents[1] / "build" / "open-npu"


def run(queue, host):
    with TemporaryDirectory() as directory:
        root = Path(directory)
        commands, source, result = (root / f for f in ("queue", "input", "output"))
        commands.write_bytes(queue)
        source.write_bytes(host)
        subprocess.run([SIMULATOR, commands, source, result], check=True,
                       capture_output=True, text=True)
        return result.read_bytes()
