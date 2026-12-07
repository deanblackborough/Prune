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
  constexpr double k_tolerance = 1e-3;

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
      prune::GameObject platform =
          prune::platformer_factory::create_platform(x, y, width, height,
                                                     "Platform");
      platform.transform.rotation_degrees = rotation_degrees;
      return state.objects.create_object(platform);
    }

    void hold_key(SDL_Scancode scancode) {
      SDL_Event event{};
      event.type = SDL_KEYDOWN;
      event.key.keysym.scancode = scancode;
      input.process_event(event);
    }

    void tick() {
      behaviour.update(state, camera, platformer_state, k_tick, input, true);
    }

    [[nodiscard]] const prune::GameObject& get(prune::GameObjectId id) const {
      return *state.objects.get_by_id(id);
    }
  };

} // namespace

TEST_CASE("A player lands on top of a rotated platform's bounds",
          "[platformer][rotation]") {
  using Catch::Matchers::WithinAbs;

  PlatformerFixture fixture;
  const auto platform = fixture.add_platform(100.0f, 200.0f, 160, 32, 10.0f);
  const auto player = fixture.add_player(172.0f, 100.0f);

  for (int i = 0; i < 180; ++i) {
    fixture.tick();
    REQUIRE_FALSE(prune::collision::is_overlapping(fixture.get(player),
                                                   fixture.get(platform)));
  }

  const prune::RectF bounds = fixture.get(platform).bounds();
  CHECK(fixture.platformer_state.runtime.player_grounded);
  CHECK_THAT(fixture.get(player).transform.y + 16.0f,
             WithinAbs(bounds.y, k_tolerance));
}

TEST_CASE("A player walking into a rotated platform stops at its bounds",
          "[platformer][rotation]") {
  using Catch::Matchers::WithinAbs;

  PlatformerFixture fixture;
  const auto platform = fixture.add_platform(100.0f, 200.0f, 160, 32, 10.0f);
  fixture.state.objects.create_object(
      prune::platformer_factory::create_platform(0.0f, 246.0f, 600, 32,
                                                 "Floor"));
  const auto player = fixture.add_player(300.0f, 230.0f);
  fixture.hold_key(SDL_SCANCODE_A);

  for (int i = 0; i < 120; ++i) {
    fixture.tick();
    REQUIRE_FALSE(prune::collision::is_overlapping(fixture.get(player),
                                                   fixture.get(platform)));
  }

  const prune::RectF bounds = fixture.get(platform).bounds();
  CHECK(fixture.platformer_state.runtime.player_grounded);
  CHECK_THAT(fixture.get(player).transform.x,
             WithinAbs(bounds.x + bounds.width, k_tolerance));
  CHECK_THAT(fixture.get(player).transform.y, WithinAbs(230.0, k_tolerance));
}
