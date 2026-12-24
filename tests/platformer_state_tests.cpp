#include <algorithm>
#include <array>
#include <string>
#include <string_view>

#include <SDL2/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include "prune/core/input.hpp"
#include "prune/scene/event_bindings.hpp"
#include "prune/scene/object_state.hpp"
#include "prune/scene/platformer/platformer_behaviour.hpp"
#include "prune/scene/platformer/platformer_factory.hpp"
#include "prune/scene/platformer/platformer_states.hpp"
#include "prune/scene/scene_camera.hpp"
#include "prune/scene/scene_state.hpp"
#include "prune/scene/sprite_sheet_layout.hpp"

namespace {

  using namespace prune;

  constexpr float k_tick = 1.0f / 60.0f;

  struct StateFixture {
    WorldState state;
    SceneCamera camera;
    PlatformerState platformer_state;
    PlatformerBehaviour behaviour;
    EventBindingLibrary bindings =
        platformer_factory::create_default_event_bindings();
    Input input;
    GameObjectId player_id = k_invalid_game_object_id;

    StateFixture() {
      state.objects.create_object(
          platformer_factory::create_platform(0.0f, 176.0f, 400, 16, "Floor"));

      GameObject player = platformer_factory::create_player();
      player.transform.x = 32.0f;
      player.transform.y = 160.0f;
      player_id = state.objects.create_object(player);
      platformer_state.player_id = player_id;
    }

    [[nodiscard]] GameObject& player() {
      return *state.objects.get_by_id(player_id);
    }

    void send(Uint32 type, SDL_Scancode scancode) {
      SDL_Event event{};
      event.type = type;
      event.key.keysym.scancode = scancode;
      input.process_event(event);
    }

    void press(SDL_Scancode scancode) { send(SDL_KEYDOWN, scancode); }
    void release(SDL_Scancode scancode) { send(SDL_KEYUP, scancode); }

    void tick(int count = 1) {
      for (int i = 0; i < count; ++i) {
        behaviour.update(state, camera, platformer_state, k_tick, input, true);

        if (!state.paused) {
          apply_state_sprites(state.objects, bindings);
        }

        input.consume_fixed_update_presses();
      }
    }

    void settle() { tick(20); }

    [[nodiscard]] const SpriteSheetVisual* shown() {
      return player().active_sprite_sheet();
    }

    [[nodiscard]] std::string shown_sprite() {
      const SpriteSheetVisual* visual = shown();
      return visual != nullptr ? visual->sprite : std::string("<none>");
    }
  };

  [[nodiscard]] StateBinding& binding_for(EventBindingLibrary& bindings,
                                          std::string_view state) {
    StateBinding* binding = bindings.find_state(state);
    REQUIRE(binding != nullptr);
    return *binding;
  }

} // namespace

TEST_CASE("the player state follows contact with the ground and movement",
          "[platformer][state]") {
  struct Row {
    bool grounded;
    float velocity_x;
    float velocity_y;
    std::string_view expected;
  };

  constexpr std::array<Row, 13> table{{
      {true, 0.0f, 0.0f, platformer_states::idle},
      {true, 0.5f, 0.0f, platformer_states::idle},
      {true, -0.5f, 0.0f, platformer_states::idle},
      {true, 1.0f, 0.0f, platformer_states::idle},
      {true, 1.5f, 0.0f, platformer_states::running},
      {true, 118.0f, 0.0f, platformer_states::running},
      {true, -118.0f, 0.0f, platformer_states::running},
      {false, 0.0f, -120.0f, platformer_states::jumping},
      {false, 118.0f, -1.0f, platformer_states::jumping},
      {false, 0.0f, 0.0f, platformer_states::falling},
      {false, 0.0f, 200.0f, platformer_states::falling},
      {false, -118.0f, 200.0f, platformer_states::falling},
      {true, 0.0f, 200.0f, platformer_states::idle},
  }};

  for (const Row& row : table) {
    INFO("grounded " << row.grounded << ", velocity " << row.velocity_x << ", "
                     << row.velocity_y);
    CHECK(platformer_states::player_state(
              row.grounded, {row.velocity_x, row.velocity_y}) == row.expected);
  }
}

