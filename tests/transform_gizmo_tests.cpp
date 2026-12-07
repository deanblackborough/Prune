#include <cmath>
#include <numbers>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "prune/editor/tools/transform_gizmo.hpp"

namespace gizmo = prune::editor::tools::transform_gizmo;

namespace {

  constexpr double k_tolerance = 1e-3;

  float degrees_to_radians(float degrees) {
    return degrees * (std::numbers::pi_v<float> / 180.0f);
  }

} // namespace

TEST_CASE("The rotate handle floats above the outline's top centre",
          "[editor][gizmo]") {
  const SDL_Rect outline{100, 100, 60, 40};

  const SDL_Rect handle = gizmo::rotate_handle_rect(outline);

  CHECK(handle.x == 125);
  CHECK(handle.y == 75);
  CHECK(handle.w == gizmo::k_rotate_handle_size);
  CHECK(handle.h == gizmo::k_rotate_handle_size);
  CHECK(gizmo::contains_point(handle, 130, 80));
  CHECK_FALSE(gizmo::contains_point(handle, 130, 100));
}

TEST_CASE("A quarter turn of the mouse about the center is 90 degrees",
          "[editor][gizmo]") {
  using Catch::Matchers::WithinAbs;

  CHECK_THAT(gizmo::rotation_drag_delta_degrees(0.0f, 0.0f, 10.0f, 0.0f, 0.0f,
                                                10.0f),
             WithinAbs(90.0, k_tolerance));
  CHECK_THAT(gizmo::rotation_drag_delta_degrees(0.0f, 0.0f, 10.0f, 0.0f, 0.0f,
                                                -10.0f),
             WithinAbs(-90.0, k_tolerance));
}

TEST_CASE("The rotation delta ignores how far the mouse is from the center",
          "[editor][gizmo]") {
  using Catch::Matchers::WithinAbs;

  CHECK_THAT(gizmo::rotation_drag_delta_degrees(50.0f, 50.0f, 60.0f, 50.0f,
                                                150.0f, 50.0f),
             WithinAbs(0.0, k_tolerance));
}

TEST_CASE("Dragging across the plus/minus 180 degree seam stays continuous",
          "[editor][gizmo]") {
  using Catch::Matchers::WithinAbs;

  const float start_x = std::cos(degrees_to_radians(170.0f)) * 10.0f;
  const float start_y = std::sin(degrees_to_radians(170.0f)) * 10.0f;
  const float current_x = std::cos(degrees_to_radians(-170.0f)) * 10.0f;
  const float current_y = std::sin(degrees_to_radians(-170.0f)) * 10.0f;

  CHECK_THAT(gizmo::rotation_drag_delta_degrees(0.0f, 0.0f, start_x, start_y,
                                                current_x, current_y),
             WithinAbs(20.0, k_tolerance));
  CHECK_THAT(gizmo::rotation_drag_delta_degrees(0.0f, 0.0f, current_x,
                                                current_y, start_x, start_y),
             WithinAbs(-20.0, k_tolerance));
}
