#include <algorithm>
#include <limits>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/event_dispatch.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/object_state.hpp"
#include "prune/scene/reaction_executor.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/scene/scene_effects.hpp"
#include "prune/scene/scene_event.hpp"
#include "prune/scene/sound_requests.hpp"
#include "prune/scene/sprite_animation.hpp"

namespace {

  using namespace prune;
  using Catch::Approx;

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

  PlayAnimation animation(const char* sprite = "run", float fps = 4.0f) {
    return PlayAnimation{"sheet", sprite, fps};
  }

  GameObjectId add_object(GameObjectManager& objects) {
    return objects.create_object(GameObject{});
  }

  GameObject& at(GameObjectManager& objects, GameObjectId id) {
    GameObject* object = objects.get_by_id(id);
    REQUIRE(object != nullptr);
    return *object;
  }

  void tick(GameObjectManager& objects, float dt) {
    advance_sprite_animations(objects, make_library(), dt);
  }

} // namespace

TEST_CASE("a one-shot lasts its frames at its speed", "[oneshot]") {
  CHECK(one_shot_duration(4, 4.0f) == Approx(1.0f));
  CHECK(one_shot_duration(1, 4.0f) == Approx(0.25f));
  CHECK(one_shot_duration(8, 16.0f) == Approx(0.5f));
}

TEST_CASE("a one-shot with nothing to play, or no speed, lasts no time",
          "[oneshot]") {
  CHECK(one_shot_duration(0, 4.0f) == 0.0f);
  CHECK(one_shot_duration(-3, 4.0f) == 0.0f);
  CHECK(one_shot_duration(4, 0.0f) == 0.0f);
  CHECK(one_shot_duration(4, -1.0f) == 0.0f);
  CHECK(one_shot_duration(4, std::numeric_limits<float>::infinity()) == 0.0f);
  CHECK(one_shot_duration(4, std::numeric_limits<float>::quiet_NaN()) == 0.0f);
}

TEST_CASE("starting a one-shot writes the sprite override from frame zero",
          "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);
  object.runtime.frame = 3;
  object.runtime.frame_elapsed = 0.2f;

  REQUIRE(start_one_shot(object, animation("run", 12.0f), false));

  REQUIRE(object.runtime.sprite_sheet_override.has_value());
  const SpriteSheetVisual& visual = *object.runtime.sprite_sheet_override;
  CHECK(visual.sheet == "sheet");
  CHECK(visual.sprite == "run");
  CHECK(visual.frames_per_second == 12.0f);
  CHECK_FALSE(visual.loop);
  CHECK(object.runtime.frame == 0);
  CHECK(object.runtime.frame_elapsed == 0.0f);
  REQUIRE(object.runtime.one_shot.has_value());
  CHECK(object.runtime.one_shot->elapsed == 0.0f);
  CHECK_FALSE(object.runtime.one_shot->preview);
}

TEST_CASE("a one-shot's speed is clamped when it starts", "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);

  REQUIRE(start_one_shot(object, animation("run", 9000.0f), false));
  CHECK(object.runtime.sprite_sheet_override->frames_per_second ==
        k_max_frames_per_second);
}

TEST_CASE("a one-shot that names no sheet or no sprite does nothing",
          "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);

  CHECK_FALSE(start_one_shot(object, PlayAnimation{}, false));
  CHECK_FALSE(start_one_shot(object, PlayAnimation{"sheet", "", 4.0f}, false));
  CHECK_FALSE(start_one_shot(object, PlayAnimation{"", "run", 4.0f}, false));

  CHECK_FALSE(object.runtime.sprite_sheet_override.has_value());
  CHECK_FALSE(object.runtime.one_shot.has_value());
}

TEST_CASE("an inactive object does not start a one-shot", "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);
  object.lifecycle.active = false;

  CHECK_FALSE(start_one_shot(object, animation(), false));
  CHECK_FALSE(object.runtime.one_shot.has_value());
}