TEST_CASE("every state the platformer can be in has a descriptor",
          "[platformer][state]") {
  const auto& descriptors = platformer_states::descriptors;

  const auto described = [&](std::string_view id) {
    return std::ranges::find(descriptors, id, &StateDescriptor::id) !=
           descriptors.end();
  };

  CHECK(described(platformer_states::idle));
  CHECK(described(platformer_states::running));
  CHECK(described(platformer_states::jumping));
  CHECK(described(platformer_states::falling));

  for (const StateDescriptor& descriptor : descriptors) {
    CHECK(descriptor.owner == platformer_ids::player_concept);
    CHECK_FALSE(descriptor.label.empty());
    CHECK(is_valid_binding_id(descriptor.id));
    CHECK(std::ranges::count(descriptors, descriptor.id,
                             &StateDescriptor::id) == 1);
  }

  CHECK(descriptors[0].label == "Idle");
  CHECK(descriptors[1].label == "Running");
  CHECK(descriptors[2].label == "Jumping");
  CHECK(descriptors[3].label == "Falling");
}

TEST_CASE("the first state an object reports is recorded silently",
          "[state][report]") {
  ObjectRuntimeState runtime;
  REQUIRE(runtime.state.empty());

  CHECK_FALSE(report_state(runtime, "a"));
  CHECK(runtime.state == "a");
}

TEST_CASE("a change of state is seen and the same state is not",
          "[state][report]") {
  ObjectRuntimeState runtime;
  static_cast<void>(report_state(runtime, "a"));

  CHECK_FALSE(report_state(runtime, "a"));
  CHECK(report_state(runtime, "b"));
  CHECK(runtime.state == "b");
  CHECK_FALSE(report_state(runtime, "b"));
  CHECK(report_state(runtime, "a"));
  CHECK(runtime.state == "a");
}

TEST_CASE("starting the runtime again makes the next report silent",
          "[state][report]") {
  ObjectRuntimeState runtime;
  static_cast<void>(report_state(runtime, "a"));
  REQUIRE(report_state(runtime, "b"));

  runtime = {};
  CHECK(runtime.state.empty());
  CHECK_FALSE(report_state(runtime, "b"));
  CHECK(report_state(runtime, "a"));
}

TEST_CASE("a state sprite without a sheet or sprite has no visual",
          "[state][binding]") {
  StateSprite sprite;
  CHECK(sprite.empty());
  CHECK_FALSE(state_sprite_visual(sprite).has_value());

  sprite.sheet = "kenney";
  CHECK(sprite.empty());
  CHECK_FALSE(state_sprite_visual(sprite).has_value());

  sprite.sheet.clear();
  sprite.sprite = "run";
  CHECK_FALSE(state_sprite_visual(sprite).has_value());

  sprite.sheet = "kenney";
  sprite.frames_per_second = 12.0f;
  sprite.loop = false;

  const std::optional<SpriteSheetVisual> visual = state_sprite_visual(sprite);
  REQUIRE(visual.has_value());
  CHECK(visual->sheet == "kenney");
  CHECK(visual->sprite == "run");
  CHECK(visual->frames_per_second == 12.0f);
  CHECK_FALSE(visual->loop);
  CHECK_FALSE(visual->flip_x);
}

TEST_CASE("the default platformer bindings cover every state with a drawable "
          "sprite",
          "[platformer][state][binding]") {
  const SpriteSheetLibrary library =
      platformer_factory::create_default_sprite_sheets();
  const EventBindingLibrary bindings =
      platformer_factory::create_default_event_bindings();

  REQUIRE(bindings.states.size() == platformer_states::descriptors.size());

  for (const StateDescriptor& descriptor : platformer_states::descriptors) {
    const StateBinding* binding = bindings.find_state(descriptor.id);
    REQUIRE(binding != nullptr);

    const std::optional<SpriteSheetVisual> visual =
        state_sprite_visual(binding->sprite);
    REQUIRE(visual.has_value());

    const SpriteSheet* sheet = library.find_sheet(visual->sheet);
    REQUIRE(sheet != nullptr);
    const SheetSprite* sprite = sheet->find_sprite(visual->sprite);
    REQUIRE(sprite != nullptr);

    const std::optional<int> count = sprite_frame_count(*sheet, *sprite);
    REQUIRE(count.has_value());

    for (int frame = 0; frame < *count; ++frame) {
      CHECK(resolve_sprite_sheet_frame(library, *visual, frame).has_value());
    }
  }

  CHECK(bindings.find_state(platformer_states::running)
            ->sprite.frames_per_second == 12.0f);
}

