#include <cmath>
#include <limits>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "prune/scene/sprite_animation.hpp"

namespace {

  using namespace prune;
  using Catch::Matchers::WithinAbs;

  constexpr double k_tolerance = 1e-5;

  SpriteSheetLibrary make_library() {
    SpriteSheet sheet;
    sheet.name = "sheet";
    sheet.image = "sheet.png";
    sheet.width = 64;
    sheet.height = 64;
    sheet.cells_x = 4;
    sheet.cells_y = 4;
    sheet.gap = 0;
    sheet.sprites.push_back(SheetSprite{"run", 1, 1, 1, 4});
    sheet.sprites.push_back(SheetSprite{"still", 2, 1, 2, 1});
    sheet.sprites.push_back(SheetSprite{"broken", 9, 1, 9, 2});

    SpriteSheetLibrary library;
    library.sheets.push_back(sheet);
    return library;
  }

  GameObject make_animated(const char* sprite) {
    GameObject object;
    object.render.type = RenderType::SpriteSheet;
    object.render.sprite_sheet.sheet = "sheet";
    object.render.sprite_sheet.sprite = sprite;
    object.render.sprite_sheet.frames_per_second = 4.0f;
    object.render.sprite_sheet.loop = true;
    return object;
  }

} // namespace

TEST_CASE("a sprite with one frame never leaves frame zero", "[animation]") {
  ObjectRuntimeState state;
  state.frame = 3;
  state.frame_elapsed = 0.5f;

  advance_animation(state, 1, 8.0f, true, 1.0f);

  CHECK(state.frame == 0);
  CHECK(state.frame_elapsed == 0.0f);

  advance_animation(state, 0, 8.0f, true, 1.0f);
  CHECK(state.frame == 0);
}

TEST_CASE("a frame lasts one over frames per second", "[animation]") {
  ObjectRuntimeState state;

  advance_animation(state, 4, 4.0f, true, 0.125f);
  CHECK(state.frame == 0);
  CHECK_THAT(state.frame_elapsed, WithinAbs(0.125, k_tolerance));

  advance_animation(state, 4, 4.0f, true, 0.125f);
  CHECK(state.frame == 1);
  CHECK_THAT(state.frame_elapsed, WithinAbs(0.0, k_tolerance));

  advance_animation(state, 4, 4.0f, true, 0.5f);
  CHECK(state.frame == 3);
}

TEST_CASE("time left over from one tick carries into the next", "[animation]") {
  ObjectRuntimeState state;

  advance_animation(state, 10, 10.0f, true, 0.06f);
  CHECK(state.frame == 0);

  advance_animation(state, 10, 10.0f, true, 0.06f);
  CHECK(state.frame == 1);
  CHECK_THAT(state.frame_elapsed, WithinAbs(0.02, 1e-4));
}

TEST_CASE("a looping sprite wraps back to the first frame", "[animation]") {
  ObjectRuntimeState state;

  for (int i = 0; i < 3; ++i) {
    advance_animation(state, 3, 4.0f, true, 0.25f);
  }

  CHECK(state.frame == 0);

  advance_animation(state, 3, 4.0f, true, 0.25f);
  CHECK(state.frame == 1);
}

TEST_CASE("a sprite that does not loop holds its last frame", "[animation]") {
  ObjectRuntimeState state;

  for (int i = 0; i < 10; ++i) {
    advance_animation(state, 3, 4.0f, false, 0.25f);
  }

  CHECK(state.frame == 2);
  CHECK(state.frame_elapsed == 0.0f);
}

TEST_CASE("a long tick catches up without looping through every frame",
          "[animation]") {
  ObjectRuntimeState looping;
  advance_animation(looping, 4, 10.0f, true, 3.5f);
  CHECK(looping.frame == 3);

  ObjectRuntimeState once;
  advance_animation(once, 4, 10.0f, false, 3.5f);
  CHECK(once.frame == 3);

  ObjectRuntimeState huge;
  advance_animation(huge, 4, 60.0f, true, 1.0e9f);
  CHECK(huge.frame >= 0);
  CHECK(huge.frame < 4);
  CHECK(huge.frame_elapsed >= 0.0f);
  CHECK(huge.frame_elapsed <= 1.0f / 60.0f);
}

