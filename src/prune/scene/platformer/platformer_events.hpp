#pragma once

#include <array>
#include <string_view>

#include "prune/scene/event_descriptors.hpp"
#include "prune/scene/platformer/platformer_ids.hpp"

namespace prune::platformer_events {

  inline constexpr std::string_view player_hit = "platformer.player.hit";

  inline constexpr std::array<EventDescriptor, 1> descriptors{{
      {player_hit, "Player:Hit", platformer_ids::player_concept, true},
  }};

} // namespace prune::platformer_events