TEST_CASE("a state sprite says whether it can be drawn", "[state][binding]") {
  SpriteSheetLibrary library =
      platformer_factory::create_default_sprite_sheets();
  const StateSprite idle = platformer_factory::create_default_event_bindings()
                               .find_state(platformer_states::idle)
                               ->sprite;

  CHECK(state_sprite_status(&library, idle) == StateSpriteStatus::Ready);

  StateSprite sprite;
  CHECK(state_sprite_status(&library, sprite) == StateSpriteStatus::Unset);
  CHECK(state_sprite_status(nullptr, sprite) == StateSpriteStatus::Unset);

  sprite.sheet = idle.sheet;
  CHECK(state_sprite_status(&library, sprite) ==
        StateSpriteStatus::NeedsSprite);

  sprite.sprite = "missing";
  CHECK(state_sprite_status(&library, sprite) ==
        StateSpriteStatus::NotInSheets);
  CHECK(state_sprite_status(nullptr, idle) == StateSpriteStatus::NotInSheets);

  sprite = idle;
  sprite.sheet = "missing";
  CHECK(state_sprite_status(&library, sprite) ==
        StateSpriteStatus::NotInSheets);
}

TEST_CASE("a state sprite that has no drawable cell is reported",
          "[state][binding]") {
  SpriteSheetLibrary library =
      platformer_factory::create_default_sprite_sheets();
  const StateSprite idle = platformer_factory::create_default_event_bindings()
                               .find_state(platformer_states::idle)
                               ->sprite;

  REQUIRE(state_sprite_status(&library, idle) == StateSpriteStatus::Ready);
  REQUIRE_FALSE(library.sheets.empty());

  SpriteSheet& sheet = library.sheets.front();

  sheet.width -= 1;
  CHECK(state_sprite_status(&library, idle) ==
        StateSpriteStatus::NoDrawableCell);

  sheet.width += 1;
  REQUIRE(state_sprite_status(&library, idle) == StateSpriteStatus::Ready);

  REQUIRE_FALSE(sheet.sprites.empty());
  sheet.sprites.front().end_col = sheet.cells_x + 1;
  CHECK(state_sprite_status(&library, idle) ==
        StateSpriteStatus::NoDrawableCell);
}

TEST_CASE("the default player looks like its idle sprite while editing",
          "[platformer][state][binding]") {
  const GameObject player = platformer_factory::create_player();
  const SpriteSheetLibrary library =
      platformer_factory::create_default_sprite_sheets();
  const StateSprite idle = platformer_factory::create_default_event_bindings()
                               .find_state(platformer_states::idle)
                               ->sprite;

  REQUIRE(player.render.type == RenderType::SpriteSheet);
  CHECK(player.render.sprite_sheet.sheet == idle.sheet);
  CHECK(player.render.sprite_sheet.sprite == idle.sprite);
  CHECK(resolve_sprite_sheet_frame(library, player.render.sprite_sheet, 0)
            .has_value());
}

TEST_CASE("a binding library finds, adds and limits its states",
          "[state][binding]") {
  EventBindingLibrary library;
  CHECK(library.empty());
  CHECK(library.find_state("a") == nullptr);

  StateBinding* added = library.find_or_add_state("a");
  REQUIRE(added != nullptr);
  CHECK(added->id == "a");
  CHECK(added->sprite == StateSprite{});
  CHECK(library.states.size() == 1);

  added->sprite.sheet = "kenney";
  CHECK(library.find_or_add_state("a")->sprite.sheet == "kenney");
  CHECK(library.states.size() == 1);

  while (library.states.size() < k_max_state_bindings) {
    REQUIRE(library.find_or_add_state(
                "state " + std::to_string(library.states.size())) != nullptr);
  }

  CHECK(library.find_or_add_state("one too many") == nullptr);
  CHECK(library.find_or_add_state("a") != nullptr);
  CHECK(library.states.size() == k_max_state_bindings);
}