TEST_CASE("a tick that is not a positive number leaves playback alone",
          "[animation]") {
  const float not_a_number = std::numeric_limits<float>::quiet_NaN();
  const float infinity = std::numeric_limits<float>::infinity();

  for (const float dt : {0.0f, -1.0f, not_a_number, infinity}) {
    ObjectRuntimeState state;
    state.frame = 2;
    state.frame_elapsed = 0.05f;

    advance_animation(state, 4, 4.0f, true, dt);

    CHECK(state.frame == 2);
    CHECK_THAT(state.frame_elapsed, WithinAbs(0.05, k_tolerance));
  }
}

TEST_CASE("a speed that is not a positive number holds the current frame",
          "[animation]") {
  const float not_a_number = std::numeric_limits<float>::quiet_NaN();

  for (const float fps : {0.0f, -4.0f, not_a_number}) {
    ObjectRuntimeState state;
    state.frame = 2;

    advance_animation(state, 4, fps, true, 1.0f);

    CHECK(state.frame == 2);
  }
}

TEST_CASE("a frame past the end of a shorter sprite is pulled back in",
          "[animation]") {
  ObjectRuntimeState state;
  state.frame = 9;

  advance_animation(state, 3, 4.0f, true, 0.0f);

  CHECK(state.frame == 2);
}

TEST_CASE("playback state does not change an object's authored visual",
          "[animation]") {
  GameObjectManager objects;
  const GameObjectId id = objects.create_object(make_animated("run"));

  advance_sprite_animations(objects, make_library(), 0.5f);

  const GameObject* object = objects.get_by_id(id);
  REQUIRE(object != nullptr);
  CHECK(object->runtime.frame == 2);
  CHECK(object->render.sprite_sheet.sprite == "run");
  CHECK(object->render.sprite_sheet.frames_per_second == 4.0f);
  CHECK(object->render.sprite_sheet.loop);
}

TEST_CASE("only active sprite sheet objects are advanced", "[animation]") {
  GameObjectManager objects;

  const GameObjectId animated = objects.create_object(make_animated("run"));

  GameObject inactive_object = make_animated("run");
  inactive_object.lifecycle.active = false;
  const GameObjectId inactive = objects.create_object(inactive_object);

  GameObject rectangle_object = make_animated("run");
  rectangle_object.render.type = RenderType::Rectangle;
  const GameObjectId rectangle = objects.create_object(rectangle_object);

  advance_sprite_animations(objects, make_library(), 0.25f);

  CHECK(objects.get_by_id(animated)->runtime.frame == 1);
  CHECK(objects.get_by_id(inactive)->runtime.frame == 0);
  CHECK(objects.get_by_id(rectangle)->runtime.frame == 0);
}

TEST_CASE("an object that cannot be resolved stays on frame zero",
          "[animation]") {
  GameObjectManager objects;

  GameObject missing_sheet = make_animated("run");
  missing_sheet.render.sprite_sheet.sheet = "gone";
  missing_sheet.runtime.frame = 2;
  const GameObjectId missing_sheet_id = objects.create_object(missing_sheet);

  GameObject missing_sprite = make_animated("gone");
  missing_sprite.runtime.frame = 2;
  const GameObjectId missing_sprite_id = objects.create_object(missing_sprite);

  const GameObjectId broken_id = objects.create_object(make_animated("broken"));
  const GameObjectId still_id = objects.create_object(make_animated("still"));

  advance_sprite_animations(objects, make_library(), 1.0f);

  CHECK(objects.get_by_id(missing_sheet_id)->runtime.frame == 0);
  CHECK(objects.get_by_id(missing_sprite_id)->runtime.frame == 0);
  CHECK(objects.get_by_id(broken_id)->runtime.frame == 0);
  CHECK(objects.get_by_id(still_id)->runtime.frame == 0);
}

TEST_CASE("each object plays at its own speed and loop setting",
          "[animation]") {
  GameObjectManager objects;

  GameObject slow = make_animated("run");
  slow.render.sprite_sheet.frames_per_second = 2.0f;
  const GameObjectId slow_id = objects.create_object(slow);

  GameObject fast = make_animated("run");
  fast.render.sprite_sheet.frames_per_second = 8.0f;
  fast.render.sprite_sheet.loop = false;
  const GameObjectId fast_id = objects.create_object(fast);

  advance_sprite_animations(objects, make_library(), 1.0f);

  CHECK(objects.get_by_id(slow_id)->runtime.frame == 2);
  CHECK(objects.get_by_id(fast_id)->runtime.frame == 3);
}
