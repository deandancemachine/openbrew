# OpenBrew

OpenBrew is an independent, source-available fork of Gaggiuino for the Gaggia
Classic. The first milestone is a buildable legacy reference. The port targets
the Peak Coffee PCB v4 with an STM32U585 controller and the 4.3-inch
<code>ESP32-8048S043C</code> display. Compatibility with the installed kit is
unverified.

- The fork's default branch was verified at [6d5594e](https://github.com/deandancemachine/openbrew/commit/6d5594ede5fe674a9756a2af6e803ab3d873c1b1).
- The [legacy baseline](https://github.com/deandancemachine/openbrew/tree/openbrew/legacy-baseline)
  points to [bddc57a63552b921a9f54024e41bc04965fa8dd8](https://github.com/Zer0-bit/gaggiuino/commit/bddc57a63552b921a9f54024e41bc04965fa8dd8),
  the upstream [release/stm32-blackpill](https://github.com/Zer0-bit/gaggiuino/tree/release/stm32-blackpill)
  tip verified for this work. OpenBrew development starts from that commit.

## Build and test on a computer

Use Git, Python 3.9 or later, and GCC/G++ with C++17 support for the native
tests. Use a fresh checkout for baseline comparisons and leave the espresso
machine disconnected.

~~~sh
git clone --branch openbrew/foundation https://github.com/deandancemachine/openbrew.git
cd openbrew
python -m venv .pio/venv
~~~

Activate the environment with <code>source .pio/venv/bin/activate</code> on
Linux/macOS. In PowerShell, use <code>.\.pio\venv\Scripts\Activate.ps1</code>,
or call <code>.\.pio\venv\Scripts\python.exe</code> in place of <code>python</code>
below.

~~~sh
python -m pip install 'platformio==6.1.18'
python scripts/check-legacy.py build
python scripts/check-legacy.py test
~~~

The build command compiles the legacy STM32F411 BlackPill controller variants
and scales calibration utility. The test command runs the existing PlatformIO
Native suite on the computer. Keep generated firmware as a local build
artifact for the F411 reference.

The current firmware build is blocked by a missing STM32 Arduino framework
version in the PlatformIO registry. See the CI plan for the exact dependency.

- [Legacy build matrix and CI plan](docs/legacy-ci.md)
- [PCB v4 and 4.3-inch display investigation](docs/pcb-v4-compatibility.md)

## Attribution and license

The inherited firmware is by [Zer0-bit and Gaggiuino contributors](https://github.com/Zer0-bit/gaggiuino).
See the [original README](https://github.com/Zer0-bit/gaggiuino/blob/bddc57a63552b921a9f54024e41bc04965fa8dd8/README.md)
and Git history. This OpenBrew change adds build tooling and project notes.
The upstream [LICENSE](LICENSE) is Creative Commons Attribution-NonCommercial
4.0 International (CC BY-NC 4.0). The license requires attribution and
identification of changes when sharing. It permits use under its
NonCommercial terms. Third-party dependencies may have separate terms.
