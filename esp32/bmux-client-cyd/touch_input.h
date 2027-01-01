#pragma once

#include "controller_api.h"

class TouchInput {
 public:
  Action sample(uint32_t now, bool contact, Action hit) {
    if (!contact) {
      candidate = NoAction;
      releaseSeen = true;
      return NoAction;
    }

    if (releaseSeen && now - lastContact >= ReleaseMs) fired = false;
    releaseSeen = false;
    lastContact = now;
    if (fired) return NoAction;
    if (hit != candidate) {
      candidate = hit;
      candidateSince = now;
    } else if (hit != NoAction && now - candidateSince >= StableMs) {
      fired = true;
      return hit;
    }
    return NoAction;
  }

 private:
  static constexpr uint32_t StableMs = 10;
  static constexpr uint32_t ReleaseMs = 20;
  Action candidate = NoAction;
  uint32_t candidateSince = 0;
  uint32_t lastContact = 0;
  bool fired = false;
  bool releaseSeen = false;
};