TEST_CASE("a one-shot already playing is left to finish", "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);

  REQUIRE(start_one_shot(object, animation("run", 4.0f), false));
  tick(objects, 0.5f);
  REQUIRE(object.runtime.frame == 2);

  CHECK_FALSE(start_one_shot(object, animation("still", 9.0f), true));

  CHECK(object.runtime.sprite_sheet_override->sprite == "run");
  CHECK(object.runtime.frame == 2);
  CHECK_FALSE(object.runtime.one_shot->preview);
  CHECK(object.runtime.one_shot->elapsed == Approx(0.5f));
}

TEST_CASE("a one-shot plays through once and never loops", "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);
  REQUIRE(start_one_shot(object, animation("run", 4.0f), false));

  tick(objects, 0.25f);
  CHECK(object.runtime.frame == 1);

  tick(objects, 0.25f);
  CHECK(object.runtime.frame == 2);

  tick(objects, 0.25f);
  CHECK(object.runtime.frame == 3);
  CHECK(object.runtime.one_shot.has_value());
}

TEST_CASE("a one-shot's last frame is shown for its full time", "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);
  REQUIRE(start_one_shot(object, animation("run", 4.0f), false));

  tick(objects, 0.9f);

  CHECK(object.runtime.frame == 3);
  REQUIRE(object.runtime.one_shot.has_value());
  CHECK(object.runtime.sprite_sheet_override.has_value());

  tick(objects, 0.1f);

  CHECK_FALSE(object.runtime.one_shot.has_value());
  CHECK_FALSE(object.runtime.sprite_sheet_override.has_value());
  CHECK(object.runtime.frame == 0);
  CHECK(object.runtime.frame_elapsed == 0.0f);
}

TEST_CASE("one long frame ends a one-shot, and a negative one does not move it",
          "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);
  REQUIRE(start_one_shot(object, animation(), false));

  tick(objects, -5.0f);
  REQUIRE(object.runtime.one_shot.has_value());
  CHECK(object.runtime.one_shot->elapsed == 0.0f);

  tick(objects, 1000.0f);
  CHECK_FALSE(object.runtime.one_shot.has_value());
  CHECK_FALSE(object.runtime.sprite_sheet_override.has_value());
}

TEST_CASE("a one-frame sprite is shown for one frame's time", "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);
  REQUIRE(start_one_shot(object, animation("still", 4.0f), false));

  tick(objects, 0.2f);
  CHECK(object.runtime.one_shot.has_value());

  tick(objects, 0.05f);
  CHECK_FALSE(object.runtime.one_shot.has_value());
}

TEST_CASE("a sprite that cannot be drawn ends at once", "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId broken_id = add_object(objects);
  const GameObjectId missing_id = add_object(objects);
  GameObject& broken = at(objects, broken_id);
  GameObject& missing = at(objects, missing_id);

  REQUIRE(start_one_shot(broken, animation("broken"), false));
  REQUIRE(start_one_shot(missing, PlayAnimation{"gone", "run", 4.0f}, false));

  tick(objects, 0.001f);

  CHECK_FALSE(broken.runtime.one_shot.has_value());
  CHECK_FALSE(broken.runtime.sprite_sheet_override.has_value());
  CHECK_FALSE(missing.runtime.one_shot.has_value());
  CHECK_FALSE(missing.runtime.sprite_sheet_override.has_value());
}

TEST_CASE("a one-shot does not change the object's authored look",
          "[oneshot]") {
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);
  object.render.type = RenderType::SpriteSheet;
  object.render.sprite_sheet.sheet = "sheet";
  object.render.sprite_sheet.sprite = "still";
  object.render.sprite_sheet.frames_per_second = 6.0f;
  object.render.sprite_sheet.loop = true;
  const SpriteSheetVisual authored = object.render.sprite_sheet;

  REQUIRE(start_one_shot(object, animation(), false));
  tick(objects, 5.0f);

  CHECK(object.render.sprite_sheet == authored);
  CHECK_FALSE(object.runtime.sprite_sheet_override.has_value());
}

