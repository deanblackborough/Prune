#pragma once

#include <array>
#include <string_view>

#include "prune/scene/event_descriptors.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/platformer/platformer_ids.hpp"

namespace prune::platformer_states {

  inline constexpr std::string_view idle = "platformer.player.movement.idle";
  inline constexpr std::string_view running =
      "platformer.player.movement.running";
  inline constexpr std::string_view jumping =
      "platformer.player.movement.jumping";
  inline constexpr std::string_view falling =
      "platformer.player.movement.falling";

  inline constexpr std::array<StateDescriptor, 4> descriptors{{
      {idle, "Idle", platformer_ids::player_concept},
      {running, "Running", platformer_ids::player_concept},
      {jumping, "Jumping", platformer_ids::player_concept},
      {falling, "Falling", platformer_ids::player_concept},
  }};

  [[nodiscard]] std::string_view
  player_state(bool grounded, const Velocity& velocity) noexcept;

} // namespace prune::platformer_states
