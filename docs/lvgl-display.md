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

## Integration boundary

Connect <code>openbrew_display_update</code> to the application’s
controller state on the LVGL task. Enable LVGL charts, dropdowns, and
Montserrat fonts at 20, 28 and 44 px for the intended display layout.
The transport adapter owns request tracking, timeouts and delivery.
The controller owns profile execution, parameter validation, and brew
stop behavior.

The current [UART v1](uart-protocol.md) carries read-only temperature,
pressure and status. The view also needs the active profile, acknowledged
targets, shot elapsed time, predicted weight, expected profile values,
and optional water and scale readings. A profile can omit an expected
value for a measurement it does not prescribe. Profile selection, target adjustments and Stop need a
controller request and acknowledgment path. The native preview exercises
these interactions with simulated controller snapshots.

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

The test writes 800 × 480 idle and brewing images as PPM files in the build
directory.
