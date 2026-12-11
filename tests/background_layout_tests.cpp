#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include <SDL2/SDL.h>

#include <catch2/catch_test_macros.hpp>

#include "prune/scene/background_layout.hpp"

namespace prune {

  namespace {

    [[nodiscard]] Camera make_camera(float x, float y, float zoom) {
      Camera camera{};
      camera.x = x;
      camera.y = y;
      camera.zoom = zoom;
      return camera;
    }

    [[nodiscard]] SceneBackground make_background(bool repeat_x, bool repeat_y,
                                                  float scale = 1.0f,
                                                  float offset_x = 0.0f,
                                                  float offset_y = 0.0f) {
      SceneBackground background;
      background.image_key = "tile-pattern";
      background.repeat_x = repeat_x;
      background.repeat_y = repeat_y;
      background.scale = scale;
      background.offset_x = offset_x;
      background.offset_y = offset_y;
      return background;
    }

    [[nodiscard]] bool intersects_viewport(const SDL_Rect& rect, int width,
                                           int height) {
      return rect.x + rect.w > 0 && rect.y + rect.h > 0 && rect.x < width &&
             rect.y < height;
    }

    void check_no_gaps_and_full_coverage(const std::vector<SDL_Rect>& tiles,
                                         int viewport_width,
                                         int viewport_height) {
      REQUIRE_FALSE(tiles.empty());

      int min_x = tiles.front().x;
      int min_y = tiles.front().y;
      int max_right = tiles.front().x + tiles.front().w;
      int max_bottom = tiles.front().y + tiles.front().h;

      for (const SDL_Rect& tile : tiles) {
        CHECK(tile.w > 0);
        CHECK(tile.h > 0);
        CHECK(intersects_viewport(tile, viewport_width, viewport_height));

        min_x = std::min(min_x, tile.x);
        min_y = std::min(min_y, tile.y);
        max_right = std::max(max_right, tile.x + tile.w);
        max_bottom = std::max(max_bottom, tile.y + tile.h);
      }

      CHECK(min_x <= 0);
      CHECK(min_y <= 0);
      CHECK(max_right >= viewport_width);
      CHECK(max_bottom >= viewport_height);

      for (const SDL_Rect& tile : tiles) {
        const bool has_right_neighbour =
            std::any_of(tiles.begin(), tiles.end(), [&](const SDL_Rect& other) {
              return other.y == tile.y && other.x == tile.x + tile.w;
            });
        const bool has_bottom_neighbour =
            std::any_of(tiles.begin(), tiles.end(), [&](const SDL_Rect& other) {
              return other.x == tile.x && other.y == tile.y + tile.h;
            });

        CHECK((has_right_neighbour || tile.x + tile.w >= viewport_width));
        CHECK((has_bottom_neighbour || tile.y + tile.h >= viewport_height));
      }
    }

  } // namespace

  TEST_CASE("a single tile sits with its top-left corner on the offset",
            "[background][layout]") {
    const auto tiles = layout_background_tiles(
        64, 64, make_camera(0.0f, 0.0f, 1.0f), 200, 100,
        make_background(false, false, 1.0f, 10.0f, 20.0f));

    REQUIRE(tiles.size() == 1);
    CHECK(tiles[0].x == 10);
    CHECK(tiles[0].y == 20);
    CHECK(tiles[0].w == 64);
    CHECK(tiles[0].h == 64);
  }

  TEST_CASE("camera position, zoom and scale move and size the tile",
            "[background][layout]") {
    const auto tiles = layout_background_tiles(
        64, 64, make_camera(5.0f, 5.0f, 2.0f), 400, 300,
        make_background(false, false, 2.0f, 10.0f, 20.0f));

    REQUIRE(tiles.size() == 1);
    CHECK(tiles[0].x == 10);
    CHECK(tiles[0].y == 30);
    CHECK(tiles[0].w == 256);
    CHECK(tiles[0].h == 256);
  }

  TEST_CASE("a tile that is entirely off screen is not returned",
            "[background][layout]") {
    const Camera camera = make_camera(0.0f, 0.0f, 1.0f);

    CHECK(layout_background_tiles(64, 64, camera, 200, 100,
                                  make_background(false, false, 1.0f, 500.0f,
                                                  0.0f))
              .empty());
    CHECK(layout_background_tiles(64, 64, camera, 200, 100,
                                  make_background(false, false, 1.0f, -64.0f,
                                                  0.0f))
              .empty());
    CHECK(layout_background_tiles(64, 64, camera, 200, 100,
                                  make_background(false, false, 1.0f, 0.0f,
                                                  100.0f))
              .empty());
  }

  TEST_CASE("repeat on one axis tiles a single row or column",
            "[background][layout]") {
    const Camera camera = make_camera(0.0f, 0.0f, 1.0f);

    const auto row = layout_background_tiles(64, 64, camera, 200, 300,
                                             make_background(true, false));
    REQUIRE(row.size() == 4);
    for (std::size_t i = 0; i < row.size(); ++i) {
      CHECK(row[i].x == static_cast<int>(i) * 64);
      CHECK(row[i].y == 0);
      CHECK(row[i].w == 64);
      CHECK(row[i].h == 64);
    }

    const auto column = layout_background_tiles(64, 64, camera, 300, 200,
                                                make_background(false, true));
    REQUIRE(column.size() == 4);
    for (std::size_t i = 0; i < column.size(); ++i) {
      CHECK(column[i].x == 0);
      CHECK(column[i].y == static_cast<int>(i) * 64);
    }
  }

