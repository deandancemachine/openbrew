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
cmake -S gen3/tests/lvgl -B build/lvgl-preview -DLVGL_SOURCE_DIR=/path/to/lvgl
cmake --build build/lvgl-preview
ctest --test-dir build/lvgl-preview --output-on-failure
~~~

The interaction test writes 800 × 480 idle, brewing and Maintenance images
as PPM files in the build directory. The machine-link test exchanges actual
wire frames with a simulated controller. The v1 test covers the original
read-only frame.