TEST_CASE("binding ids must be short single-line text", "[state][binding]") {
  CHECK(is_valid_binding_id("platformer.player.movement.idle"));
  CHECK_FALSE(is_valid_binding_id(""));
  CHECK_FALSE(is_valid_binding_id("two\nlines"));
  CHECK_FALSE(is_valid_binding_id(std::string("nul\0byte", 8)));
  CHECK(is_valid_binding_id(std::string(k_max_event_id_length, 'a')));
  CHECK_FALSE(is_valid_binding_id(std::string(k_max_event_id_length + 1, 'a')));
}

TEST_CASE("an object plays the sprite bound to its state",
          "[state][binding][apply]") {
  EventBindingLibrary bindings =
      platformer_factory::create_default_event_bindings();
  GameObject object = platformer_factory::create_player();

  apply_state_sprite(object, bindings);
  CHECK_FALSE(object.runtime.sprite_sheet_override.has_value());

  static_cast<void>(report_state(object.runtime, platformer_states::running));
  apply_state_sprite(object, bindings);
  REQUIRE(object.runtime.sprite_sheet_override.has_value());
  CHECK(object.runtime.sprite_sheet_override->sprite == "creature-run");
  CHECK(object.runtime.sprite_sheet_override->frames_per_second == 12.0f);

  static_cast<void>(report_state(object.runtime, platformer_states::jumping));
  apply_state_sprite(object, bindings);
  REQUIRE(object.runtime.sprite_sheet_override.has_value());
  CHECK(object.runtime.sprite_sheet_override->sprite == "creature-jump");
}

TEST_CASE("a state with no binding or an empty one leaves the object's own "
          "look",
          "[state][binding][apply]") {
  EventBindingLibrary bindings =
      platformer_factory::create_default_event_bindings();
  GameObject object = platformer_factory::create_player();

  static_cast<void>(report_state(object.runtime, platformer_states::idle));
  apply_state_sprite(object, bindings);
  REQUIRE(object.runtime.sprite_sheet_override.has_value());

  binding_for(bindings, platformer_states::idle).sprite = {};
  apply_state_sprite(object, bindings);
  CHECK_FALSE(object.runtime.sprite_sheet_override.has_value());
  CHECK(object.active_sprite_sheet() == &object.render.sprite_sheet);

  static_cast<void>(report_state(object.runtime, "unbound.state"));
  apply_state_sprite(object, bindings);
  CHECK_FALSE(object.runtime.sprite_sheet_override.has_value());
}

TEST_CASE("an object that never reported a state is left alone",
          "[state][binding][apply]") {
  const EventBindingLibrary bindings =
      platformer_factory::create_default_event_bindings();
  GameObject object = platformer_factory::create_player();

  SpriteSheetVisual own;
  own.sheet = "own";
  own.sprite = "look";
  object.runtime.sprite_sheet_override = own;

  apply_state_sprite(object, bindings);
  CHECK(object.runtime.sprite_sheet_override == own);
}

TEST_CASE("changing sprite restarts the frames, keeping it does not",
          "[state][binding][apply]") {
  EventBindingLibrary bindings =
      platformer_factory::create_default_event_bindings();
  GameObject object = platformer_factory::create_player();

  static_cast<void>(report_state(object.runtime, platformer_states::running));
  apply_state_sprite(object, bindings);

  object.runtime.frame = 4;
  object.runtime.frame_elapsed = 0.04f;
  apply_state_sprite(object, bindings);
  CHECK(object.runtime.frame == 4);
  CHECK(object.runtime.frame_elapsed == 0.04f);

  static_cast<void>(report_state(object.runtime, platformer_states::jumping));
  apply_state_sprite(object, bindings);
  CHECK(object.runtime.frame == 0);
  CHECK(object.runtime.frame_elapsed == 0.0f);
}

