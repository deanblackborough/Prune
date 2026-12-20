#pragma once

#include <array>
#include <string_view>

#include "prune/scene/event_descriptors.hpp"

namespace prune::artillery_events {

  inline constexpr std::string_view owner = "artillery";

  inline constexpr std::string_view round_reset = "artillery.round_reset";

  inline constexpr std::array<EventDescriptor, 1> descriptors{{
      {round_reset, "Artillery:Round reset", owner},
  }};

} // namespace prune::artillery_events
