#pragma once

#include "prune/scene/game_object.hpp"
#include "prune/scene/platformer/platformer_state.hpp"
#include "prune/scene/sprite_sheet.hpp"

namespace prune::platformer_factory {

  [[nodiscard]] SpriteSheetLibrary create_default_sprite_sheets();
  [[nodiscard]] PlatformerAnimations create_default_animations();

  [[nodiscard]] GameObject create_player();
  [[nodiscard]] GameObject create_player_start(float x, float y);
  [[nodiscard]] GameObject create_platform(float x, float y, int width,
                                           int height, const char* name);
  [[nodiscard]] GameObject create_hazard(float x, float y);
  [[nodiscard]] GameObject create_hazard(float x, float y, int width,
                                         int height, const char* name);

} // namespace prune::platformer_factory
