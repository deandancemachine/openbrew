# OpenBrew UART protocol v1

The [bidirectional machine link](stm32-display-link.md) uses version 2
for the current controller and display integration.

The STM32U585 controller and ESP32-8048S043C display run independent
OpenBrew firmware and share an allocation-free C99 [codec](../gen3/common/uart_protocol.c).
Version 1 sends read-only telemetry from the STM32 to the ESP32. The
controller reports status on its own and runs its machine and safety logic
independently of the link.

## Electrical and UART settings

| Setting | Value |
| --- | --- |
| Signal level | Nominal 3.3 V single-ended logic with a common signal ground |
| UART | 115200 baud, 8 data bits, no parity, 1 stop bit (8N1) |
| Flow control | Disabled in hardware and software |
| Candidate connectors | Controller PCB v4.0 J1 and ESP32-8048S043C P1 |

The 5 V conductor in the display harness is the power supply. Before powered
bench testing, confirm the cable’s keyed positions and that both receivers’
limits match the levels delivered by the actual board revisions.
[Controller and display evidence](pcb-v4-compatibility.md)

## On the wire

The controller sends one telemetry frame every 100 ms. It may begin sending
as soon as telemetry is available, with no handshake or acknowledgment.
Fields use little-endian byte order. The unencoded frame is 17 bytes.

| Offset | Bytes | Field | Value |
| --- | ---: | --- | --- |
| 0 | 1 | Version | 1 |
| 1 | 1 | Message type | 1 for telemetry |
| 2 | 1 | Payload length | 10 bytes |
| 3 | 2 | Sequence | Unsigned, starts at zero and increments modulo 65,536 |
| 5 | 4 | Uptime | Unsigned milliseconds since controller startup, modulo 2³² |
| 9 | 2 | Temperature | Signed two’s-complement hundredths of a degree Celsius |
| 11 | 2 | Pressure | Unsigned millibars |
| 13 | 2 | Status | Unsigned bit flags below |
| 15 | 2 | CRC | CRC-16/CCITT-FALSE across bytes 0–14 |

| Status bit | Meaning when set |
| --- | --- |
| 0 | Temperature sample is valid |
| 1 | Pressure sample is valid |
| 2 | Brewing is active |
| 3 | Steam mode is active |
| 4 | A controller fault is active |

Senders clear the reserved status bits and receivers ignore them. A display
uses a sensor value only when its validity bit is set and the link is fresh.
It marks data stale after 500 ms without a valid frame, using its own
monotonic receive time. Sequence and uptime assist diagnostics. After a
controller restart or a wrap, the next valid frame can refresh the display.

Compute CRC-16/CCITT-FALSE with polynomial <code>0x1021</code>, initial value
<code>0xffff</code>, no input/output reflection, and final XOR
<code>0x0000</code>. The standard check for ASCII <code>123456789</code>
is <code>0x29b1</code>. COBS-encode all 17 bytes, including the CRC, and
append a zero delimiter. The wire frame is 19 bytes, about 1.7% of the link
at 10 frames per second. The receiver rejects malformed COBS, unsupported
headers, invalid lengths and CRC mismatches, then resumes at the next
delimited frame. The display sends no messages in v1.
[COBS paper](https://www.stuartcheshire.org/papers/COBSforSIGCOMM/)
[CRC parameters](https://reveng.sourceforge.io/crc-catalogue/16.htm#crc.cat.crc-16-ibm-3740)

## Why fixed fields

Nanopb is a practical way to use Protobuf on microcontrollers if OpenBrew
gains several evolving message types. Protobuf would still need a framing
layer on UART. The initial telemetry has five fixed-width values including
its sequence number. Explicit fields give both targets a small,
deterministic codec with no code generator or runtime dependency.
[Nanopb documentation](https://jpa.kapsi.fi/nanopb/docs/)
[Protobuf stream framing](https://protobuf.dev/programming-guides/techniques/#streaming)

## Verify on a computer

From the repository root with a C compiler on your PATH, create a scratch
directory and run the host tests. On Windows, use <code>gcc</code> and an
<code>.exe</code> output name.

~~~sh
mkdir -p build
cc -std=c99 -Wall -Wextra -Werror -I gen3/common \
  gen3/common/uart_frame.c gen3/common/uart_protocol.c gen3/tests/test_uart_protocol.c \
  -o build/openbrew-uart-tests
./build/openbrew-uart-tests
~~~

The tests check a byte-for-byte reference frame, field limits, corrupted and
unsupported input, and recovery on the next valid frame.
