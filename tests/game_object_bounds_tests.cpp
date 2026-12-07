#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "prune/scene/game_object.hpp"

namespace {

  constexpr double k_tolerance = 1e-3;

  prune::GameObject make_object(float x, float y, int width, int height,
                                float rotation_degrees) {
    prune::GameObject object{};
    object.transform.x = x;
    object.transform.y = y;
    object.transform.rotation_degrees = rotation_degrees;
    object.size.width = width;
    object.size.height = height;
    return object;
  }

  void check_bounds(const prune::RectF& bounds, double x, double y,
                    double width, double height) {
    using Catch::Matchers::WithinAbs;
    CHECK_THAT(bounds.x, WithinAbs(x, k_tolerance));
    CHECK_THAT(bounds.y, WithinAbs(y, k_tolerance));
    CHECK_THAT(bounds.width, WithinAbs(width, k_tolerance));
    CHECK_THAT(bounds.height, WithinAbs(height, k_tolerance));
  }

} // namespace

TEST_CASE("Unrotated bounds are exactly the transform and size",
          "[scene][bounds]") {
  const auto bounds = make_object(12.5f, -7.25f, 40, 20, 0.0f).bounds();

  CHECK(bounds.x == 12.5f);
  CHECK(bounds.y == -7.25f);
  CHECK(bounds.width == 40.0f);
  CHECK(bounds.height == 20.0f);
}

TEST_CASE("A 90 degree rotation swaps width and height about the center",
          "[scene][bounds]") {
  check_bounds(make_object(10.0f, 10.0f, 40, 20, 90.0f).bounds(), 20.0, 0.0,
               20.0, 40.0);
}

TEST_CASE("A 180 degree rotation returns the original bounds",
          "[scene][bounds]") {
  check_bounds(make_object(10.0f, 10.0f, 40, 20, 180.0f).bounds(), 10.0, 10.0,
               40.0, 20.0);
}

TEST_CASE("A 270 degree rotation swaps width and height about the center",
          "[scene][bounds]") {
  check_bounds(make_object(10.0f, 10.0f, 40, 20, 270.0f).bounds(), 20.0, 0.0,
               20.0, 40.0);
}

TEST_CASE("A 45 degree rotation matches the closed-form bounding box",
          "[scene][bounds]") {
  const double side = 60.0 * 0.70710678118654752;

  check_bounds(make_object(10.0f, 10.0f, 40, 20, 45.0f).bounds(),
               30.0 - side / 2.0, 20.0 - side / 2.0, side, side);
}

TEST_CASE("Negative and over-full-turn angles give the same bounds as their "
          "equivalent angle",
          "[scene][bounds]") {
  const auto expected = make_object(10.0f, 10.0f, 40, 20, 90.0f).bounds();

  check_bounds(make_object(10.0f, 10.0f, 40, 20, -90.0f).bounds(), expected.x,
               expected.y, expected.width, expected.height);
  check_bounds(make_object(10.0f, 10.0f, 40, 20, 450.0f).bounds(), expected.x,
               expected.y, expected.width, expected.height);
}
