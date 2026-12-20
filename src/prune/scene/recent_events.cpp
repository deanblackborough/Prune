#include "prune/scene/recent_events.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace prune {

  void RecentEvents::advance(float dt) noexcept {
    elapsed += std::max(dt, 0.0f);
  }

  void RecentEvents::record(std::string_view id, SceneEventKind kind,
                            std::string_view subject) {
    if (entries.size() >= k_recent_event_limit) {
      entries.erase(entries.begin());
    }

    entries.push_back(
        RecentEvent{elapsed, std::string(id), kind, std::string(subject)});
  }

  void RecentEvents::clear() noexcept {
    elapsed = 0.0f;
    entries.clear();
  }

  bool RecentEvents::fired_within(std::string_view id,
                                  float seconds) const noexcept {
    return std::ranges::any_of(entries, [&](const RecentEvent& entry) {
      return entry.id == id && elapsed - entry.time <= seconds;
    });
  }

  std::string format_event_time(float seconds) {
    const long tenths = std::lround(std::max(seconds, 0.0f) * 10.0f);
    const long minutes = tenths / 600;
    const long remainder = tenths % 600;

    return std::format("{}:{:02}.{}", minutes, remainder / 10, remainder % 10);
  }

} // namespace prune
