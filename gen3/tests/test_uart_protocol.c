#include "uart_protocol.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const OpenBrewUartTelemetry sample = {
  .sequence = 0x1234,
  .uptime_ms = 0x345678,
  .temperature_centi_c = -125,
  .pressure_mbar = 0,
  .status = OPENBREW_UART_TEMP_VALID | OPENBREW_UART_PRESSURE_VALID | OPENBREW_UART_FAULT_ACTIVE,
};

static const uint8_t reference_frame[] = {
  0x09, 0x01, 0x01, 0x0a, 0x34, 0x12, 0x78, 0x56, 0x34, 0x03,
  0x83, 0xff, 0x01, 0x02, 0x13, 0x03, 0xf3, 0x27, 0x00,
};

static size_t feed(OpenBrewUartReceiver *receiver, const uint8_t *bytes,
                   size_t length, OpenBrewUartTelemetry *decoded) {
  size_t frames = 0;
  for (size_t i = 0; i < length; ++i) {
    if (openbrew_uart_receive_byte(receiver, bytes[i], decoded)) {
      ++frames;
    }
  }
  return frames;
}

static void check_fields(OpenBrewUartTelemetry actual, OpenBrewUartTelemetry expected) {
  assert(actual.sequence == expected.sequence);
  assert(actual.uptime_ms == expected.uptime_ms);
  assert(actual.temperature_centi_c == expected.temperature_centi_c);
  assert(actual.pressure_mbar == expected.pressure_mbar);
  assert(actual.status == expected.status);
}

static void test_reference_frame(void) {
  uint8_t wire[OPENBREW_UART_TELEMETRY_FRAME_SIZE];
  assert(openbrew_uart_encode_telemetry(&sample, wire, sizeof(wire)) == sizeof(reference_frame));
  assert(memcmp(wire, reference_frame, sizeof(reference_frame)) == 0);
  assert(openbrew_uart_encode_telemetry(&sample, wire, sizeof(wire) - 1) == 0);
  assert(memcmp(wire, reference_frame, sizeof(reference_frame)) == 0);

  OpenBrewUartReceiver receiver = {0};
  OpenBrewUartTelemetry decoded = {0};
  assert(feed(&receiver, wire, sizeof(wire) - 1, &decoded) == 0);
  assert(openbrew_uart_receive_byte(&receiver, wire[sizeof(wire) - 1], &decoded));
  check_fields(decoded, sample);
}

static void test_round_trip_limits(void) {
  const OpenBrewUartTelemetry vectors[] = {
    {0},
    {UINT16_MAX, UINT32_MAX, INT16_MIN, UINT16_MAX, UINT16_MAX},
    {1, 1, INT16_MAX, 9000, OPENBREW_UART_BREW_ACTIVE},
  };
  OpenBrewUartReceiver receiver = {0};
  OpenBrewUartTelemetry decoded = {0};
  uint8_t wire[OPENBREW_UART_TELEMETRY_FRAME_SIZE];
  for (size_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); ++i) {
    assert(openbrew_uart_encode_telemetry(&vectors[i], wire, sizeof(wire)) == sizeof(wire));
    assert(feed(&receiver, wire, sizeof(wire), &decoded) == 1);
    check_fields(decoded, vectors[i]);
  }
}

static void test_rejects_corruption_and_resumes(void) {
  OpenBrewUartReceiver receiver = {0};
  OpenBrewUartTelemetry decoded = sample;
  uint8_t wire[sizeof(reference_frame)];
  memcpy(wire, reference_frame, sizeof(wire));
  wire[6] ^= 1;
  assert(feed(&receiver, wire, sizeof(wire), &decoded) == 0);
  check_fields(decoded, sample);

  memcpy(wire, reference_frame, sizeof(wire));
  wire[0] = 0xff;
  assert(feed(&receiver, wire, sizeof(wire), &decoded) == 0);
  assert(feed(&receiver, reference_frame, 4, &decoded) == 0);
  assert(!openbrew_uart_receive_byte(&receiver, 0, &decoded));

  assert(!openbrew_uart_receive_byte(&receiver, 0x01, &decoded));
  assert(feed(&receiver, reference_frame, sizeof(reference_frame), &decoded) == 0);
  check_fields(decoded, sample);
  assert(feed(&receiver, reference_frame, sizeof(reference_frame), &decoded) == 1);
  check_fields(decoded, sample);
}

static void test_rejects_unsupported_headers(void) {
  /* Each vector has a valid CRC and exactly one unsupported header field. */
  const uint8_t frames[][OPENBREW_UART_TELEMETRY_FRAME_SIZE] = {
    {0x09, 0x02, 0x01, 0x0a, 0x34, 0x12, 0x78, 0x56, 0x34, 0x03,
     0x83, 0xff, 0x01, 0x02, 0x13, 0x03, 0xd6, 0xc4, 0x00},
    {0x09, 0x01, 0x02, 0x0a, 0x34, 0x12, 0x78, 0x56, 0x34, 0x03,
     0x83, 0xff, 0x01, 0x02, 0x13, 0x03, 0x50, 0xaa, 0x00},
    {0x09, 0x01, 0x01, 0x09, 0x34, 0x12, 0x78, 0x56, 0x34, 0x03,
     0x83, 0xff, 0x01, 0x02, 0x13, 0x03, 0x56, 0xe8, 0x00},
  };
  OpenBrewUartReceiver receiver = {0};
  OpenBrewUartTelemetry decoded = sample;
  for (size_t i = 0; i < sizeof(frames) / sizeof(frames[0]); ++i) {
    assert(feed(&receiver, frames[i], sizeof(frames[i]), &decoded) == 0);
    check_fields(decoded, sample);
  }
  assert(feed(&receiver, reference_frame, sizeof(reference_frame), &decoded) == 1);
}

int main(void) {
  test_reference_frame();
  test_round_trip_limits();
  test_rejects_corruption_and_resumes();
  test_rejects_unsupported_headers();
  puts("OpenBrew UART protocol tests passed");
  return 0;
}
