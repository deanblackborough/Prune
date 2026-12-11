#pragma once

#include <vector>

#include <SDL2/SDL.h>

#include "prune/scene/scene_background.hpp"
#include "prune/scene/scene_camera.hpp"

namespace prune {

  inline constexpr int k_max_background_tiles = 2048;

  [[nodiscard]] std::vector<SDL_Rect>
  layout_background_tiles(int image_width, int image_height,
                          const Camera& camera, int viewport_width,
                          int viewport_height,
                          const SceneBackground& background);

} // namespace prune