TEST_CASE("a one-shot wins over the state's sprite until it ends, even if the "
          "state changes",
          "[oneshot]") {
  EventBindingLibrary bindings;
  bindings.find_or_add_state("test.a")->sprite =
      StateSprite{"sheet", "still", 4.0f, true};
  bindings.find_or_add_state("test.b")->sprite =
      StateSprite{"sheet", "broken", 4.0f, true};

  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);
  object.runtime.state = "test.a";

  apply_state_sprite(object, bindings);
  REQUIRE(object.runtime.sprite_sheet_override.has_value());
  REQUIRE(object.runtime.sprite_sheet_override->sprite == "still");

  REQUIRE(start_one_shot(object, animation("run", 4.0f), false));
  apply_state_sprite(object, bindings);
  CHECK(object.runtime.sprite_sheet_override->sprite == "run");

  static_cast<void>(report_state(object.runtime, "test.b"));
  apply_state_sprite(object, bindings);
  CHECK(object.runtime.sprite_sheet_override->sprite == "run");
  CHECK(object.runtime.one_shot.has_value());

  tick(objects, 1.0f);
  REQUIRE_FALSE(object.runtime.one_shot.has_value());

  apply_state_sprite(object, bindings);
  REQUIRE(object.runtime.sprite_sheet_override.has_value());
  CHECK(object.runtime.sprite_sheet_override->sprite == "broken");
  CHECK(object.runtime.frame == 0);
}

TEST_CASE("an object with no state sprite goes back to its own look when a "
          "one-shot ends",
          "[oneshot]") {
  EventBindingLibrary bindings;

  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);
  object.runtime.state = "test.a";

  REQUIRE(start_one_shot(object, animation(), false));
  tick(objects, 1.0f);
  apply_state_sprite(object, bindings);

  CHECK_FALSE(object.runtime.sprite_sheet_override.has_value());
  CHECK_FALSE(object.runtime.one_shot.has_value());
}

TEST_CASE("only a preview one-shot keeps a Stopped scene animating",
          "[oneshot][preview]") {
  GameObjectManager objects;
  const GameObjectId previewed_id = add_object(objects);
  const GameObjectId playing_id = add_object(objects);
  const GameObjectId animated_id = add_object(objects);
  GameObject& previewed = at(objects, previewed_id);
  GameObject& playing = at(objects, playing_id);
  GameObject& animated = at(objects, animated_id);
  animated.render.type = RenderType::SpriteSheet;
  animated.render.sprite_sheet.sheet = "sheet";
  animated.render.sprite_sheet.sprite = "run";
  animated.render.sprite_sheet.frames_per_second = 4.0f;

  CHECK_FALSE(has_preview_one_shot(objects));

  REQUIRE(start_one_shot(playing, animation(), false));
  CHECK_FALSE(has_preview_one_shot(objects));

  REQUIRE(start_one_shot(previewed, animation(), true));
  CHECK(has_preview_one_shot(objects));

  advance_preview_one_shots(objects, make_library(), 0.5f);

  CHECK(previewed.runtime.frame == 2);
  CHECK(playing.runtime.frame == 0);
  CHECK(playing.runtime.one_shot->elapsed == 0.0f);
  CHECK(animated.runtime.frame == 0);
}

TEST_CASE("clearing the previews leaves a playing one-shot alone",
          "[oneshot][preview]") {
  GameObjectManager objects;
  const GameObjectId previewed_id = add_object(objects);
  const GameObjectId playing_id = add_object(objects);
  GameObject& previewed = at(objects, previewed_id);
  GameObject& playing = at(objects, playing_id);

  REQUIRE(start_one_shot(previewed, animation(), true));
  REQUIRE(start_one_shot(playing, animation(), false));

  clear_preview_one_shots(objects);

  CHECK_FALSE(previewed.runtime.one_shot.has_value());
  CHECK_FALSE(previewed.runtime.sprite_sheet_override.has_value());
  CHECK(playing.runtime.one_shot.has_value());
  CHECK(playing.runtime.sprite_sheet_override.has_value());
  CHECK_FALSE(has_preview_one_shot(objects));
}

