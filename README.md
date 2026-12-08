# OpenBrew

OpenBrew is an independent Gaggiuino fork for the Gaggia Classic. The
development target is the **Peak Coffee PCB v4.0 with STM32U585** and
an **800 × 480 ESP32-S3** display. Guition's **ESP32-8048S043C_I** is
the current display reference.

The first milestone is an independent controller build and a display test
screen. The STM32U585 startup and system sources compile for Cortex-M33.
The next controller milestone is a board-specific build once the production
hardware details are confirmed. The ESP32-S3 test app builds with a
memory display while the installed panel revision and pin map are verified.

## Development

- [Native LVGL preview and tests](docs/lvgl-display.md#native-preview-and-test)
- [STM32 UART adapter compile check](docs/stm32-display-link.md#compile-checks)
- [Hardware evidence and bring-up milestones](docs/pcb-v4-compatibility.md)

The earlier firmware is archived on the [legacy baseline branch](https://github.com/deandancemachine/openbrew/tree/openbrew/legacy-baseline).

## Attribution and license

The inherited firmware is by [Zer0-bit and Gaggiuino contributors](https://github.com/Zer0-bit/gaggiuino).
See the [original README](https://github.com/Zer0-bit/gaggiuino/blob/bddc57a63552b921a9f54024e41bc04965fa8dd8/README.md)
and Git history. OpenBrew adds project documentation and build tooling.
The upstream [LICENSE](LICENSE) is Creative Commons Attribution-NonCommercial
4.0 International (CC BY-NC 4.0). It requires attribution and identification
of changes when sharing and permits use under its NonCommercial terms.
Third-party dependencies may have separate terms.
