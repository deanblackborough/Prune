#pragma once

#include <array>
#include <string_view>

#include "prune/scene/event_descriptors.hpp"
#include "prune/scene/simple_shooter/simple_shooter_ids.hpp"

namespace prune::simple_shooter_events {

  inline constexpr std::string_view player_fired =
      "simple_shooter.player.fired";
  inline constexpr std::string_view enemy_destroyed =
      "simple_shooter.enemy.destroyed";

  inline constexpr std::array<EventDescriptor, 2> descriptors{{
      {player_fired, "Player:Fired", simple_shooter_ids::player_concept, true},
      {enemy_destroyed, "Enemy:Destroyed", simple_shooter_ids::enemy_concept},
  }};

} // namespace prune::simple_shooter_events
