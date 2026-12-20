#pragma once

#include <array>
#include <string_view>

#include "prune/scene/event_descriptors.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/simple_shooter/simple_shooter_ids.hpp"

namespace prune::simple_shooter_states {

  inline constexpr std::string_view standing =
      "simple_shooter.player.movement.standing";
  inline constexpr std::string_view walking =
      "simple_shooter.player.movement.walking";

  inline constexpr std::array<StateDescriptor, 2> descriptors{{
      {standing, "Standing", simple_shooter_ids::player_concept},
      {walking, "Walking", simple_shooter_ids::player_concept},
  }};

  [[nodiscard]] std::string_view
  player_state(const Velocity& velocity) noexcept;

} // namespace prune::simple_shooter_states
