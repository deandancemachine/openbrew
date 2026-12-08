# PCB v4.0 and the Guition display reference

OpenBrew targets the Peak Coffee STM32U585 controller and an 800 × 480
ESP32-S3 display. Guition's ESP32-8048S043C_I is the current display
reference. The controller and display can progress independently before
the physical link is verified.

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

## Guition ESP32-8048S043C_I display reference

The reference image identifies the ESP32-8048S043C_I. Guition lists that
SKU as a 4.3-inch 800 × 480 IPS capacitive display. Its model list specifies
an ESP32-S3-WROOM-1-N16R8. The exact-SKU product page lists 16-bit RGB,
16 MB flash, 8 MB PSRAM, and an ST7265 display driver. These specifications
describe the reference SKU. The board revision, module and ribbon markings,
and harness on the installed Peak Coffee unit are still unverified.
[Guition model list](https://www.guition.com/model-selection) · [Exact-SKU product page](https://www.guition.com/esp32-display-module/cyd-display-module)

### Development files and discrepancies

Guition links `4.3inch_ESP32-8048S043.zip` from the exact-SKU model row.
The reviewed archive has SHA-256
`ca3ce4b8097f9eda75c6e62db600bd719426abdc567580c72c9e10d45dd62fe7`.
[Guition development archive](https://pan.jczn1688.com/directlink/1/ESP32%20module/4.3inch_ESP32-8048S043.zip)

| Evidence | What it establishes |
| --- | --- |
| `5-Schematic/ESP32-8048S043-1.png` | The filename says 8048, and the drawing title block says ESP32-4827S043 V1.0, dated 2022-09-30. The drawing shows a board family with resistive and capacitive touch sections. Its title block does not establish an assembled `_I` revision. |
| `4-Driver_IC_Data_Sheet/JC8048B043N_I.pdf`, v01, pp. 4 and 10 | The listed LCD module uses ST7262. Its 24-bit RGB timing table gives a 23–27 MHz pixel clock range. The archive does not identify this module as the ribbon fitted to the advertised ST7265 assembly. |
| `1-Demo/Demo_Arduino/3_3-4_TFT-LVGL-Widgets/LvglWidgets/` | The sketch labels the 800 × 480 panel ST7262 and requests 14 MHz. The adjacent `touch.h` selects GT911 with a 480 × 272 source coordinate map. The sketch also makes a backlight GPIO assumption without an assembled `_I` revision identifier. |

The product-page specification PDF is a family document. It lists both
resolution variants, and its parameters table gives 480 × 272 without
matching the table to an installed `_I` revision. The ESP3D reference for
the unsuffixed ESP32-8048S043C likewise describes ST7262 and GT911. These
sources do not resolve Guition's ST7265 listing or the archive's timing
and touch discrepancies.
[Guition family specification, pp. 1–4](https://www.guition.com/icms/upload/fb081940d6fc11f09850077a33e1404f/file/productmanager-productfile/c354e22b200f4e1fb0499ed81f7d51eb/Directory/ESP32-4827S043%20Specifications-EN_1776243660370.pdf) · [ESP3D reference](https://www.esp3d.io/esp3d-x/version_2x/hardware/esp32s3-8048s043c/#features)

The ESP32-S3 checkpoint builds with ESP-IDF v5.4.4 and locked LVGL 9.4.0.
It renders the confirmed 800 × 480 layout into a memory buffer and uses
internal UART loopback. Hardware RGB GPIOs and timing, touch controller and
coordinate setup, and backlight control remain disabled until a
revision-matched schematic and panel configuration are available.
[ESP32-S3 build command](lvgl-display.md#esp32-s3-compile-and-link-check)

The remaining unit evidence is the PCB and module markings, the LCD and
touch ribbon identifiers, and Peak Coffee's supported update and recovery
documentation, including the installed unit's Secure Boot and flash
encryption status. Display boot, color and touch alignment, backlight
operation, and NVS persistence need testing on the confirmed assembly.

## First integration milestone

The controller and display each need OpenBrew firmware. The
[bidirectional machine link](stm32-display-link.md) uses nominal 3.3 V UART
at 115200 baud, 8N1. The STM32 publishes machine state and accepts requests
for target temperature, target weight, profile selection, and Stop brew.
The production controller application is responsible for starting with safe
outputs and enforcing safety independently of the display.

Peak Coffee identifies controller-side J1 as a display serial connector.
ESP3D documents a P1 UART header on its unsuffixed board. Connector keying,
signal directions, supply, logic levels, and harness continuity remain open
on this kit. Issue #5 tracks physical checks on the actual paired boards
and harness.
[Peak Coffee J1 reference](https://www.peakcoffee.cc/manual/#connections) · [ESP3D P1 reference](https://www.esp3d.io/esp3d-x/version_2x/hardware/esp32s3-8048s043c/#features) · [UART bench issue](https://github.com/deandancemachine/openbrew/issues/5)
