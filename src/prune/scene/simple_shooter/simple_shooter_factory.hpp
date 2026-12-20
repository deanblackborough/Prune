#pragma once

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/game_object.hpp"

namespace prune::simple_shooter_factory {

  [[nodiscard]] EventBindingLibrary create_default_event_bindings();

  [[nodiscard]] GameObject create_player();
  [[nodiscard]] GameObject create_wall();
  [[nodiscard]] GameObject create_wall(float x, float y, int width, int height,
                                       const char* name);
  [[nodiscard]] GameObject create_enemy();
  [[nodiscard]] GameObject create_enemy_spawn();
  [[nodiscard]] GameObject
  create_projectile_from_player(const GameObject& player,
                                float projectile_speed,
                                float projectile_lifetime);

} // namespace prune::simple_shooter_factory
