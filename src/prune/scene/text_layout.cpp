#include "prune/scene/text_layout.hpp"

#include <algorithm>
#include <cmath>

namespace prune {

  namespace {

    constexpr double k_min_zoom = 0.01;

  } // namespace

  int text_raster_size(int size_px, float zoom) noexcept {
    const double usable_zoom =
        std::isfinite(zoom) ? std::max(static_cast<double>(zoom), k_min_zoom)
                            : 1.0;

    const double raster =
        std::round(static_cast<double>(size_px) * usable_zoom);

    return static_cast<int>(
        std::clamp(raster, 1.0, static_cast<double>(k_max_text_raster_size)));
  }

  std::optional<TextLayout> layout_text_box(int texture_width,
                                            int texture_height,
                                            const SDL_Rect& box) noexcept {
    if (texture_width <= 0 || texture_height <= 0 || box.w <= 0 || box.h <= 0) {
      return std::nullopt;
    }

    const int width = std::min(texture_width, box.w);
    const int height = std::min(texture_height, box.h);

    TextLayout layout;
    layout.source = SDL_Rect{0, 0, width, height};
    layout.destination = SDL_Rect{box.x, box.y, width, height};
    layout.rotation_center = SDL_Point{box.w / 2, box.h / 2};
    return layout;
  }

} // namespace prune
