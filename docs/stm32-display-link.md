# STM32U585 and ESP32 display link

OpenBrew's bidirectional UART protocol targets the PCB v4.0 STM32U585
and the ESP32-S3 display. The [shared C codec](../gen3/common/machine_link.c)
uses fixed fields, COBS framing and CRC-16. The link uses nominal 3.3 V
signaling, 115200 baud, 8 data bits, no parity, one stop bit, and no flow
control. The candidate connectors and wiring evidence are tracked in the
[compatibility notes](pcb-v4-compatibility.md).

## Controller application

Build `gen3/controller/controller_link.c`, `gen3/controller/stm32_uart_link.c`,
`gen3/common/machine_link.c` and `gen3/common/uart_frame.c` with the PCB v4.0
application and STM32CubeU5 HAL. Give `openbrew_stm32_uart_start` a dedicated,
initialized UART handle, a nonzero boot ID that changes on each startup, and
the machine's sample and apply callbacks. Route that handle's interrupt and
HAL receive-complete, transmit-complete and error callbacks to the adapter.
Call `openbrew_stm32_uart_poll` from the controller task with a monotonic
millisecond counter.

- The sample callback fills in the current targets, active profile and
  available measurements. Increment the shot ID on each new brew and retain it
  through the following idle period. Set the expected-value flags only for the
  values the active profile prescribes at the reported elapsed time. Profile
  IDs 0–4 correspond to IUIUIU Classic, Londinium, Adaptive, Filter 2.1, and
  Blooming espresso.
- The apply callback validates and commits target and profile changes against
  the controller's own limits. It exposes successful changes in the next
  sample. The machine owns settings storage and execution of profile phases.
- The Stop callback asks the machine to stop the specified shot. If the stop
  is asynchronous, acknowledge it and set `STOPPING` in samples until the
  machine confirms the shot has ended. The controller owns all output handling
  and continues enforcing safety if the display is disconnected.

The adapter can be built against STM32CubeU5 HAL. The production board
application still needs verified board initialization and implementations of
those callbacks, including the PCB v4.0 control loop and profile engine.

## ESP32-S3 application

Use the [display component](../gen3/display) in the ESP-IDF board application.
Initialize the chosen UART using the board's verified pin configuration and
install the driver with an RX buffer and a zero-length TX buffer. Call
`openbrew_esp32_uart_init`, create the LVGL view with
`openbrew_display_link_action` and `&uart.display`, then attach the view
using `openbrew_display_link_attach`. Call `openbrew_esp32_uart_poll` on the
LVGL task with a monotonic millisecond counter. The display application
supplies the display panel and touch driver.
[ESP-IDF UART reference](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/peripherals/uart.html)

## Frame format

Before encoding, a frame consists of a five-byte header, the payload,
and a two-byte CRC-16/CCITT-FALSE over the header and payload. COBS-encode
that data and append a zero delimiter. The header has one byte each for
version (2), message type and payload length, then a two-byte sequence ID.
All multibyte fields are little-endian. Signed fields use two's complement.
The [v1 reference](uart-protocol.md) records the CRC parameters.

### State (type 1, 37-byte payload)

| Payload offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 4 | Controller boot ID |
| 4 | 4 | Shot ID |
| 8 | 4 | Shot elapsed time in milliseconds |
| 12 | 2 | State flags |
| 14 | 2 | Boiler temperature, signed hundredths of a °C |
| 16 | 2 | Acknowledged target, hundredths of a °C |
| 18 | 2 | Acknowledged target weight, tenths of a gram |
| 20 | 2 | Controller's predicted shot weight, tenths of a gram |
| 22 | 2 | Scale reading, signed tenths of a gram |
| 24 | 2 | Brew pressure, millibars |
| 26 | 2 | Expected temperature, signed hundredths of a °C |
| 28 | 2 | Expected weight, tenths of a gram |
| 30 | 2 | Expected pressure, millibars |
| 32 | 1 | Active profile ID |
| 33 | 1 | Water level percent |
| 34 | 2 | Next request ID |
| 36 | 1 | Last result (0 none, 1 applied or queued Stop, 2 rejected, 3 busy) |

The state flags from bit 0 through bit 10 are brewing, stopping, temperature
valid, pressure valid, controller weight valid, scale valid, water valid,
expected temperature valid, expected weight valid, expected pressure valid,
and fault. The sender clears unused bits. The display marks the link stale
after 500 ms without fresh state.

### Request (type 2, 11-byte payload)

| Payload offset | Bytes | Field |
| --- | ---: | --- |
| 0 | 4 | Boot ID from the last state |
| 4 | 4 | Shot ID from the last state |
| 8 | 1 | Operation |
| 9 | 2 | Value |

Operations are 1 for temperature in hundredths of a °C, 2 for target
weight in tenths of a gram, 3 for profile ID, and 4 for Stop with value 0.
The controller broadcasts state every 100 ms and after requests. The state
acknowledges the request ID immediately preceding the next request ID.
Request and state sequence numbers are independent and wrap at 65,536.
Retries reuse the same request ID. A duplicate request replays state without
applying the operation again. A request from an old boot or shot is ignored.
The display keeps one request in flight, retries after 150 ms, and times out
after 650 ms or when the link becomes stale.

See the [LVGL test instructions](lvgl-display.md#native-preview-and-test)
for the host tests covering the frame exchange and the display.

## Compile checks

The Gen 3 pull request workflow compiles the UART adapter for Cortex-M33 with
the STM32U585 device headers from STM32CubeU5 v1.9.0. From the repository root
run `bash gen3/tests/stm32/compile-adapter.sh /path/to/STM32CubeU5 build/stm32`
with Arm GNU tools on PATH and the HAL and CMSIS device submodules initialized.
The HAL template is used only to compile this translation unit.

The same CI job links and checks a separate device-only STM32U585 ELF
using the pinned vendor startup. Its linker windows are for the reference
check. [STM32U585 reference link check](pcb-v4-compatibility.md#stm32u585-reference-link-check)

Full linked firmware builds are pending the controller application (#2) and
exact display assembly target (#3). Cable continuity and UART operation (#5),
profile execution on the linked boards (#6), and maintenance operations (#8)
require separate physical verification.
