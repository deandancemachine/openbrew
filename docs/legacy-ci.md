# Legacy build and CI plan

The reference is upstream commit
[bddc57a63552b921a9f54024e41bc04965fa8dd8](https://github.com/Zer0-bit/gaggiuino/commit/bddc57a63552b921a9f54024e41bc04965fa8dd8).
The root [PlatformIO configuration](../platformio.ini) uses Arduino on
<code>ststm32@15.6.0</code> and <code>blackpill_f411ce</code>.
<code>scripts/custom-src-dir.py</code> selects <code>src/</code> or
<code>scales-calibration/</code>. The version script derives the version
string from <code>git describe --always</code>.

| Check | Environment | Scope |
| --- | --- | --- |
| LEGO controller build | <code>lego-stlink</code> | Upstream CI controller target, with MAX6675 and valve relay enabled |
| Integrated PCB build | <code>all-pcb-stlink</code> | Legacy F411 single-board variant with MAX31855 |
| Scales calibration build | <code>scales-calibration-stlink</code> | Separate calibration utility |
| Host tests | <code>test</code> | Native Unity tests for pressure profiling, pump behavior and profile serialization |

The root configuration also defines two forced-predictive legacy variants.
The first CI matrix covers the three build targets above and the existing
host test suite.

## Baseline status

On Windows with PlatformIO Core 6.1.18, the unmodified build installed the
STM32 platform, ARM compiler and CMSIS packages, then stopped before compiling
the first target. <code>ststm32@15.6.0</code> requests
<code>platformio/framework-arduinoststm32 @ ~4.20400.0</code>, which the
PlatformIO registry currently omits from its published versions. Evaluate
the STM32duino 2.4.0 source tag or an attributable archived package in a
separate dependency change and compare the resolved framework and build results
before calling the baseline reproducible.
[PlatformIO package metadata](https://api.registry.platformio.org/v3/packages/platformio/tool/framework-arduinoststm32)
[STM32duino 2.4.0 release](https://github.com/stm32duino/Arduino_Core_STM32/releases/tag/2.4.0)

The native suite compiled with Windows GCC 16.2.0. Five pressure-profiler
tests passed, then the test executable exited with code 3. Reproduce on the
Linux runner and diagnose the early exit before making the suite a required
check.

## CI rollout

1. Record a clean run at the pinned commit using the environment names above.
   Retain the build and test summaries, runner OS, Python and PlatformIO
   versions, <code>git describe --always</code> output, and resolved platform,
   framework, toolchain and library versions.
2. Add a dedicated GitHub Actions workflow that runs on pushes to the
   development branch and on pull requests targeting the fork's development
   or legacy baseline branches. Use a fixed Linux runner image label and
   Python minor version, the Core version from the bootstrap, read-only
   repository permissions, and a clean checkout. Give each matrix entry its
   own job and add a separate job for the native tests. Scope CI to compilation
   and host execution. Publish logs and size reports for diagnosis.
3. Verify two clean runs. The current configuration includes Git dependencies
   on moving refs and version ranges. Record their resolved revisions,
   then pin them in a follow-up before treating repeated builds as reproducible.
   Keep local <code>extra_defines.ini</code> out of the baseline runs.

The inherited [Compile Sketch workflow](../.github/workflows/compile-sketch.yml)
uses upstream branch filters and a SonarCloud credential for its analysis
step. The planned workflow can use the existing tests with a plain compiler
and PlatformIO. Review the inherited lint/static analysis jobs separately
once the baseline compiles because the current clang-tidy flags include
<code>--fix</code>.
