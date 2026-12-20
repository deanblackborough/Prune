#pragma once

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/sprite_sheet.hpp"

namespace prune::platformer_factory {

  [[nodiscard]] SpriteSheetLibrary create_default_sprite_sheets();
  [[nodiscard]] EventBindingLibrary create_default_event_bindings();

  [[nodiscard]] GameObject create_player();
  [[nodiscard]] GameObject create_player_start(float x, float y);
  [[nodiscard]] GameObject create_platform(float x, float y, int width,
                                           int height, const char* name);
  [[nodiscard]] GameObject create_hazard(float x, float y);
  [[nodiscard]] GameObject create_hazard(float x, float y, int width,
                                         int height, const char* name);

} // namespace prune::platformer_factory
