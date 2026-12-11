#include "prune/scene/background_layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace prune {

  namespace {

    constexpr double k_min_zoom = 0.01;
    constexpr double k_screen_limit = 1.0e9;
    constexpr double k_index_limit = 1.0e12;

    struct TileSpan {
      std::int64_t first = 0;
      std::int64_t last = -1;

      [[nodiscard]] std::int64_t count() const noexcept {
        return last - first + 1;
      }
    };

    [[nodiscard]] TileSpan visible_span(double view_start, double view_end,
                                        double offset, double tile_size,
                                        bool repeat) noexcept {
      if (!repeat) {
        return TileSpan{0, 0};
      }

      const double first = std::floor((view_start - offset) / tile_size);
      const double last = std::ceil((view_end - offset) / tile_size) - 1.0;

      if (!(std::abs(first) < k_index_limit) ||
          !(std::abs(last) < k_index_limit)) {
        return TileSpan{};
      }

      return TileSpan{static_cast<std::int64_t>(first),
                      static_cast<std::int64_t>(last)};
    }

    [[nodiscard]] int screen_edge(double world, double camera_position,
                                  double zoom) noexcept {
      const double screen = (world - camera_position) * zoom;

      return static_cast<int>(
          std::lround(std::clamp(screen, -k_screen_limit, k_screen_limit)));
    }

    [[nodiscard]] std::vector<int> tile_edges(const TileSpan& span,
                                              double offset, double tile_size,
                                              double camera_position,
                                              double zoom) {
      std::vector<int> edges;
      edges.reserve(static_cast<std::size_t>(span.count()) + 1);

      for (std::int64_t index = span.first; index <= span.last + 1; ++index) {
        const double world = offset + (static_cast<double>(index) * tile_size);
        edges.push_back(screen_edge(world, camera_position, zoom));
      }

      return edges;
    }

  } // namespace

  std::vector<SDL_Rect>
  layout_background_tiles(int image_width, int image_height,
                          const Camera& camera, int viewport_width,
                          int viewport_height,
                          const SceneBackground& background) {
    std::vector<SDL_Rect> tiles;

    if (image_width <= 0 || image_height <= 0 || viewport_width <= 0 ||
        viewport_height <= 0) {
      return tiles;
    }

    const double scale = background.scale;
    const double offset_x = background.offset_x;
    const double offset_y = background.offset_y;
    const double camera_x = camera.x;
    const double camera_y = camera.y;

    if (!(scale > 0.0) || !std::isfinite(scale) || !std::isfinite(offset_x) ||
        !std::isfinite(offset_y) || !std::isfinite(camera_x) ||
        !std::isfinite(camera_y) || !std::isfinite(camera.zoom)) {
      return tiles;
    }

    const double zoom = std::max(static_cast<double>(camera.zoom), k_min_zoom);
    const double tile_width = static_cast<double>(image_width) * scale;
    const double tile_height = static_cast<double>(image_height) * scale;

    const TileSpan columns = visible_span(
        camera_x, camera_x + (static_cast<double>(viewport_width) / zoom),
        offset_x, tile_width, background.repeat_x);
    const TileSpan rows = visible_span(
        camera_y, camera_y + (static_cast<double>(viewport_height) / zoom),
        offset_y, tile_height, background.repeat_y);

    if (columns.count() <= 0 || rows.count() <= 0) {
      return tiles;
    }

    if (columns.count() > k_max_background_tiles ||
        rows.count() > k_max_background_tiles ||
        columns.count() * rows.count() > k_max_background_tiles) {
      return tiles;
    }

    const std::vector<int> x_edges =
        tile_edges(columns, offset_x, tile_width, camera_x, zoom);
    const std::vector<int> y_edges =
        tile_edges(rows, offset_y, tile_height, camera_y, zoom);

    tiles.reserve(static_cast<std::size_t>(columns.count() * rows.count()));

    for (std::size_t row = 0; row + 1 < y_edges.size(); ++row) {
      const int top = y_edges[row];
      const int bottom = y_edges[row + 1];

      if (bottom <= top || bottom <= 0 || top >= viewport_height) {
        continue;
      }

      for (std::size_t column = 0; column + 1 < x_edges.size(); ++column) {
        const int left = x_edges[column];
        const int right = x_edges[column + 1];

        if (right <= left || right <= 0 || left >= viewport_width) {
          continue;
        }

        tiles.push_back(SDL_Rect{left, top, right - left, bottom - top});
      }
    }

    return tiles;
  }

} // namespace prune
