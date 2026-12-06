# OpenBrew LVGL display

The <code>gen3/display</code> ESP-IDF component provides an 800 × 480
LVGL 9.4.0 view for the ESP32-8048S043C. The ESP-IDF board application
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
  [Default profile definitions](../src/eeprom_data/default_profiles.h)
  [Target weight calculation](../src/gaggiuino.ino)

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
the shot ended. Both preferences last for the current display session.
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

## Native preview and test

With CMake and a C/C++ compiler available, use a checkout of
[LVGL v9.4.0](https://github.com/lvgl/lvgl/releases/tag/v9.4.0). From the
repository root, build the memory-framebuffer preview and run the interaction
test.

~~~sh
cmake -S gen3/tests/lvgl -B .pio/lvgl-preview -DLVGL_SOURCE_DIR=/path/to/lvgl
cmake --build .pio/lvgl-preview
ctest --test-dir .pio/lvgl-preview --output-on-failure
~~~

The interaction test writes 800 × 480 idle, brewing and Maintenance images
as PPM files in the build directory. The machine-link test exchanges actual
wire frames with a simulated controller. The v1 test covers the original
read-only frame.
