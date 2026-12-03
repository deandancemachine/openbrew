# PCB v4.0 and ESP32-8048S043C

OpenBrew targets the Peak Coffee STM32U585 controller and the
selected <code>ESP32-8048S043C</code> display for this Gaggia Classic. Both
targets can progress independently before the controller-to-display link is
integrated. The current milestone uses source review, compilation and test
fixtures on a computer.

## PCB v4.0 controller

Peak Coffee lists the v4 controller as STM32U585. The designer's
work-in-progress GaggiaBoard v4 schematic names STM32U585CIU6, and ST provides
the package and alternate-function tables. Treat the schematic as a reference
for the silicon, UART, sensor and actuator circuits. A production schematic
or supplier confirmation tied to the actual board revision is still needed
before declaring a PCB v4.0 pin map.
[Peak Coffee PCB listing](https://www.peakcoffee.cc/product/gaggiuino-pcb/)
[Designer’s v4 schematic](https://github.com/banoz/CoffeeHat/tree/47d08f2ea9fd151b9f994b2859b9594ec646e6f3/Hardware/GaggiaBoard_V4)
[ST STM32U585 datasheet](https://www.st.com/resource/en/datasheet/stm32u585ci.pdf)

Peak Coffee’s installation manual identifies **J1 as the display serial
connector** and labels power, ground, transmit and receive. The designer’s
reference traces J1 to USART2. This establishes the connector’s intended
function and a working hypothesis for the peripheral. Verify the production
connector orientation, signal direction from each end, logic levels and
cable wiring as a unit. The 5 V supply label describes the power conductor.
Confirm the serial signal voltage separately.
[Peak Coffee terminal reference](https://www.peakcoffee.cc/manual/)
[Designer’s signal schematic](https://github.com/banoz/CoffeeHat/blob/47d08f2ea9fd151b9f994b2859b9594ec646e6f3/Hardware/GaggiaBoard_V4/EAGLE/Exports/GaggiaBoard_V4_s1.png)

**Verified on the computer.** Arm GNU 9.2.1 compiled ST’s
<code>startup_stm32u585xx.s</code> and <code>system_stm32u5xx.c</code> with
<code>-mcpu=cortex-m33 -mthumb -DSTM32U585xx -ffreestanding</code>. The
startup object identifies Cortex-M33 and exports the reset handler and vector
table. This is an object-file check. A linked PCB v4.0 image and device boot
remain separate milestones.
[STM32CubeU5 v1.9.0](https://github.com/STMicroelectronics/STM32CubeU5/tree/d88042df24f16799957c24f00c2b234c9e306188)
[Pinned ST device sources](https://github.com/STMicroelectronics/cmsis-device-u5/tree/624374fa1e21ca195d6f2102ac0caaa50d0ea4c8)

The next controller step is a minimal STM32CubeU5 target that links using a
reviewed memory and startup configuration. Record the exact MCU marking,
clock source, boot and debug configuration, and any reserved flash layout.
Keep the heater, pump and valve out of the initial target. Before adding
control code, verify sensor part numbers, output active levels, reset states,
zero-cross timing and hardware interlocks against production board evidence.

## ESP32-8048S043C display

Use the <code>ESP32-8048S043C</code> 800 × 480 profile for OpenBrew. The
manufacturer’s 4.3-inch family drawing carries an <code>ESP32-4827S043</code>
silkscreen. The exact-model ESP3D reference distinguishes the 800 × 480
<code>8048S043C</code> from the 480 × 272 <code>4827S043C</code>. Use the
selected model’s reference for display development. PCB revision, ribbon
part number and cable details remain open for the installed unit.
[Manufacturer’s family drawing](https://forum.lvgl.io/uploads/short-url/6ENmpXDatkoQVhSF2LzZdWkp76o.pdf#page=6)
[ESP3D model comparison](https://esp3d.io/esp3d-x/version_2x/documentation/codewiki/board_support_packages/)

The exact-model ESP3D reference identifies an ESP32-S3 driving an 800 × 480
ST7262 parallel RGB panel and GT911 capacitive touch over I²C. It describes
a 16 MB flash and 8 MB PSRAM configuration. One full RGB565 frame at that
resolution occupies 750 KiB, so an initial ESP-IDF panel test should use a
PSRAM framebuffer. These are reference-board specs. Confirm the production
revision, module memory, panel timing and backlight wiring before selecting
the board configuration.
[ESP3D exact-model reference](https://www.esp3d.io/esp3d-x/version_2x/hardware/esp32s3-8048s043c/)
[Espressif RGB LCD driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/lcd/rgb_lcd.html)

Use Espressif’s GT911 component for the first touch test. Start with polling
because the ESP3D reference describes boards with the GT911 interrupt line
unconnected. The display test should show color bars and plot a touch marker
to check all four corners, axis direction and coordinate scaling. Verify
flash and PSRAM configuration against the module marking and ask Peak Coffee
for the installed unit’s supported update and recovery options and documented
Secure Boot and flash encryption status. The [native LVGL view](lvgl-display.md)
builds and runs on a computer. ESP32-S3 board integration and panel tests are
pending.
[Espressif GT911 component](https://components.espressif.com/components/espressif/esp_lcd_touch_gt911)
[Secure Boot v2](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/secure-boot-v2.html)
[Flash encryption](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/flash-encryption.html)

## First integration milestone

The controller and display each need OpenBrew firmware. The
[bidirectional machine link](stm32-display-link.md) uses nominal 3.3 V UART
at 115200 baud, 8N1. The STM32 publishes machine state and accepts requests
for target temperature, target weight, profile selection, and Stop brew.
The production controller application is responsible for starting with safe
outputs and enforcing safety independently of the display.

The exact-model display reference identifies P1 as a UART connector, making
it the candidate display-side endpoint for J1. The supplied four-conductor
cable appears straight-through by visual inspection. That is consistent with
the reference connector labels if the keyed positions align: Peak Coffee lists
the controller side as ground, TX, RX and 5 V, and the display reference lists
ground, RX, TX and 5 V. Confirm the actual keyed position-to-position
continuity with the cable disconnected at both ends before relying on it.
Confirm the actual board-level UART electrical limits before powered testing.
[Peak Coffee J1 reference](https://www.peakcoffee.cc/manual/#connections)
[ESP3D P1 reference](https://www.esp3d.io/esp3d-x/version_2x/hardware/esp32s3-8048s043c/#features)

The immediate evidence needed from the kit is the v4.0 PCB marking or
supplier schematic revision, the display assembly and ESP32-S3 module
markings, and production documentation for the supplied cable. Use existing
photos or supplier records to establish these details.
