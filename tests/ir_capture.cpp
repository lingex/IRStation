// Host test with IRremoteESP8266 in UNIT_TEST mode, GREE and KELVINATOR enabled.
#include "IrCapture.h"
#include <cassert>

using ircapture::Result;

int main() {
  IRrecv receiver(3, 1024, 50);
  // YAP0F20, heat at 25 C, display off. Synthesize nominal mark/space timings.
  const uint8_t state[] = {0x3C, 0x09, 0x00, 0x50, 0x00, 0x40, 0x00, 0x38,
                           0x3C, 0x09, 0x00, 0x70, 0x00, 0x00, 0xB0, 0xA0};
  uint16_t raw[281] = {1};
  size_t n = 1;
  auto emit = [&](unsigned us) { raw[n++] = us / kRawTick; };
  auto bits = [&](uint8_t data, int count) {
    for (int i = 0; i < count; ++i) {
      emit(680);
      emit(data & (1 << i) ? 1530 : 510);
    }
  };
  for (int i = 0; i < 16; ++i) {
    if (i % 8 == 0) { emit(9010); emit(4505); }
    bits(state[i], 8);
    if (i % 8 == 3) { bits(2, 3); emit(680); emit(19975); }
    if (i % 8 == 7) { emit(680); emit(39950); }
  }
  assert(n == 281);
  decode_results frame{};
  auto decode = [&](uint16_t len, decode_type_t expected, Result result) {
    frame.rawbuf = raw;
    frame.rawlen = len;
    assert(receiver.decode(&frame) && frame.decode_type == expected);
    assert(ircapture::checkFrame(receiver, frame) == result);
  };
  decode(280, KELVINATOR, Result::Normal);
  decode(140, GREE, Result::Normal);
  decode(260, GREE, Result::Partial);
  raw[140] = 27000 / kRawTick;  // Outside the library's inter-frame gap tolerance.
  decode(280, GREE, Result::Recovered);
  assert(frame.decode_type == KELVINATOR && frame.bits == 128);
  assert(!std::memcmp(frame.state, state, sizeof(state)));

  ircapture::Pulses<1024> capture;
  capture.capture(5, frame);
  assert(capture.count == 279 && capture.microseconds(0) == 9010);
  assert(capture.microseconds(139) == 27000 && capture.microseconds(278) == 680);
  raw[140] = 39950 / kRawTick;
  assert(capture.microseconds(139) == 27000);
  raw[143] = 500 / kRawTick;
  raw[144] = 690 / kRawTick;  // Shifted edge, same bit period.
  decode(280, GREE, Result::Recovered);
  assert(!std::memcmp(frame.state, state, sizeof(state)));
  raw[143] = 680 / kRawTick;
  raw[144] = 510 / kRawTick;
  raw[278] = 510 / kRawTick;  // Invalid checksum.
  decode(280, GREE, Result::Partial);
  assert(frame.decode_type == GREE && frame.bits == 64);
  raw[278] = 1530 / kRawTick;
  raw[186] = 1530 / kRawTick;  // Second light bit differs, checksum still matches.
  decode(280, KELVINATOR, Result::Partial);
  raw[140] = 27000 / kRawTick;
  decode(280, GREE, Result::Partial);
}
