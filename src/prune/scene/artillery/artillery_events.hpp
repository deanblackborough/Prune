#pragma once

#include <array>
#include <string_view>

#include "prune/scene/artillery/artillery_ids.hpp"
#include "prune/scene/event_descriptors.hpp"

namespace prune::artillery_events {

  inline constexpr std::string_view owner = "artillery";

  inline constexpr std::string_view round_reset = "artillery.round_reset";

  inline constexpr std::string_view tank_hit = "artillery.tank.hit";

  inline constexpr std::array<EventDescriptor, 2> descriptors{{
      {round_reset, "Artillery:Round reset", owner},
      {tank_hit, "Tank:Hit", artillery_ids::tank_concept, true},
  }};

} // namespace prune::artillery_events