TEST_CASE("two states sharing a sprite do not restart it",
          "[state][binding][apply]") {
  EventBindingLibrary bindings =
      platformer_factory::create_default_event_bindings();
  binding_for(bindings, platformer_states::idle).sprite =
      binding_for(bindings, platformer_states::running).sprite;

  GameObject object = platformer_factory::create_player();
  static_cast<void>(report_state(object.runtime, platformer_states::idle));
  apply_state_sprite(object, bindings);
  object.runtime.frame = 2;

  static_cast<void>(report_state(object.runtime, platformer_states::running));
  apply_state_sprite(object, bindings);

  REQUIRE(object.runtime.sprite_sheet_override.has_value());
  CHECK(object.runtime.sprite_sheet_override->sprite == "creature-run");
  CHECK(object.runtime.frame == 2);
}

TEST_CASE("several objects each play their own state",
          "[state][binding][apply]") {
  const EventBindingLibrary bindings =
      platformer_factory::create_default_event_bindings();

  GameObjectManager objects;
  const GameObjectId running = objects.create_object(GameObject{});
  const GameObjectId idle = objects.create_object(GameObject{});
  const GameObjectId stateless = objects.create_object(GameObject{});

  static_cast<void>(report_state(objects.get_by_id(running)->runtime,
                                 platformer_states::running));
  static_cast<void>(
      report_state(objects.get_by_id(idle)->runtime, platformer_states::idle));

  apply_state_sprites(objects, bindings);

  CHECK(objects.get_by_id(running)->runtime.sprite_sheet_override->sprite ==
        "creature-run");
  CHECK(objects.get_by_id(idle)->runtime.sprite_sheet_override->sprite ==
        "creature-idle");
  CHECK_FALSE(
      objects.get_by_id(stateless)->runtime.sprite_sheet_override.has_value());
}

TEST_CASE("the player plays the falling sprite in the air and the idle sprite "
          "on the ground",
          "[platformer][state]") {
  StateFixture fixture;
  fixture.player().transform.y = 100.0f;

  fixture.tick();
  CHECK(fixture.player().runtime.state == platformer_states::falling);
  CHECK(fixture.shown_sprite() == "creature-fall");

  fixture.settle();
  fixture.tick(60);
  REQUIRE(fixture.platformer_state.runtime.player_grounded);
  CHECK(fixture.player().runtime.state == platformer_states::idle);
  CHECK(fixture.shown_sprite() == "creature-idle");
}

TEST_CASE("the player plays the running sprite while moving",
          "[platformer][state]") {
  StateFixture fixture;
  fixture.settle();
  REQUIRE(fixture.shown_sprite() == "creature-idle");

  fixture.press(SDL_SCANCODE_D);
  fixture.tick();
  CHECK(fixture.player().runtime.state == platformer_states::running);
  CHECK(fixture.shown_sprite() == "creature-run");
  REQUIRE(fixture.shown() != nullptr);
  CHECK(fixture.shown()->frames_per_second == 12.0f);

  fixture.release(SDL_SCANCODE_D);
  fixture.tick();
  CHECK(fixture.player().runtime.state == platformer_states::idle);
  CHECK(fixture.shown_sprite() == "creature-idle");
}

TEST_CASE("the player plays the jumping sprite while rising",
          "[platformer][state]") {
  StateFixture fixture;
  fixture.settle();
  REQUIRE(fixture.platformer_state.runtime.player_grounded);

  fixture.press(SDL_SCANCODE_SPACE);
  fixture.tick();
  REQUIRE(fixture.player().runtime.velocity.y < 0.0f);
  CHECK(fixture.player().runtime.state == platformer_states::jumping);
  CHECK(fixture.shown_sprite() == "creature-jump");

  fixture.tick(60);
  CHECK(fixture.shown_sprite() != "creature-jump");
}

