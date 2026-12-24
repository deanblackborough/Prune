#pragma once

#include <format>
#include <string>
#include <string_view>

#include "prune/scene/scene_event.hpp"

namespace prune {

  struct StateDescriptor {
    std::string_view id;
    std::string_view label;
    std::string_view owner;
  };

  struct EventDescriptor {
    std::string_view id;
    std::string_view label;
    std::string_view owner;
    bool has_subject = false;
  };

  [[nodiscard]] inline std::string
  state_hook_title(std::string_view owner, std::string_view state_label,
                   SceneEventKind kind) {
    return std::format("{} {}:{}", owner, state_label,
                       kind == SceneEventKind::StateStop ? "Stop" : "Start");
  }

} // namespace prune
