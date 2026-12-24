#pragma once

#include "prune/core/defaults.hpp"

namespace prune {

  class IdleThrottle {
  public:
    void note_activity(double now_seconds) noexcept {
      m_last_activity = now_seconds;
    }

    [[nodiscard]] int wait_ms(double now_seconds, bool busy) const noexcept {
      const double quiet_for = now_seconds - m_last_activity;

      if (busy || quiet_for < k_idle_grace_seconds) {
        return 0;
      }

      return k_idle_frame_interval_ms;
    }

  private:
    double m_last_activity = 0.0;
  };

} // namespace prune
