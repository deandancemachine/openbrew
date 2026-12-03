# Peak Coffee PCB v4 and 4.3-inch display

The reported kit is a Peak Coffee PCB v4 and a 4.3-inch
<code>ESP32-8048S043C</code> display for a Gaggia Classic. Peak Coffee
identifies its v4 controller as STM32U585 and ships the controller and display
pre-flashed. Gaggiuino's parts list identifies the Gen 3 4.3-inch display
class as ESP32-S3.
[Peak Coffee PCB listing](https://www.peakcoffee.cc/product/gaggiuino-pcb/)
[Peak Coffee kit listing](https://www.peakcoffee.cc/product/gaggiuino-v4-kit/)
[Gaggiuino hardware documentation](https://gaggiuino.github.io/)

Public references for the <code>ESP32-8048S043C</code> describe an ESP32-S3
with a 4.3-inch 800 × 480 RGB panel, GT911 capacitive touch, 16 MB flash and
8 MB PSRAM. Use these as reference specifications and confirm the exact board,
panel and module revisions before defining a build target for the installed
screen. The model identifies the display hardware family. The Peak Coffee
cable wiring, installed firmware protocol and device security state remain
unknown.
[Guition module family datasheet](https://www.guition.com/icms/upload/fb081940d6fc11f09850077a33e1404f/FTPData/UEditor/file/2026121/1768961092165/ESP32-4827S043%20Specifications-EN.pdf)
[ESP3D board reference for ESP32-8048S043C](https://esp3d.io/esp3d-tft/version_1x/hardware/esp32-s3/sunton-43-8048/)

The legacy firmware targets the F411 BlackPill. Its controller starts an
EasyNextion display driver and waits for the Nextion startup message before
initializing the separate ESP serial link. The legacy web server shares the
controller's <code>McuComms</code> framing and serializer. That code gives us
a documented protocol to test with a host-side peer. Stock Gen 3 HMI wire
protocol and boot compatibility are both unverified.
[PlatformIO targets](../platformio.ini)
[Controller setup](../src/gaggiuino.ino)
[Nextion driver](../src/lcd/nextion.cpp)
[Shared communications](../lib/Common/mcu_comms.h)
[Legacy ESP serial peer](../webserver/src/stm_comms/stm_comms.cpp)

## Investigation order

1. **Establish the PCB and model evidence.** Ask Peak Coffee for the
   exact v4 revision schematic or connector/signal table and the display
   assembly revision. Record the Gaggia Classic model number,
   mains region and kit options from existing purchase records or photos.
   For each future signal mapping record the source and revision, voltage
   domain, direction, active level and reset state. Leave any unverified
   field open. The legacy [F4 pin definitions](../src/pindef.h) document
   the F411 reference.
2. **Prove the toolchain on a reference target.** Evaluate the ST STM32CubeU5
   toolchain support for the exact STM32U585 part and compile a minimal
   reference target. Inventory the legacy clock, timer and interrupt use,
   watchdog, GPIO and serial initialization, and flash-backed settings.
   Before creating a v4 board definition, verify the clock source, memory
   layout, persistence bounds, buses and actuators against revision-specific
   evidence. Include heater, pump, valve, zero-cross and sensor failure
   behavior in the controller acceptance tests.
   [STM32U585 family reference](https://www.st.com/en/microcontrollers-microprocessors/stm32u585ci.html)
   [STM32CubeU5](https://www.st.com/en/embedded-software/stm32cubeu5.html)
3. **Confirm the display revision and supported update paths.** Record the module
   and panel revisions, display and touch controllers, panel timing, flash
   and PSRAM configuration, backlight interface, and the controller-link
   connector and electrical specification. Confirm the protocol separately
   from the connector. Ask the supplier for the stock screen's supported
   update and recovery options and the status of Secure Boot and flash
   encryption on that revision. These settings are device-specific.
   [Espressif Secure Boot v2](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/secure-boot-v2.html)
   [Espressif flash encryption](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/flash-encryption.html)
4. **Test the controller and HMI independently.** Start with host fixtures for
   telemetry, profile encoding, heartbeat timeouts, malformed input and
   reconnects. The controller must reach a defined safe state even when
   the HMI is absent at boot. If the stock HMI has limited documentation or
   no supported path for custom firmware, evaluate an independent OpenBrew
   HMI against a documented ESP32-8048S043C development unit. Any later hardware
   validation starts on an isolated low-voltage bench with the machine's
   heater, pump and valve disconnected.

The foundation milestone covers source inspection, host tests, and compile
checks. Board mappings and a Gen 3 build target depend on the evidence above.
