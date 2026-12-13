#include <string>

#include <catch2/catch_test_macros.hpp>

#include "prune/scene/game_object.hpp"
#include "prune/scene/object_concept.hpp"
#include "prune/scene/scene_camera.hpp"
#include "prune/scene/text_factory.hpp"

namespace prune {

  namespace {

    [[nodiscard]] GameObject make_object(float x, float y, int width,
                                         int height) {
      GameObject object{};
      object.transform.x = x;
      object.transform.y = y;
      object.size.width = width;
      object.size.height = height;
      return object;
    }

    [[nodiscard]] GameObject make_hud_object(float x, float y, int width,
                                             int height) {
      GameObject object = make_object(x, y, width, height);
      object.render.anchor = RenderAnchor::Camera;
      return object;
    }

    void check_same_rect(const SDL_Rect& actual, const SDL_Rect& expected) {
      CHECK(actual.x == expected.x);
      CHECK(actual.y == expected.y);
      CHECK(actual.w == expected.w);
      CHECK(actual.h == expected.h);
    }

  } // namespace

  TEST_CASE("an object is anchored to the world unless it says otherwise",
            "[screen-space]") {
    GameObject object{};
    CHECK(object.render.anchor == RenderAnchor::World);
    CHECK_FALSE(object.anchored_to_camera());

    object.render.anchor = RenderAnchor::Camera;
    CHECK(object.anchored_to_camera());
  }

  TEST_CASE("a world object converts exactly as the world conversion does",
            "[screen-space]") {
    SceneCamera camera;
    camera.editor().x = 37.5f;
    camera.editor().y = -12.25f;
    camera.editor().zoom = 2.5f;

    GameObject object = make_object(100.3f, 64.7f, 33, 21);
    check_same_rect(camera.screen_rect(object),
                    camera.world_to_screen_rect(object));
    check_same_rect(camera.screen_bounds(object),
                    camera.world_to_screen_rect(object.bounds()));

    object.transform.rotation_degrees = 33.0f;
    check_same_rect(camera.screen_rect(object),
                    camera.world_to_screen_rect(object));
    check_same_rect(camera.screen_bounds(object),
                    camera.world_to_screen_rect(object.bounds()));
  }

  TEST_CASE("a camera-anchored object is its own rectangle in view pixels",
            "[screen-space]") {
    SceneCamera camera;
    const GameObject object = make_hud_object(16.0f, 24.0f, 120, 30);

    check_same_rect(camera.screen_rect(object), SDL_Rect{16, 24, 120, 30});
    check_same_rect(camera.screen_bounds(object), SDL_Rect{16, 24, 120, 30});
  }

  TEST_CASE("a camera-anchored object rounds its position to whole pixels",
            "[screen-space]") {
    SceneCamera camera;
    const GameObject object = make_hud_object(10.4f, 20.6f, 50, 10);

    check_same_rect(camera.screen_rect(object), SDL_Rect{10, 21, 50, 10});
    check_same_rect(camera.screen_bounds(object), SDL_Rect{10, 21, 50, 10});
  }

  TEST_CASE("a camera-anchored object does not move with the camera",
            "[screen-space]") {
    SceneCamera camera;
    const GameObject object = make_hud_object(16.0f, 24.0f, 120, 30);
    const SDL_Rect expected{16, 24, 120, 30};

    const float xs[] = {0.0f, 250.5f, -1000.0f};
    const float zooms[] = {0.5f, 1.0f, 3.0f, 8.0f};

    for (const float x : xs) {
      for (const float zoom : zooms) {
        for (const bool game : {false, true}) {
          Camera& active = game ? camera.game() : camera.editor();
          active.x = x;
          active.y = x * 0.5f;
          active.zoom = zoom;

          if (game) {
            camera.activate_game();
          } else {
            camera.activate_editor();
          }

          check_same_rect(camera.screen_rect(object), expected);
          check_same_rect(camera.screen_bounds(object), expected);
        }
      }
    }
  }

  TEST_CASE("a world object does move with the camera", "[screen-space]") {
    SceneCamera camera;
    camera.editor().zoom = 1.0f;
    const GameObject object = make_object(100.0f, 100.0f, 20, 20);

    const SDL_Rect before = camera.screen_rect(object);
    camera.editor().x += 30.0f;
    const SDL_Rect after = camera.screen_rect(object);

    CHECK(after.x == before.x - 30);
    CHECK(after.y == before.y);
  }

  TEST_CASE("rotated camera-anchored bounds turn about the box centre",
            "[screen-space]") {
    SceneCamera camera;
    camera.editor().zoom = 4.0f;

    GameObject object = make_hud_object(100.0f, 100.0f, 100, 20);
    object.transform.rotation_degrees = 90.0f;

    check_same_rect(camera.screen_rect(object), SDL_Rect{100, 100, 100, 20});
    check_same_rect(camera.screen_bounds(object), SDL_Rect{140, 60, 20, 100});
  }

  TEST_CASE("switching to the camera anchor clears solid, and world keeps it",
            "[screen-space]") {
    GameObject object{};
    object.collision.solid = true;

    set_render_anchor(object, RenderAnchor::Camera);
    CHECK(object.anchored_to_camera());
    CHECK_FALSE(object.collision.solid);

    object.collision.solid = true;
    set_render_anchor(object, RenderAnchor::World);
    CHECK_FALSE(object.anchored_to_camera());
    CHECK(object.collision.solid);
  }

  TEST_CASE("only generic objects offer the camera anchor", "[screen-space]") {
    CHECK(object_concepts::supports_camera_anchor(text_factory::create_text()));

    GameObject generic{};
    generic.semantics.concept_id =
        std::string(object_concepts::scene_object.id);
    CHECK(object_concepts::supports_camera_anchor(generic));

    GameObject platform{};
    platform.semantics.concept_id = "platformer.platform";
    CHECK_FALSE(object_concepts::supports_camera_anchor(platform));

    CHECK_FALSE(object_concepts::supports_camera_anchor(GameObject{}));
  }

} // namespace prune
