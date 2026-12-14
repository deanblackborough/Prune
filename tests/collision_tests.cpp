#include <cmath>
#include <numbers>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "prune/scene/collision.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/text_factory.hpp"

namespace {

  constexpr double k_tolerance = 1e-3;

  prune::GameObject make_box(float x, float y, int width, int height,
                             float rotation_degrees = 0.0f) {
    prune::GameObject object{};
    object.transform.x = x;
    object.transform.y = y;
    object.transform.rotation_degrees = rotation_degrees;
    object.size.width = width;
    object.size.height = height;
    return object;
  }

  float radians(float degrees) {
    return degrees * (std::numbers::pi_v<float> / 180.0f);
  }

} // namespace

TEST_CASE("Unrotated boxes overlap exactly when their rectangles do",
          "[collision]") {
  const auto a = make_box(0.0f, 0.0f, 16, 16);

  CHECK(prune::collision::is_overlapping(a, make_box(12.0f, 0.0f, 16, 16)));
  CHECK_FALSE(
      prune::collision::is_overlapping(a, make_box(16.0f, 0.0f, 16, 16)));
  CHECK_FALSE(
      prune::collision::is_overlapping(a, make_box(0.0f, 20.0f, 16, 16)));
}

TEST_CASE("A rotated platform overlaps only where its visible shape is",
          "[collision]") {
  const auto platform = make_box(100.0f, 200.0f, 160, 32, 10.0f);

  const auto inside_bounding_box_only = make_box(248.0f, 188.0f, 4, 4);
  const auto inside_shape = make_box(178.0f, 214.0f, 4, 4);

  CHECK_FALSE(
      prune::collision::is_overlapping(inside_bounding_box_only, platform));
  CHECK_FALSE(
      prune::collision::is_overlapping(platform, inside_bounding_box_only));
  CHECK(prune::collision::is_overlapping(inside_shape, platform));
  CHECK(prune::collision::is_overlapping(platform, inside_shape));
}

TEST_CASE("Corners follow the rotation about the centre", "[collision]") {
  using Catch::Matchers::WithinAbs;

  const auto corners =
      prune::collision::corners(make_box(10.0f, 10.0f, 40, 20, 90.0f));

  CHECK_THAT(corners[0].x, WithinAbs(40.0, k_tolerance));
  CHECK_THAT(corners[0].y, WithinAbs(0.0, k_tolerance));
  CHECK_THAT(corners[1].x, WithinAbs(40.0, k_tolerance));
  CHECK_THAT(corners[1].y, WithinAbs(40.0, k_tolerance));
  CHECK_THAT(corners[2].x, WithinAbs(20.0, k_tolerance));
  CHECK_THAT(corners[2].y, WithinAbs(40.0, k_tolerance));
  CHECK_THAT(corners[3].x, WithinAbs(20.0, k_tolerance));
  CHECK_THAT(corners[3].y, WithinAbs(0.0, k_tolerance));
}

TEST_CASE("Penetration of two unrotated boxes is along the shallow axis",
          "[collision]") {
  using Catch::Matchers::WithinAbs;

  const auto hit = prune::collision::penetration(make_box(0.0f, 0.0f, 16, 16),
                                                 make_box(12.0f, 0.0f, 16, 16));

  REQUIRE(hit.has_value());
  CHECK_THAT(hit->normal_x, WithinAbs(-1.0, k_tolerance));
  CHECK_THAT(hit->normal_y, WithinAbs(0.0, k_tolerance));
  CHECK_THAT(hit->depth, WithinAbs(4.0, k_tolerance));
}

TEST_CASE("A box resting on a sloped platform is pushed along the slope normal",
          "[collision]") {
  using Catch::Matchers::WithinAbs;

  const float sine = std::sin(radians(10.0f));
  const float cosine = std::cos(radians(10.0f));
  const float depth = 0.2f;
  const float reach = 16.0f + (8.0f * (sine + cosine)) - depth;

  const auto platform = make_box(100.0f, 200.0f, 160, 32, 10.0f);
  const auto box = make_box(180.0f + (sine * reach) - 8.0f,
                            216.0f - (cosine * reach) - 8.0f, 16, 16);

  const auto hit = prune::collision::penetration(box, platform);

  REQUIRE(hit.has_value());
  CHECK_THAT(hit->normal_x, WithinAbs(sine, k_tolerance));
  CHECK_THAT(hit->normal_y, WithinAbs(-cosine, k_tolerance));
  CHECK_THAT(hit->depth, WithinAbs(depth, k_tolerance));
}

TEST_CASE("Resolving against a rotated wall pushes out of its visible face",
          "[collision]") {
  using Catch::Matchers::WithinAbs;

  prune::GameObjectManager objects;
  prune::GameObject wall = make_box(100.0f, 100.0f, 100, 20, 90.0f);
  wall.collision.solid = true;
  objects.create_object(wall);

  prune::GameObject mover = make_box(128.0f, 100.0f, 16, 16);
  mover.runtime.velocity.x = 50.0f;
  mover.runtime.velocity.y = 10.0f;

  prune::collision::resolve_against_solids(mover, objects);

  CHECK_THAT(mover.transform.x, WithinAbs(124.0, k_tolerance));
  CHECK_THAT(mover.transform.y, WithinAbs(100.0, k_tolerance));
  CHECK_THAT(mover.runtime.velocity.x, WithinAbs(0.0, k_tolerance));
  CHECK_THAT(mover.runtime.velocity.y, WithinAbs(10.0, k_tolerance));
}

TEST_CASE("A solid text box blocks a mover and a non-solid one does not",
          "[collision][text]") {
  using Catch::Matchers::WithinAbs;

  const auto resolve_against_text = [](bool solid) {
    prune::GameObjectManager objects;
    prune::GameObject text = prune::text_factory::create_text();
    text.transform.x = 100.0f;
    text.transform.y = 100.0f;
    text.size.width = 96;
    text.size.height = 24;
    text.collision.solid = solid;
    objects.create_object(text);

    prune::GameObject mover = make_box(128.0f, 100.0f, 16, 16);
    mover.runtime.velocity.y = 30.0f;

    prune::collision::resolve_against_solids(mover, objects);
    return mover;
  };

  const prune::GameObject blocked = resolve_against_text(true);
  CHECK_THAT(blocked.transform.x, WithinAbs(128.0, k_tolerance));
  CHECK_THAT(blocked.transform.y, WithinAbs(84.0, k_tolerance));
  CHECK_THAT(blocked.runtime.velocity.y, WithinAbs(0.0, k_tolerance));

  const prune::GameObject free = resolve_against_text(false);
  CHECK_THAT(free.transform.x, WithinAbs(128.0, k_tolerance));
  CHECK_THAT(free.transform.y, WithinAbs(100.0, k_tolerance));
  CHECK_THAT(free.runtime.velocity.y, WithinAbs(30.0, k_tolerance));
}
