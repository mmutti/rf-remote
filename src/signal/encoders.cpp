#include "encoders.h"

namespace sig {
namespace {

struct HighLow {
  int high;
  int low;
};

struct RcSwitchProtocol {
  int pulse_us;
  HighLow sync;
  HighLow zero;
  HighLow one;
  bool inverted;
};

// rc-switch protocol table (RCSwitch.cpp), protocols 1..12.
constexpr RcSwitchProtocol kRcSwitchProtocols[] = {
    {350, {1, 31}, {1, 3}, {3, 1}, false},     // 1
    {650, {1, 10}, {1, 2}, {2, 1}, false},     // 2
    {100, {30, 71}, {4, 11}, {9, 6}, false},   // 3
    {380, {1, 6}, {1, 3}, {3, 1}, false},      // 4
    {500, {6, 14}, {1, 2}, {2, 1}, false},     // 5
    {450, {23, 1}, {1, 2}, {2, 1}, true},      // 6 (HT6P20B)
    {150, {2, 62}, {1, 6}, {6, 1}, false},     // 7 (HS2303-PT)
    {200, {3, 130}, {7, 16}, {3, 16}, false},  // 8 (Conrad RS-200 RX)
    {200, {130, 7}, {16, 7}, {16, 3}, true},   // 9 (Conrad RS-200 TX)
    {365, {18, 1}, {3, 1}, {1, 3}, true},      // 10 (1ByOne doorbell)
    {270, {36, 1}, {1, 2}, {2, 1}, true},      // 11 (HT12E)
    {320, {36, 1}, {1, 2}, {2, 1}, true},      // 12 (SM5212)
};

// Pulse-width tables from Bruce (src/modules/rf/protocols/Came.h, NiceFlo.h).
struct PulseTable {
  std::vector<int32_t> pilot;
  std::vector<int32_t> zero;
  std::vector<int32_t> one;
};

const PulseTable kCame{{-11520, 320}, {-320, 640}, {-640, 320}};
const PulseTable kNiceFlo{{-25200, 700}, {-700, 1400}, {-1400, 700}};

uint64_t maskToBits(uint64_t key, int bits) {
  return bits >= 64 ? key : key & ((uint64_t{1} << bits) - 1);
}

bool bitAt(uint64_t key, int index) { return (key >> index) & 1u; }

void appendPair(std::vector<int32_t>& out, const HighLow& hl, int pulse, bool inverted) {
  int32_t first = hl.high * pulse;
  int32_t second = hl.low * pulse;
  if (inverted) {
    out.push_back(-first);
    out.push_back(second);
  } else {
    out.push_back(first);
    out.push_back(-second);
  }
}

void appendRcSwitchFrame(std::vector<int32_t>& out, const KeyEntry& entry, const RcSwitchProtocol& p, int pulse) {
  uint64_t key = maskToBits(entry.key, entry.bits);
  for (int i = entry.bits - 1; i >= 0; --i) {
    appendPair(out, bitAt(key, i) ? p.one : p.zero, pulse, p.inverted);
  }
  appendPair(out, p.sync, pulse, p.inverted);
}

void appendTableFrame(std::vector<int32_t>& out, const KeyEntry& entry, const PulseTable& table) {
  uint64_t key = maskToBits(entry.key, entry.bits);
  out.insert(out.end(), table.pilot.begin(), table.pilot.end());
  for (int i = entry.bits - 1; i >= 0; --i) {
    const std::vector<int32_t>& symbol = bitAt(key, i) ? table.one : table.zero;
    out.insert(out.end(), symbol.begin(), symbol.end());
  }
}

void appendBinRaw(std::vector<int32_t>& out, const BinRawEntry& entry, int te) {
  for (int i = 0; i < entry.bits; ++i) {
    bool level = (entry.data[i / 8] >> (7 - i % 8)) & 1u;
    int32_t duration = level ? te : -te;
    bool sameLevel = !out.empty() && ((out.back() > 0) == level);
    if (sameLevel) {
      out.back() += duration;
    } else {
      out.push_back(duration);
    }
  }
}

}  // namespace

std::vector<int32_t> encode(const SubFile& f) {
  std::vector<int32_t> out;
  switch (f.protocol) {
    case Protocol::Raw:
      out.reserve(f.raw.size());
      for (int32_t d : f.raw) {
        if (d > kMaxDurationUs) d = kMaxDurationUs;
        if (d < -kMaxDurationUs) d = -kMaxDurationUs;
        out.push_back(d);
      }
      break;
    case Protocol::BinRaw:
      for (const BinRawEntry& entry : f.binraw) appendBinRaw(out, entry, f.te_us);
      break;
    case Protocol::Princeton:
    case Protocol::RcSwitch: {
      int index = f.protocol == Protocol::Princeton ? 1 : f.rcswitch_protocol;
      if (index < 1 || index > static_cast<int>(sizeof(kRcSwitchProtocols) / sizeof(kRcSwitchProtocols[0]))) {
        return {};
      }
      const RcSwitchProtocol& p = kRcSwitchProtocols[index - 1];
      int pulse = f.te_us > 0 ? f.te_us : p.pulse_us;
      for (const KeyEntry& entry : f.keys) {
        for (int r = 0; r < kKeyRepeats; ++r) appendRcSwitchFrame(out, entry, p, pulse);
      }
      break;
    }
    case Protocol::Came:
    case Protocol::NiceFlo: {
      const PulseTable& table = f.protocol == Protocol::Came ? kCame : kNiceFlo;
      for (const KeyEntry& entry : f.keys) {
        for (int r = 0; r < kKeyRepeats; ++r) appendTableFrame(out, entry, table);
      }
      break;
    }
  }
  return out;
}

uint64_t totalMicros(const std::vector<int32_t>& durations) {
  uint64_t total = 0;
  for (int32_t d : durations) total += static_cast<uint64_t>(d > 0 ? d : -static_cast<int64_t>(d));
  return total;
}

}  // namespace sig