TEST_CASE("a play animation reaction starts on its subject and nobody else",
          "[oneshot][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;
  GameObjectManager objects;
  const GameObjectId subject_id = add_object(objects);
  const GameObjectId other_id = add_object(objects);
  GameObject& subject = at(objects, subject_id);
  GameObject& other = at(objects, other_id);

  apply_reaction({effects, sounds, objects}, Reaction{animation()}, subject_id,
                 false);

  REQUIRE(subject.runtime.one_shot.has_value());
  CHECK_FALSE(subject.runtime.one_shot->preview);
  CHECK(subject.runtime.sprite_sheet_override->sprite == "run");
  CHECK_FALSE(other.runtime.one_shot.has_value());
  CHECK(effects == SceneEffects{});
  CHECK(sounds.pending().empty());

  apply_reaction({effects, sounds, objects}, Reaction{animation("still")},
                 other_id, true);
  REQUIRE(other.runtime.one_shot.has_value());
  CHECK(other.runtime.one_shot->preview);
}

TEST_CASE("a play animation reaction with no subject does nothing",
          "[oneshot][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;
  GameObjectManager objects;
  const GameObjectId id = add_object(objects);
  GameObject& object = at(objects, id);

  apply_reaction({effects, sounds, objects}, Reaction{animation()},
                 k_invalid_game_object_id, false);
  apply_reaction({effects, sounds, objects}, Reaction{animation()},
                 static_cast<GameObjectId>(id + 1000), false);

  CHECK_FALSE(object.runtime.one_shot.has_value());
  CHECK(effects == SceneEffects{});
}

TEST_CASE(
    "the play animation reaction is listed, labelled, and needs a subject",
    "[oneshot][reaction]") {
  CHECK(reaction_kind_id(Reaction{PlayAnimation{}}) == "play_animation");
  CHECK(reaction_label(Reaction{PlayAnimation{}}) == "Play animation");

  const std::optional<Reaction> made = make_default_reaction("play_animation");
  REQUIRE(made.has_value());
  CHECK(std::get<PlayAnimation>(*made) == PlayAnimation{});

  CHECK(reaction_needs_subject(Reaction{PlayAnimation{}}));
  CHECK_FALSE(reaction_needs_subject(Reaction{FlashScreen{}}));
  CHECK_FALSE(reaction_needs_subject(Reaction{PlaySound{}}));

  for (const ReactionKind& kind : reaction_kinds) {
    const std::optional<Reaction> reaction = make_default_reaction(kind.id);
    REQUIRE(reaction.has_value());
    CHECK(kind.needs_subject == reaction_needs_subject(*reaction));
  }
}

TEST_CASE("a new play animation names nothing and plays at the default speed",
          "[oneshot][reaction]") {
  const PlayAnimation fresh;

  CHECK(fresh.sheet.empty());
  CHECK(fresh.sprite.empty());
  CHECK(fresh.frames_per_second == k_default_frames_per_second);
  CHECK(clamp_animation(PlayAnimation{"a", "b", 0.0f}).frames_per_second ==
        k_min_frames_per_second);
}

TEST_CASE("the dispatcher hands each reaction its event's subject",
          "[oneshot][dispatch]") {
  EventBindingLibrary bindings;
  EventBinding* event = bindings.find_or_add_event("test.a");
  event->reactions.push_back(animation());
  event->reactions.push_back(FlashScreen{});
  bindings.find_or_add_state("test.s")->start.push_back(animation("still"));

  SceneEventQueue queue;
  queue.emit("test.a", static_cast<GameObjectId>(7));
  queue.emit("test.s", static_cast<GameObjectId>(9),
             SceneEventKind::StateStart);
  queue.emit("test.a");

  const std::vector<DispatchedReaction> dispatched =
      reactions_for_events(queue.pending(), bindings);

  REQUIRE(dispatched.size() == 5);
  CHECK(dispatched[0].subject == static_cast<GameObjectId>(7));
  CHECK(dispatched[1].subject == static_cast<GameObjectId>(7));
  CHECK(dispatched[2].subject == static_cast<GameObjectId>(9));
  CHECK(std::get<PlayAnimation>(dispatched[2].reaction).sprite == "still");
  CHECK(dispatched[3].subject == k_invalid_game_object_id);
  CHECK(dispatched[4].subject == k_invalid_game_object_id);
}
