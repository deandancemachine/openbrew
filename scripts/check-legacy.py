"""Run the legacy BlackPill builds or native tests on the host."""

import argparse
from pathlib import Path
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("check", choices=("build", "test"))
    args = parser.parse_args()

    commands = {
        "build": (
            "run",
            "-e", "lego-stlink",
            "-e", "all-pcb-stlink",
            "-e", "scales-calibration-stlink",
        ),
        "test": ("test", "-e", "test"),
    }
    project_root = Path(__file__).resolve().parents[1]
    return subprocess.call(
        [sys.executable, "-m", "platformio", *commands[args.check]],
        cwd=project_root,
    )


if __name__ == "__main__":
    sys.exit(main())
