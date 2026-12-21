# OpenBrew LVGL display

The <code>gen3/display</code> ESP-IDF component provides an 800 × 480
LVGL 9.4.0 view for the ESP32-S3. The ESP-IDF board application
supplies the panel, touch input and LVGL task. The view receives controller
snapshots and emits user requests through a callback.

## Idle

- The temperature card shows the current boiler temperature and the
  acknowledged target. The buttons request one-degree Celsius changes.
- The target shot weight uses one-gram steps. The optional water and scale
  row shows tank percentage and measured scale weight when available.
- The bottom picker uses the five default profiles in their existing slot
  order. The display catalog carries their names, temperature setpoints and
  target weights. In the inherited defaults, the target weight is dose times
  the profile's preset ratio. The controller retains ownership of each
  profile’s preinfusion, transitions and brew phases.
  [Default profile definitions](https://github.com/deandancemachine/openbrew/blob/3b19e86dabae171aa43f3d550e032343c5ee36f8/src/eeprom_data/default_profiles.h)
  [Target weight calculation](https://github.com/deandancemachine/openbrew/blob/3b19e86dabae171aa43f3d550e032343c5ee36f8/src/gaggiuino.ino)

## Brewing

The three aligned traces show boiler temperature, weight and brew pressure
on a shared elapsed-time axis. Solid lines show the live readings. The
weight reading uses the controller's predicted shot weight. Dotted lines
show the profile's expected values when the controller supplies them for
the same elapsed time. The plots show the most recent 40 seconds with up to
one stored sample per second. The current readouts update with incoming
snapshots. Missing samples leave gaps.

Stop requests go to the controller through the view callback. The adapter
can show a pending request and disable repeated taps while awaiting a
reply. The display remains in brewing mode until a connected snapshot
confirms the shot has ended. An offline view marks current readings
unavailable and keeps the existing trace visible.

## System and Maintenance

Open **System** from the idle screen. The menu groups Boiler, Machine,
Display, Scales, Water & lighting, Network & services, Maintenance, and
About & updates. It follows the setting categories in Gaggiuino's Gen 3
documentation. [User manual](https://gaggiuino.github.io/#/learning/user-manual-gen3?id=settings)
[Settings API](https://gaggiuino.github.io/#/rest-api/rest-api?id=settings-api)
[Release notes](https://github.com/Zer0-bit/gaggiuino/releases)

**Water & scale panel** controls whether the two idle readings are visible.
**Close graph at brew off** returns to idle after the controller confirms
the shot ended. The display owns both switches. The panel defaults to visible and automatic
graph closing defaults to off. On ESP-IDF, initialize NVS before creating
the display. Each successful change commits both flags in one versioned byte
in the `openbrew_ui` namespace under `preferences`. Missing or invalid
records select the defaults. If a write fails, the control keeps its previous
value. Both switches work while the controller is offline. Native callers can
supply storage with `openbrew_display_create_with_store`.
Maintenance lists service history, flush and backflush, descale, and
pump, valve and LED tests. Entries marked **Backend required** are
unavailable until their display or controller services are implemented.
Maintenance pages send no machine commands.

### Host maintenance tests

The native test suite exercises a simulated controller for issue #8.
From the [native test build directory](#native-preview-and-test), run
`ctest -R maintenance_simulation --output-on-failure`. The fixtures supply
capabilities, interlocks, fault and brew state, and the simulated clock.
Heartbeat and run intervals are fixture values.

The controller assigns a run ID to each accepted start. Requests carry a
boot ID, display session, and sequence number. Repeating the latest
identical request replays its reply. An earlier request or a cancellation
for another run cannot change an active operation. A run terminates on
completion, cancellation, a fault or interlock loss, timeout, or display
disconnect or heartbeat expiry. A delayed tick uses the earlier deadline
if both elapsed, with link loss winning a tie. Each terminal run adds one
entry to the in-memory history, which keeps the latest eight entries.

The simulator links only into the native test. Issue #2 still needs the
board application and verified interlocks. Issue #8 needs the production
maintenance protocol and display integration, persistent history, and
bench confirmation of safe outputs for each operation and failure path.

## Integration

The [UART machine link](stm32-display-link.md) connects the view to the STM32.
It carries acknowledged targets, the active profile, live readings and optional
expected values for each graph trace. It also carries the target changes,
profile selection, and Stop requests. The transport adapter tracks delivery
and timeouts. The STM32 application owns profile execution, validation and
brew stop behavior. It supplies the expected values for the active phase.

Enable LVGL charts, dropdowns, and Montserrat fonts at 20, 28 and 44 px
for the intended display layout. Run display updates on the LVGL task.

## ESP32-S3 compile and link check

The SDK checkpoint in `gen3/tests/esp32s3` uses
[ESP-IDF v5.4.4](https://github.com/espressif/esp-idf/releases/tag/v5.4.4)
at `296b6eab9445fd720e71aecab961e2d3fbca9944`. The
[dependency lock](../gen3/tests/esp32s3/dependencies.lock) records LVGL
9.4.0 and its registry content hash. The Gen 3 CI job builds with the
official Espressif container pinned by digest.

With the SDK and ESP32-S3 tools installed, run from the repository root.

~~~sh
. /path/to/esp-idf-v5.4.4/export.sh
idf.py -C gen3/tests/esp32s3 -B "$PWD/build/esp32s3" build
git diff --exit-code -- gen3/tests/esp32s3/dependencies.lock
~~~

The app links the display's NVS-backed creation path and the ESP-IDF UART
driver. LVGL renders an 800 × 480 logical screen in strips into a memory
buffer. The stub flush acknowledges each strip. A synthetic peer
feeds state frames through UART1 internal loopback. This fixture uses no
external UART or panel pin assignments.

The cloud build produced an Xtensa ELF and a 617,808-byte application
image with Espressif's Xtensa GCC 14.2.0. A clean Ninja build fetched
the locked LVGL component and left the lock unchanged. The linked ELF
contains `openbrew_display_create`, `openbrew_nvs_store`, NVS read and
write symbols, and `openbrew_esp32_uart_init` and
`openbrew_esp32_uart_poll`.

Issue #3 still needs evidence for the exact display assembly, RGB panel
timings, touch controller, backlight and connector routing. Device boot,
touch alignment, NVS persistence across a reset and the physical STM32
link need bench verification.
[Guition display evidence](pcb-v4-compatibility.md#guition-esp32-8048s043c_i-display-reference)

## Native preview and test

With CMake and a C/C++ compiler available, use a checkout of
[LVGL v9.4.0](https://github.com/lvgl/lvgl/releases/tag/v9.4.0). From the
repository root, build the memory-framebuffer preview and run the interaction
test.

~~~sh
cmake -S gen3/tests/lvgl -B build/lvgl-preview -DLVGL_SOURCE_DIR=/path/to/lvgl
cmake --build build/lvgl-preview
ctest --test-dir build/lvgl-preview --output-on-failure
~~~

The interaction test writes 800 × 480 idle, brewing and Maintenance images
as PPM files in the build directory. The machine-link test exchanges actual
wire frames with a simulated controller. The v1 test covers the original
read-only frame.

## Host profile simulation

The native suite includes `profile_simulation` for issue #6. Build the
native suite as above, then run
`ctest --test-dir build/lvgl-preview -R profile_simulation --output-on-failure`.
The simulator lives under `gen3/tests/profiles` and is built only by the
native test project.

The fixtures drive the five profile IDs with elapsed time and supplied
pressure, water, weight, and flow readings. The phase table follows the
archived builder for default recipes, including the optional ramp,
holds, and immediate transitions. Completion uses the archived weight
prediction rule with fixture-provided readings. Basket prefill is off in
the archived defaults.
[Default recipes](https://github.com/deandancemachine/openbrew/blob/3b19e86dabae171aa43f3d550e032343c5ee36f8/src/eeprom_data/default_profiles.h)
[Phase assembly](https://github.com/deandancemachine/openbrew/blob/3b19e86dabae171aa43f3d550e032343c5ee36f8/src/gaggiuino.ino#L503)
[Phase advancement and weight completion](https://github.com/deandancemachine/openbrew/blob/3b19e86dabae171aa43f3d550e032343c5ee36f8/lib/Common/profiling_phases.cpp)

The encoded state carries the confirmed temperature setpoint and the
reference for a pressure-controlled phase. Flow and release phases leave
the pressure trace blank. Weight targets remain completion thresholds,
so the expected weight trace has gaps. The simulated controller confirms
settings while idle, rejects a Stop request for an earlier shot, and
acknowledges an active Stop before clearing the brewing state on the next
simulation step. Settings validation in this fixture checks that values are
positive and fit the protocol fields.

The `profile_display_integration` test feeds real LVGL pointer events through
the display and controller links using queued wire frames. It selects
Adaptive, checks the displayed targets after the reply, and checks the
pressure and weight chart references through preinfusion and soak. It
drops the first Stop reply and checks the retried request ID, single
application of Stop, and the displayed status through completion. The
transport and recipe clocks advance independently.

The STM32 application still needs the production measurements, controller
limits, and safe Stop implementation in #2. Physical validation depends
on the verified board link in #5. The simulation exercises no actuator outputs.
