#pragma once

#include <span>
#include <vector>

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/scene/scene_event.hpp"

namespace prune {

  [[nodiscard]] std::vector<Reaction>
  reactions_for_events(std::span<const SceneEvent> events,
                       const EventBindingLibrary& bindings);

} // namespace prune
