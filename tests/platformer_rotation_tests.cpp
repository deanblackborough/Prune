#include <cmath>
#include <numbers>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "prune/core/input.hpp"
#include "prune/scene/collision.hpp"
#include "prune/scene/platformer/platformer_behaviour.hpp"
#include "prune/scene/platformer/platformer_factory.hpp"
#include "prune/scene/scene_camera.hpp"
#include "prune/scene/scene_state.hpp"

namespace {

  constexpr float k_tick = 1.0f / 60.0f;
  constexpr double k_tolerance = 1e-2;

  struct PlatformerFixture {
    prune::WorldState state;
    prune::SceneCamera camera;
    prune::PlatformerState platformer_state;
    prune::PlatformerBehaviour behaviour;
    prune::Input input;

    prune::GameObjectId add_player(float x, float y) {
      prune::GameObject player = prune::platformer_factory::create_player();
      player.transform.x = x;
      player.transform.y = y;
      platformer_state.player_id = state.objects.create_object(player);
      return platformer_state.player_id;
    }

    prune::GameObjectId add_platform(float x, float y, int width, int height,
                                     float rotation_degrees) {
      prune::GameObject platform = prune::platformer_factory::create_platform(
          x, y, width, height, "Platform");
      platform.transform.rotation_degrees = rotation_degrees;
      return state.objects.create_object(platform);
    }

    void hold_key(SDL_Scancode scancode) {
      SDL_Event event{};
      event.type = SDL_KEYDOWN;
      event.key.keysym.scancode = scancode;
      input.process_event(event);
    }

    void tick(int count = 1) {
      for (int i = 0; i < count; ++i) {
        behaviour.update(state, camera, platformer_state, k_tick, input, true);
      }
    }

    [[nodiscard]] const prune::GameObject& get(prune::GameObjectId id) const {
      return *state.objects.get_by_id(id);
    }

    [[nodiscard]] bool grounded() const {
      return platformer_state.runtime.player_grounded;
    }
  };

  bool is_penetrating(const prune::GameObject& a, const prune::GameObject& b) {
    const auto hit = prune::collision::penetration(a, b);
    return hit.has_value() && hit->depth > 0.01f;
  }

  float below_surface_distance(const prune::GameObject& player,
                               const prune::GameObject& platform) {
    const float radians = platform.transform.rotation_degrees *
                          (std::numbers::pi_v<float> / 180.0f);
    const float centre_x = platform.transform.x +
                           (static_cast<float>(platform.size.width) * 0.5f);
    const float centre_y = platform.transform.y +
                           (static_cast<float>(platform.size.height) * 0.5f);
    const float corner_x = player.transform.x;
    const float corner_y =
        player.transform.y + static_cast<float>(player.size.height);

    return ((corner_x - centre_x) * -std::sin(radians)) +
           ((corner_y - centre_y) * std::cos(radians));
  }

} // namespace

TEST_CASE("A player lands on the visible surface of a rotated platform",
          "[platformer][rotation]") {
  using Catch::Matchers::WithinAbs;

  PlatformerFixture fixture;
  const auto platform = fixture.add_platform(100.0f, 200.0f, 160, 32, 10.0f);
  const auto player = fixture.add_player(172.0f, 100.0f);

  fixture.tick(180);

  CHECK(fixture.grounded());
  CHECK_FALSE(is_penetrating(fixture.get(player), fixture.get(platform)));
  CHECK_THAT(below_surface_distance(fixture.get(player), fixture.get(platform)),
             WithinAbs(-16.0, k_tolerance));
}

TEST_CASE("A player stands still on a slope", "[platformer][rotation]") {
  using Catch::Matchers::WithinAbs;

  PlatformerFixture fixture;
  fixture.add_platform(100.0f, 200.0f, 160, 32, 10.0f);
  const auto player = fixture.add_player(172.0f, 100.0f);

  fixture.tick(180);
  const float settled_x = fixture.get(player).transform.x;
  const float settled_y = fixture.get(player).transform.y;

  for (int i = 0; i < 60; ++i) {
    fixture.tick();
    REQUIRE(fixture.grounded());
  }

  CHECK_THAT(fixture.get(player).transform.x,
             WithinAbs(settled_x, k_tolerance));
  CHECK_THAT(fixture.get(player).transform.y,
             WithinAbs(settled_y, k_tolerance));
}

TEST_CASE("A player walks up a gentle slope", "[platformer][rotation]") {
  PlatformerFixture fixture;
  fixture.add_platform(100.0f, 200.0f, 160, 32, 10.0f);
  const auto player = fixture.add_player(232.0f, 100.0f);

  fixture.tick(180);
  const float start_x = fixture.get(player).transform.x;
  const float start_y = fixture.get(player).transform.y;

  fixture.hold_key(SDL_SCANCODE_A);

  for (int i = 0; i < 40; ++i) {
    fixture.tick();
    REQUIRE(fixture.grounded());
  }

  CHECK(start_x - fixture.get(player).transform.x > 75.0f);
  CHECK(start_y - fixture.get(player).transform.y > 12.0f);
  CHECK(start_y - fixture.get(player).transform.y < 16.0f);
}

TEST_CASE("A steep rotated platform blocks the player like a wall",
          "[platformer][rotation]") {
  using Catch::Matchers::WithinAbs;

  PlatformerFixture fixture;
  const auto platform = fixture.add_platform(100.0f, 200.0f, 160, 32, 80.0f);
  fixture.state.objects.create_object(
      prune::platformer_factory::create_platform(0.0f, 300.0f, 600, 32,
                                                 "Floor"));
  const auto player = fixture.add_player(300.0f, 284.0f);
  fixture.hold_key(SDL_SCANCODE_A);

  fixture.tick(120);
  const float blocked_x = fixture.get(player).transform.x;
  const float blocked_y = fixture.get(player).transform.y;
  fixture.tick(30);

  CHECK_FALSE(is_penetrating(fixture.get(player), fixture.get(platform)));
  CHECK(blocked_x > 180.0f);
  CHECK_THAT(fixture.get(player).transform.x,
             WithinAbs(blocked_x, k_tolerance));
  CHECK_THAT(fixture.get(player).transform.y,
             WithinAbs(blocked_y, k_tolerance));
}
