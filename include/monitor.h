#pragma once
#include <math.h>
#include <stdint.h>

namespace env {
constexpr uint32_t interval = 2000;
constexpr uint32_t staleAfter = 6000;
constexpr unsigned capacity = 120;

struct Sample {
  uint32_t ms;
  float temp, hum;

  bool valid() const {
    return isfinite(temp) && isfinite(hum) && temp >= -40 && temp <= 80 &&
           hum >= 0 && hum <= 100;
  }
};

struct Limits {
  float temp, hum;
  bool valid() const {
    return temp >= -40 && temp <= 80 && hum >= 0 && hum <= 100;
  }
};

struct History {
  Sample items[capacity];
  unsigned head = 0, size = 0;

  void push(Sample point) {
    items[head] = point;
    head = (head + 1) % capacity;
    if (size < capacity) ++size;
  }

  const Sample& at(unsigned index) const {
    return items[(head + capacity - size + index) % capacity];
  }
};

struct Button {
  bool raw = false, stable = false;
  uint32_t changed = 0;

  bool update(bool down, uint32_t now) {
    if (raw != down) {
      raw = down;
      changed = now;
    }
    if (stable == raw || uint32_t(now - changed) < 50) return false;
    stable = raw;
    return stable;
  }
};

inline int target(int raw, bool temp) {
  return (temp ? 20 : 30) + raw * (temp ? 15 : 50) / 4095;
}

inline unsigned bars(float value, bool temp, bool relative, int threshold) {
  if (!isfinite(value)) return 0;
  if (relative) {
    const float delta = value - threshold;
    return delta < -5 ? 1 : delta < -2 ? 2 : delta <= 2 ? 3 : delta <= 5 ? 4 : 5;
  }
  return temp ? (value < 24 ? 1 : value < 28 ? 2 : value < 32 ? 3 : value < 36 ? 4 : 5)
              : (value < 40 ? 1 : value < 50 ? 2 : value < 60 ? 3 : value < 70 ? 4 : 5);
}

enum State { Off, Waiting, Fault, Stale, Normal, Hot, Humid, Both };

inline State classify(bool on, bool sampled, Sample s, Limits limits, uint32_t now) {
  if (!on) return Off;
  if (!sampled) return Waiting;
  if (!s.valid()) return Fault;
  if (uint32_t(now - s.ms) >= staleAfter) return Stale;
  const bool hot = s.temp >= limits.temp, humid = s.hum >= limits.hum;
  return hot ? (humid ? Both : Hot) : (humid ? Humid : Normal);
}

inline const char* label(State s) {
  static const char* names[] = {"Off","Waiting","Sensor error","Stale","Normal",
                                "High temperature","High humidity","Both high"};
  return names[s];
}
} // namespace env
