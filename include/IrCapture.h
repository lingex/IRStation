#pragma once

#include <IRrecv.h>
#include <ir_Kelvinator.h>
#include <cstring>

namespace ircapture {

// One header, 32 data bits, 010, a separator, 32 data bits and a final mark.
// rawbuf[0] is a placeholder. Between halves it is replaced by the actual gap.
constexpr uint16_t halfLength = 140;
enum class Result { Normal, Recovered, Partial };

inline bool matchingHalves(const uint8_t *state) {
  return (state[3] & 0xF0) == 0x50 && (state[11] & 0xF0) == 0x70 &&
         std::memcmp(state, state + 8, 3) == 0 &&
         IRKelvinatorAC::validChecksum(state);
}

// Only retry a long capture whose first half already passed strict GREE decoding.
// Decode by mark + space duration to tolerate edge shifts within a bit without
// relaxing the library's timing checks for unrelated protocols.
inline Result checkFrame(IRrecv &receiver, decode_results &frame) {
  if (frame.overflow) return Result::Normal;
  if (frame.decode_type == KELVINATOR)
    return frame.bits == kKelvinatorBits && matchingHalves(frame.state)
               ? Result::Normal : Result::Partial;
  if (frame.decode_type != GREE || frame.rawlen <= halfLength) return Result::Normal;
  if (frame.bits != kGreeBits || frame.rawlen != 2 * halfLength) return Result::Partial;

  const auto *raw = frame.rawbuf + halfLength;
  if (!receiver.match(raw[0], 40000, 35) || !receiver.match(raw[1], 9000) ||
      !receiver.match(raw[2], 4500)) return Result::Partial;
  uint16_t pos = 3;
  auto readBits = [&](uint8_t &value, uint8_t count) {
    value = 0;
    for (uint8_t bit = 0; bit < count; ++bit) {
      const uint32_t mark = raw[pos++];
      const uint32_t space = raw[pos++];
      if (!receiver.match(mark, 680, 35)) return false;
      if (receiver.match(mark + space, 2210, 18) && receiver.match(space, 1530, 35))
        value |= 1U << bit;
      else if (!receiver.match(mark + space, 1190, 18) || !receiver.match(space, 510, 40))
        return false;
    }
    return true;
  };
  uint8_t state[kKelvinatorStateLength];
  std::memcpy(state, frame.state, 8);
  for (uint8_t i = 8; i < 16; ++i) {
    if (i == 12) {
      uint8_t separator;
      if (!readBits(separator, 3) || separator != 0b010 ||
          !receiver.match(raw[pos++], 680, 35) || !receiver.match(raw[pos++], 20000))
        return Result::Partial;
    }
    if (!readBits(state[i], 8)) return Result::Partial;
  }
  if (!receiver.match(raw[pos], 680, 35) || !matchingHalves(state)) return Result::Partial;
  std::memcpy(frame.state, state, sizeof(state));
  frame.decode_type = KELVINATOR;
  frame.bits = kKelvinatorBits;
  return Result::Recovered;
}

// Keep raw ticks separate from the event queue and the last learned state.
template <size_t Capacity>
struct Pulses {
  uint32_t sequence = 0;
  uint16_t count = 0;
  uint16_t ticks[Capacity - 1];

  void capture(uint32_t id, const decode_results &frame) {
    sequence = id;
    count = 0;
    for (size_t i = 1; i < frame.rawlen && i < Capacity; ++i)
      ticks[count++] = frame.rawbuf[i];
  }

  uint32_t microseconds(size_t i) const {
    return static_cast<uint32_t>(ticks[i]) * kRawTick;
  }
};

}  // namespace ircapture
