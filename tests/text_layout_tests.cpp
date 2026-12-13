#include <limits>
#include <optional>

#include <SDL2/SDL.h>

#include <catch2/catch_test_macros.hpp>

#include "prune/scene/text_layout.hpp"

namespace prune {

  namespace {

    [[nodiscard]] SDL_Rect make_box(int x, int y, int w, int h) {
      return SDL_Rect{x, y, w, h};
    }

    void check_rect(const SDL_Rect& actual, int x, int y, int w, int h) {
      CHECK(actual.x == x);
      CHECK(actual.y == y);
      CHECK(actual.w == w);
      CHECK(actual.h == h);
    }

  } // namespace

  TEST_CASE("the raster size is the font size scaled by the zoom and rounded",
            "[text][layout]") {
    CHECK(text_raster_size(16, 1.0f) == 16);
    CHECK(text_raster_size(16, 1.5f) == 24);
    CHECK(text_raster_size(16, 3.0f) == 48);
    CHECK(text_raster_size(10, 1.25f) == 13);
    CHECK(text_raster_size(7, 0.5f) == 4);
    CHECK(text_raster_size(13, 0.4f) == 5);
  }

  TEST_CASE("the raster size never drops below one pixel", "[text][layout]") {
    CHECK(text_raster_size(4, 0.01f) == 1);
    CHECK(text_raster_size(1, 0.2f) == 1);
    CHECK(text_raster_size(0, 2.0f) == 1);
    CHECK(text_raster_size(-8, 2.0f) == 1);
  }

  TEST_CASE("the raster size is capped so extreme zoom stays affordable",
            "[text][layout]") {
    CHECK(text_raster_size(128, 4.0f) == k_max_text_raster_size);
    CHECK(text_raster_size(128, 20.0f) == k_max_text_raster_size);
    CHECK(text_raster_size(128, 100000.0f) == k_max_text_raster_size);
    CHECK(text_raster_size(2000000000, 2000000000.0f) ==
          k_max_text_raster_size);
  }

  TEST_CASE("the raster size treats a zoom below the camera floor as the floor",
            "[text][layout]") {
    CHECK(text_raster_size(100, 0.0f) == 1);
    CHECK(text_raster_size(100, -3.0f) == 1);
    CHECK(text_raster_size(100, 0.01f) == 1);
    CHECK(text_raster_size(200, 0.0f) == 2);
  }

  TEST_CASE("a zoom that is not a finite number falls back to one to one",
            "[text][layout]") {
    CHECK(text_raster_size(16, std::numeric_limits<float>::quiet_NaN()) == 16);
    CHECK(text_raster_size(16, std::numeric_limits<float>::infinity()) == 16);
    CHECK(text_raster_size(16, -std::numeric_limits<float>::infinity()) == 16);
  }

  TEST_CASE("text smaller than its box is drawn whole at the box's top left",
            "[text][layout]") {
    const std::optional<TextLayout> layout =
        layout_text_box(30, 10, make_box(40, 25, 100, 40));

    REQUIRE(layout.has_value());
    check_rect(layout->source, 0, 0, 30, 10);
    check_rect(layout->destination, 40, 25, 30, 10);
  }

  TEST_CASE("text wider than its box is cropped at the right edge",
            "[text][layout]") {
    const std::optional<TextLayout> layout =
        layout_text_box(300, 10, make_box(40, 25, 100, 40));

    REQUIRE(layout.has_value());
    check_rect(layout->source, 0, 0, 100, 10);
    check_rect(layout->destination, 40, 25, 100, 10);
  }

  TEST_CASE("text taller than its box is cropped at the bottom edge",
            "[text][layout]") {
    const std::optional<TextLayout> layout =
        layout_text_box(30, 90, make_box(40, 25, 100, 40));

    REQUIRE(layout.has_value());
    check_rect(layout->source, 0, 0, 30, 40);
    check_rect(layout->destination, 40, 25, 30, 40);
  }

  TEST_CASE("text larger than its box in both directions is cropped on both "
            "edges",
            "[text][layout]") {
    const std::optional<TextLayout> layout =
        layout_text_box(300, 90, make_box(-20, -5, 100, 40));

    REQUIRE(layout.has_value());
    check_rect(layout->source, 0, 0, 100, 40);
    check_rect(layout->destination, -20, -5, 100, 40);
  }

  TEST_CASE("text exactly the size of its box is not cropped",
            "[text][layout]") {
    const std::optional<TextLayout> layout =
        layout_text_box(100, 40, make_box(0, 0, 100, 40));

    REQUIRE(layout.has_value());
    check_rect(layout->source, 0, 0, 100, 40);
    check_rect(layout->destination, 0, 0, 100, 40);
  }

  TEST_CASE("a box or texture with no area lays out nothing",
            "[text][layout]") {
    CHECK_FALSE(layout_text_box(30, 10, make_box(0, 0, 0, 40)).has_value());
    CHECK_FALSE(layout_text_box(30, 10, make_box(0, 0, 100, 0)).has_value());
    CHECK_FALSE(layout_text_box(30, 10, make_box(0, 0, -5, 40)).has_value());
    CHECK_FALSE(layout_text_box(30, 10, make_box(0, 0, 100, -5)).has_value());
    CHECK_FALSE(layout_text_box(0, 10, make_box(0, 0, 100, 40)).has_value());
    CHECK_FALSE(layout_text_box(30, 0, make_box(0, 0, 100, 40)).has_value());
    CHECK_FALSE(layout_text_box(-1, 10, make_box(0, 0, 100, 40)).has_value());
  }

  TEST_CASE("the rotation centre is the box centre relative to the "
            "destination",
            "[text][layout]") {
    const std::optional<TextLayout> small_text =
        layout_text_box(30, 10, make_box(40, 25, 100, 40));

    REQUIRE(small_text.has_value());
    CHECK(small_text->rotation_center.x == 50);
    CHECK(small_text->rotation_center.y == 20);

    const std::optional<TextLayout> cropped_text =
        layout_text_box(300, 90, make_box(40, 25, 20, 8));

    REQUIRE(cropped_text.has_value());
    CHECK(cropped_text->rotation_center.x == 10);
    CHECK(cropped_text->rotation_center.y == 4);
  }

  TEST_CASE("an odd sized box rounds its centre down, as SDL's own default "
            "does",
            "[text][layout]") {
    const std::optional<TextLayout> layout =
        layout_text_box(30, 10, make_box(0, 0, 21, 9));

    REQUIRE(layout.has_value());
    CHECK(layout->rotation_center.x == 10);
    CHECK(layout->rotation_center.y == 4);
  }

} // namespace prune
