#pragma once

#include <optional>

#include <SDL2/SDL.h>

namespace prune {

  inline constexpr int k_max_text_raster_size = 512;

  struct TextLayout {
    SDL_Rect source{};
    SDL_Rect destination{};
    SDL_Point rotation_center{};
  };

  [[nodiscard]] int text_raster_size(int size_px, float zoom) noexcept;

  [[nodiscard]] std::optional<TextLayout>
  layout_text_box(int texture_width, int texture_height,
                  const SDL_Rect& box) noexcept;

} // namespace prune