  TEST_CASE("repeat on both axes fills the viewport row by row",
            "[background][layout]") {
    const auto tiles = layout_background_tiles(
        64, 64, make_camera(0.0f, 0.0f, 1.0f), 200, 100,
        make_background(true, true));

    REQUIRE(tiles.size() == 8);
    CHECK(tiles[0].x == 0);
    CHECK(tiles[0].y == 0);
    CHECK(tiles[3].x == 192);
    CHECK(tiles[4].x == 0);
    CHECK(tiles[4].y == 64);
  }

  TEST_CASE("repeated tiling is anchored so one tile's top-left is on the "
            "offset",
            "[background][layout]") {
    const auto tiles = layout_background_tiles(
        64, 64, make_camera(0.0f, 0.0f, 1.0f), 200, 100,
        make_background(true, false, 1.0f, 10.0f, 0.0f));

    REQUIRE(tiles.size() == 4);
    CHECK(tiles[0].x == -54);
    CHECK(tiles[1].x == 10);
    CHECK(tiles[2].x == 74);
    CHECK(tiles[3].x == 138);
  }

  TEST_CASE("repeating with the camera panned keeps the tiling world-anchored",
            "[background][layout]") {
    const auto tiles = layout_background_tiles(
        64, 64, make_camera(100.0f, 0.0f, 1.0f), 128, 64,
        make_background(true, false));

    REQUIRE(tiles.size() == 3);
    CHECK(tiles[0].x == -36);
    CHECK(tiles[1].x == 28);
    CHECK(tiles[2].x == 92);
  }

  TEST_CASE("fractional zoom leaves no gaps and covers the viewport",
            "[background][layout]") {
    const int viewport_width = 300;
    const int viewport_height = 200;

    const float zooms[] = {1.37f, 0.73f, 2.5f, 3.1415f};
    const float cameras[] = {0.0f, 3.3f, -17.9f, 123.456f};

    for (const float zoom : zooms) {
      for (const float camera_position : cameras) {
        const auto tiles = layout_background_tiles(
            17, 13, make_camera(camera_position, camera_position * 0.5f, zoom),
            viewport_width, viewport_height, make_background(true, true));

        check_no_gaps_and_full_coverage(tiles, viewport_width,
                                        viewport_height);
      }
    }
  }

  TEST_CASE("tiles that only touch the viewport edge are culled",
            "[background][layout]") {
    const auto tiles = layout_background_tiles(
        64, 64, make_camera(0.0f, 0.0f, 1.0f), 128, 64,
        make_background(true, true));

    REQUIRE(tiles.size() == 2);
    CHECK(tiles[1].x == 64);
  }

  TEST_CASE("the tile cap stops tiny tiles from producing thousands of draws",
            "[background][layout]") {
    const Camera camera = make_camera(0.0f, 0.0f, 1.0f);
    const SceneBackground background = make_background(true, true);

    CHECK(layout_background_tiles(8, 8, camera, 1920, 1080, background)
              .empty());

    const auto at_cap = layout_background_tiles(
        8, 8, camera, 8 * 64, 8 * (k_max_background_tiles / 64), background);
    CHECK(at_cap.size() == static_cast<std::size_t>(k_max_background_tiles));

    CHECK(layout_background_tiles(8, 8, camera, 8 * 65,
                                  8 * (k_max_background_tiles / 64),
                                  background)
              .empty());
  }

  TEST_CASE("the tile cap applies per axis even when the other axis has one "
            "tile",
            "[background][layout]") {
    const auto tiles = layout_background_tiles(
        1, 1, make_camera(0.0f, 0.0f, 1.0f), 10000, 100,
        make_background(true, false));

    CHECK(tiles.empty());
  }

  TEST_CASE("degenerate input produces no tiles", "[background][layout]") {
    const Camera camera = make_camera(0.0f, 0.0f, 1.0f);
    const SceneBackground background = make_background(true, true);

    CHECK(layout_background_tiles(0, 64, camera, 200, 100, background)
              .empty());
    CHECK(layout_background_tiles(64, 0, camera, 200, 100, background)
              .empty());
    CHECK(layout_background_tiles(64, 64, camera, 0, 100, background).empty());
    CHECK(layout_background_tiles(64, 64, camera, 200, 0, background).empty());

    CHECK(layout_background_tiles(64, 64, camera, 200, 100,
                                  make_background(true, true, 0.0f))
              .empty());
    CHECK(layout_background_tiles(64, 64, camera, 200, 100,
                                  make_background(true, true, -1.0f))
              .empty());

    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();

    CHECK(layout_background_tiles(64, 64, camera, 200, 100,
                                  make_background(true, true, nan))
              .empty());
    CHECK(layout_background_tiles(64, 64, camera, 200, 100,
                                  make_background(true, true, 1.0f, inf, 0.0f))
              .empty());
    CHECK(layout_background_tiles(64, 64, make_camera(nan, 0.0f, 1.0f), 200,
                                  100, background)
              .empty());
  }

  TEST_CASE("extreme offsets and zoom do not overflow", "[background][layout]") {
    const Camera camera = make_camera(0.0f, 0.0f, 3.0f);

    CHECK(layout_background_tiles(64, 64, camera, 200, 100,
                                  make_background(false, false, 1.0f, 1.0e30f,
                                                  0.0f))
              .empty());
    CHECK(layout_background_tiles(64, 64, camera, 200, 100,
                                  make_background(true, true, 1.0f, 1.0e30f,
                                                  0.0f))
              .empty());

    const auto huge = layout_background_tiles(
        4000, 4000, make_camera(0.0f, 0.0f, 3.0f), 200, 100,
        make_background(false, false, 16.0f));

    REQUIRE(huge.size() == 1);
    CHECK(huge[0].w == 4000 * 16 * 3);
    CHECK(huge[0].h == 4000 * 16 * 3);
  }

} // namespace prune
