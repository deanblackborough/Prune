#pragma once

#include <array>
#include <string_view>

#include "prune/scene/artillery/artillery_ids.hpp"
#include "prune/scene/artillery/artillery_state.hpp"
#include "prune/scene/event_descriptors.hpp"

namespace prune::artillery_states {

  inline constexpr std::string_view waiting = "artillery.tank.turn.waiting";
  inline constexpr std::string_view aiming = "artillery.tank.turn.aiming";
  inline constexpr std::string_view shot_in_flight =
      "artillery.tank.turn.shot_in_flight";

  inline constexpr std::array<StateDescriptor, 3> descriptors{{
      {waiting, "Waiting", artillery_ids::tank_concept},
      {aiming, "Aiming", artillery_ids::tank_concept},
      {shot_in_flight, "Shot in flight", artillery_ids::tank_concept},
  }};

  [[nodiscard]] std::string_view tank_state(ArtilleryTurn tank,
                                            ArtilleryTurn current_turn,
                                            bool projectile_active) noexcept;

} // namespace prune::artillery_states
