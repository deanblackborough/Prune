#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "prune/core/defaults.hpp"

namespace prune {

  struct RecentEvent {
    float time = 0.0f;
    std::string id;
  };

  struct RecentEvents {
    float elapsed = 0.0f;
    std::vector<RecentEvent> entries;

    void advance(float dt) noexcept;
    void record(std::string_view id);
    void clear() noexcept;

    [[nodiscard]] bool fired_within(std::string_view id,
                                    float seconds) const noexcept;
  };

  [[nodiscard]] std::string format_event_time(float seconds);

} // namespace prune