TEST_CASE("the player faces the way it last moved", "[platformer][state]") {
  StateFixture fixture;
  fixture.settle();
  CHECK_FALSE(fixture.player().runtime.flip_x);

  fixture.press(SDL_SCANCODE_A);
  fixture.tick();
  CHECK(fixture.player().runtime.flip_x);

  fixture.release(SDL_SCANCODE_A);
  fixture.tick(5);
  CHECK(fixture.player().runtime.flip_x);

  fixture.press(SDL_SCANCODE_D);
  fixture.tick();
  CHECK_FALSE(fixture.player().runtime.flip_x);
}

TEST_CASE("running left changes only runtime state, never the authored look",
          "[platformer][state]") {
  StateFixture fixture;
  fixture.player().transform.x = 300.0f;
  fixture.player().render.sprite_sheet.flip_x = false;
  const RenderData authored = fixture.player().render;
  const GameObject before = fixture.player();

  fixture.settle();
  fixture.press(SDL_SCANCODE_A);
  fixture.tick(30);

  REQUIRE(fixture.player().runtime.flip_x);
  REQUIRE(fixture.shown_sprite() == "creature-run");

  const RenderData& after = fixture.player().render;
  CHECK(after.type == authored.type);
  CHECK(after.sprite_sheet == authored.sprite_sheet);
  CHECK_FALSE(after.sprite_sheet.flip_x);
  CHECK(after.sprite.sprite_key == authored.sprite.sprite_key);
  CHECK(fixture.player().size.width == before.size.width);
}

TEST_CASE("an empty binding keeps the player object's own look",
          "[platformer][state]") {
  StateFixture fixture;
  binding_for(fixture.bindings, platformer_states::running).sprite = {};
  fixture.settle();

  fixture.press(SDL_SCANCODE_D);
  fixture.tick();

  CHECK(fixture.player().runtime.state == platformer_states::running);
  CHECK_FALSE(fixture.player().runtime.sprite_sheet_override.has_value());
  REQUIRE(fixture.shown() != nullptr);
  CHECK(fixture.shown() == &fixture.player().render.sprite_sheet);
}

TEST_CASE("a player in a scene with no bindings keeps its own look",
          "[platformer][state]") {
  StateFixture fixture;
  fixture.bindings = {};

  fixture.settle();
  fixture.press(SDL_SCANCODE_D);
  fixture.tick(10);

  CHECK(fixture.player().runtime.state == platformer_states::running);
  CHECK_FALSE(fixture.player().runtime.sprite_sheet_override.has_value());
}

TEST_CASE("changing state restarts the frames, staying in a state does not",
          "[platformer][state]") {
  StateFixture fixture;
  fixture.settle();

  fixture.player().runtime.frame = 3;
  fixture.player().runtime.frame_elapsed = 0.04f;
  fixture.press(SDL_SCANCODE_D);
  fixture.tick();
  REQUIRE(fixture.shown_sprite() == "creature-run");
  CHECK(fixture.player().runtime.frame == 0);
  CHECK(fixture.player().runtime.frame_elapsed == 0.0f);

  fixture.player().runtime.frame = 4;
  fixture.tick(3);
  CHECK(fixture.shown_sprite() == "creature-run");
  CHECK(fixture.player().runtime.frame == 4);
}

TEST_CASE("resetting the player faces it right again", "[platformer][state]") {
  StateFixture fixture;
  fixture.settle();
  fixture.press(SDL_SCANCODE_A);
  fixture.tick(5);
  REQUIRE(fixture.player().runtime.flip_x);

  fixture.behaviour.reset_player(fixture.state, fixture.platformer_state);

  CHECK(fixture.player().runtime.facing == Direction::Right);
  CHECK_FALSE(fixture.player().runtime.flip_x);
}

TEST_CASE("a paused platformer keeps its state and appearance",
          "[platformer][state]") {
  StateFixture fixture;
  fixture.settle();
  REQUIRE(fixture.shown_sprite() == "creature-idle");

  fixture.state.paused = true;
  fixture.press(SDL_SCANCODE_D);
  fixture.tick(10);

  CHECK(fixture.player().runtime.state == platformer_states::idle);
  CHECK(fixture.shown_sprite() == "creature-idle");
  CHECK_FALSE(fixture.player().runtime.flip_x);
}
