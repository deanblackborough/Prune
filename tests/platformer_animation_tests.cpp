#include <limits>
#include <string>

#include <SDL2/SDL.h>
#include <catch2/catch_test_macros.hpp>
#include <yaml-cpp/yaml.h>

#include "prune/core/input.hpp"
#include "prune/scene/platformer/platformer_animation.hpp"
#include "prune/scene/platformer/platformer_behaviour.hpp"
#include "prune/scene/platformer/platformer_factory.hpp"
#include "prune/scene/platformer/platformer_serializer.hpp"
#include "prune/scene/scene_camera.hpp"
#include "prune/scene/scene_state.hpp"
#include "prune/scene/sprite_sheet_layout.hpp"

namespace {

  using namespace prune;

  constexpr float k_tick = 1.0f / 60.0f;

  struct AnimationFixture {
    WorldState state;
    SceneCamera camera;
    PlatformerState platformer_state;
    PlatformerBehaviour behaviour;
    Input input;
    GameObjectId player_id = k_invalid_game_object_id;

    AnimationFixture() {
      platformer_state.settings.animations =
          platformer_factory::create_default_animations();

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

} // namespace

TEST_CASE("the animation state follows contact with the ground and movement",
          "[platformer][animation]") {
  CHECK(platformer_animation_state(true, {0.0f, 0.0f}) ==
        PlatformerAnimationState::Idle);
  CHECK(platformer_animation_state(true, {118.0f, 0.0f}) ==
        PlatformerAnimationState::Run);
  CHECK(platformer_animation_state(true, {-118.0f, 0.0f}) ==
        PlatformerAnimationState::Run);
  CHECK(platformer_animation_state(true, {0.5f, 0.0f}) ==
        PlatformerAnimationState::Idle);

  CHECK(platformer_animation_state(false, {0.0f, -120.0f}) ==
        PlatformerAnimationState::Jump);
  CHECK(platformer_animation_state(false, {118.0f, -1.0f}) ==
        PlatformerAnimationState::Jump);
  CHECK(platformer_animation_state(false, {0.0f, 0.0f}) ==
        PlatformerAnimationState::Fall);
  CHECK(platformer_animation_state(false, {0.0f, 200.0f}) ==
        PlatformerAnimationState::Fall);
  CHECK(platformer_animation_state(false, {-118.0f, 200.0f}) ==
        PlatformerAnimationState::Fall);
}

TEST_CASE("a state picks its own slot and name", "[platformer][animation]") {
  PlatformerAnimations animations;
  animations.idle.sprite = "a";
  animations.run.sprite = "b";
  animations.jump.sprite = "c";
  animations.fall.sprite = "d";

  CHECK(animation_slot(animations, PlatformerAnimationState::Idle).sprite ==
        "a");
  CHECK(animation_slot(animations, PlatformerAnimationState::Run).sprite ==
        "b");
  CHECK(animation_slot(animations, PlatformerAnimationState::Jump).sprite ==
        "c");
  CHECK(animation_slot(animations, PlatformerAnimationState::Fall).sprite ==
        "d");

  animation_slot(animations, PlatformerAnimationState::Run).sprite = "changed";
  CHECK(animations.run.sprite == "changed");

  CHECK(platformer_animation_state_name(PlatformerAnimationState::Idle) ==
        "idle");
  CHECK(platformer_animation_state_name(PlatformerAnimationState::Run) ==
        "run");
  CHECK(platformer_animation_state_name(PlatformerAnimationState::Jump) ==
        "jump");
  CHECK(platformer_animation_state_name(PlatformerAnimationState::Fall) ==
        "fall");
}

TEST_CASE("a slot without a sheet or sprite has no visual",
          "[platformer][animation]") {
  PlatformerAnimationSlot slot;
  CHECK(slot.empty());
  CHECK_FALSE(animation_visual(slot).has_value());

  slot.sheet = "kenney";
  CHECK(slot.empty());
  CHECK_FALSE(animation_visual(slot).has_value());

  slot.sheet.clear();
  slot.sprite = "run";
  CHECK_FALSE(animation_visual(slot).has_value());

  slot.sheet = "kenney";
  slot.frames_per_second = 12.0f;
  slot.loop = false;

  const std::optional<SpriteSheetVisual> visual = animation_visual(slot);
  REQUIRE(visual.has_value());
  CHECK(visual->sheet == "kenney");
  CHECK(visual->sprite == "run");
  CHECK(visual->frames_per_second == 12.0f);
  CHECK_FALSE(visual->loop);
  CHECK_FALSE(visual->flip_x);
}

TEST_CASE("the default animations all point at drawable cells",
          "[platformer][animation]") {
  const SpriteSheetLibrary library =
      platformer_factory::create_default_sprite_sheets();
  const PlatformerAnimations animations =
      platformer_factory::create_default_animations();

  for (const PlatformerAnimationState state : k_platformer_animation_states) {
    const std::optional<SpriteSheetVisual> visual =
        animation_visual(animation_slot(animations, state));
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

  CHECK(sprite_frame_count(
            *library.find_sheet("kenney"),
            *library.find_sheet("kenney")->find_sprite("creature-run")) == 6);
}

TEST_CASE("a slot says whether it can be drawn", "[platformer][animation]") {
  SpriteSheetLibrary library =
      platformer_factory::create_default_sprite_sheets();
  const PlatformerAnimationSlot idle =
      platformer_factory::create_default_animations().idle;

  CHECK(animation_slot_status(&library, idle) == PlatformerSlotStatus::Ready);

  PlatformerAnimationSlot slot;
  CHECK(animation_slot_status(&library, slot) == PlatformerSlotStatus::Unset);
  CHECK(animation_slot_status(nullptr, slot) == PlatformerSlotStatus::Unset);

  slot.sheet = idle.sheet;
  CHECK(animation_slot_status(&library, slot) ==
        PlatformerSlotStatus::NeedsSprite);

  slot.sprite = "missing";
  CHECK(animation_slot_status(&library, slot) ==
        PlatformerSlotStatus::NotInSheets);
  CHECK(animation_slot_status(nullptr, idle) ==
        PlatformerSlotStatus::NotInSheets);

  slot = idle;
  slot.sheet = "missing";
  CHECK(animation_slot_status(&library, slot) ==
        PlatformerSlotStatus::NotInSheets);
}

TEST_CASE("a slot that has no drawable cell is reported",
          "[platformer][animation]") {
  SpriteSheetLibrary library =
      platformer_factory::create_default_sprite_sheets();
  const PlatformerAnimationSlot idle =
      platformer_factory::create_default_animations().idle;

  REQUIRE(animation_slot_status(&library, idle) == PlatformerSlotStatus::Ready);
  REQUIRE_FALSE(library.sheets.empty());

  SpriteSheet& sheet = library.sheets.front();

  sheet.width -= 1;
  CHECK(animation_slot_status(&library, idle) ==
        PlatformerSlotStatus::NoDrawableCell);

  sheet.width += 1;
  REQUIRE(animation_slot_status(&library, idle) == PlatformerSlotStatus::Ready);

  REQUIRE_FALSE(sheet.sprites.empty());
  sheet.sprites.front().end_col = sheet.cells_x + 1;
  CHECK(animation_slot_status(&library, idle) ==
        PlatformerSlotStatus::NoDrawableCell);
}

TEST_CASE("the default player looks like its idle sprite while editing",
          "[platformer][animation]") {
  const GameObject player = platformer_factory::create_player();
  const SpriteSheetLibrary library =
      platformer_factory::create_default_sprite_sheets();

  REQUIRE(player.render.type == RenderType::SpriteSheet);
  CHECK(player.render.sprite_sheet.sheet ==
        platformer_factory::create_default_animations().idle.sheet);
  CHECK(player.render.sprite_sheet.sprite ==
        platformer_factory::create_default_animations().idle.sprite);
  CHECK(resolve_sprite_sheet_frame(library, player.render.sprite_sheet, 0)
            .has_value());
}

TEST_CASE("platformer animation slots round trip through the settings node",
          "[platformer][animation][serializer]") {
  PlatformerSettings settings;
  settings.animations = platformer_factory::create_default_animations();
  settings.animations.run.frames_per_second = 24.5f;
  settings.animations.run.loop = false;
  settings.animations.fall = {};

  YAML::Node node;
  PlatformerSerializer::save_settings_to_node(settings, node);

  const YAML::Node animations = node["animations"];
  REQUIRE(animations.IsMap());
  CHECK(animations["run"]["sheet"].as<std::string>() == "kenney");
  CHECK(animations["run"]["sprite"].as<std::string>() == "creature-run");
  CHECK(animations["run"]["frames_per_second"].as<float>() == 24.5f);
  CHECK_FALSE(animations["run"]["loop"].as<bool>());
  CHECK(animations["fall"]["sheet"].as<std::string>().empty());

  PlatformerSettings loaded;
  std::string error;
  REQUIRE(PlatformerSerializer::load_settings_from_node(node, loaded, error));
  CHECK(loaded == settings);
}

TEST_CASE("a platformer file without animations loads with empty slots",
          "[platformer][animation][serializer]") {
  PlatformerSettings settings;
  settings.animations = platformer_factory::create_default_animations();

  YAML::Node node;
  PlatformerSerializer::save_settings_to_node(settings, node);
  node.remove("animations");

  PlatformerSettings loaded;
  loaded.animations = platformer_factory::create_default_animations();

  std::string error;
  REQUIRE(PlatformerSerializer::load_settings_from_node(node, loaded, error));
  CHECK(loaded.animations == PlatformerAnimations{});
}

TEST_CASE("a slot with missing keys loads the defaults for them",
          "[platformer][animation][serializer]") {
  PlatformerSettings settings;
  YAML::Node node;
  PlatformerSerializer::save_settings_to_node(settings, node);
  node["animations"] =
      YAML::Load("{run: {sheet: kenney, sprite: creature-run}}");

  PlatformerSettings loaded;
  std::string error;
  REQUIRE(PlatformerSerializer::load_settings_from_node(node, loaded, error));
  CHECK(loaded.animations.run.sheet == "kenney");
  CHECK(loaded.animations.run.sprite == "creature-run");
  CHECK(loaded.animations.run.frames_per_second == k_default_frames_per_second);
  CHECK(loaded.animations.run.loop);
  CHECK(loaded.animations.idle.empty());
}

TEST_CASE("slot speed is clamped on load",
          "[platformer][animation][serializer]") {
  const auto load_speed = [](const char* value) {
    PlatformerSettings settings;
    YAML::Node node;
    PlatformerSerializer::save_settings_to_node(settings, node);
    node["animations"]["run"]["frames_per_second"] = std::string(value);

    PlatformerSettings loaded;
    std::string error;
    REQUIRE(PlatformerSerializer::load_settings_from_node(node, loaded, error));
    return loaded.animations.run.frames_per_second;
  };

  CHECK(load_speed("1000") == k_max_frames_per_second);
  CHECK(load_speed("0") == k_min_frames_per_second);
  CHECK(load_speed("-3") == k_min_frames_per_second);
  CHECK(load_speed("16") == 16.0f);
}

TEST_CASE("invalid platformer animation data fails to load",
          "[platformer][animation][serializer]") {
  const auto load_with = [](auto&& edit, std::string& error) {
    PlatformerSettings settings;
    settings.animations = platformer_factory::create_default_animations();

    YAML::Node node;
    PlatformerSerializer::save_settings_to_node(settings, node);
    edit(node);

    PlatformerSettings loaded;
    loaded.animations.idle.sheet = "untouched";
    const bool ok =
        PlatformerSerializer::load_settings_from_node(node, loaded, error);

    if (!ok) {
      CHECK(loaded.animations.idle.sheet == "untouched");
    }

    return ok;
  };

  std::string error;

  CHECK_FALSE(load_with(
      [](YAML::Node& node) { node["animations"] = std::string("nope"); },
      error));
  CHECK(error.find("platformer.animations") != std::string::npos);

  CHECK_FALSE(load_with(
      [](YAML::Node& node) { node["animations"]["run"] = std::string("nope"); },
      error));
  CHECK(error.find("platformer.animations.run") != std::string::npos);

  CHECK_FALSE(load_with(
      [](YAML::Node& node) {
        node["animations"]["jump"]["sheet"] = std::string("two\nlines");
      },
      error));
  CHECK(error.find("platformer.animations.jump.sheet") != std::string::npos);

  CHECK_FALSE(load_with(
      [](YAML::Node& node) {
        node["animations"]["fall"]["sprite"] =
            std::string(k_max_sheet_name_length + 1, 'a');
      },
      error));
  CHECK(error.find("platformer.animations.fall.sprite") != std::string::npos);

  CHECK_FALSE(load_with(
      [](YAML::Node& node) {
        node["animations"]["idle"]["frames_per_second"] = std::string(".nan");
      },
      error));
  CHECK(error.find("platformer.animations.idle.frames_per_second") !=
        std::string::npos);

  CHECK_FALSE(load_with(
      [](YAML::Node& node) {
        node["animations"]["run"]["frames_per_second"] = std::string(".inf");
      },
      error));
}

TEST_CASE("the player plays the fall slot in the air and the idle slot on the "
          "ground",
          "[platformer][animation]") {
  AnimationFixture fixture;
  fixture.player().transform.y = 100.0f;

  fixture.tick();
  CHECK(fixture.shown_sprite() == "creature-fall");

  fixture.settle();
  fixture.tick(60);
  REQUIRE(fixture.platformer_state.runtime.player_grounded);
  CHECK(fixture.shown_sprite() == "creature-idle");
}

TEST_CASE("the player plays the run slot while moving",
          "[platformer][animation]") {
  AnimationFixture fixture;
  fixture.settle();
  REQUIRE(fixture.shown_sprite() == "creature-idle");

  fixture.press(SDL_SCANCODE_D);
  fixture.tick();
  CHECK(fixture.shown_sprite() == "creature-run");
  REQUIRE(fixture.shown() != nullptr);
  CHECK(fixture.shown()->frames_per_second == 12.0f);

  fixture.release(SDL_SCANCODE_D);
  fixture.tick();
  CHECK(fixture.shown_sprite() == "creature-idle");
}

TEST_CASE("the player plays the jump slot while rising",
          "[platformer][animation]") {
  AnimationFixture fixture;
  fixture.settle();
  REQUIRE(fixture.platformer_state.runtime.player_grounded);

  fixture.press(SDL_SCANCODE_SPACE);
  fixture.tick();
  REQUIRE(fixture.player().runtime.velocity.y < 0.0f);
  CHECK(fixture.shown_sprite() == "creature-jump");

  fixture.tick(60);
  CHECK(fixture.shown_sprite() != "creature-jump");
}

TEST_CASE("the player faces the way it last moved", "[platformer][animation]") {
  AnimationFixture fixture;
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
          "[platformer][animation]") {
  AnimationFixture fixture;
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

TEST_CASE("an empty slot keeps the player object's own look",
          "[platformer][animation]") {
  AnimationFixture fixture;
  fixture.platformer_state.settings.animations.run = {};
  fixture.settle();

  fixture.press(SDL_SCANCODE_D);
  fixture.tick();

  CHECK_FALSE(fixture.player().runtime.sprite_sheet_override.has_value());
  REQUIRE(fixture.shown() != nullptr);
  CHECK(fixture.shown() == &fixture.player().render.sprite_sheet);
}

TEST_CASE("changing state restarts the frames, staying in a state does not",
          "[platformer][animation]") {
  AnimationFixture fixture;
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

TEST_CASE("two states sharing a sprite do not restart it",
          "[platformer][animation]") {
  AnimationFixture fixture;
  fixture.platformer_state.settings.animations.idle =
      fixture.platformer_state.settings.animations.run;
  fixture.settle();
  REQUIRE(fixture.shown_sprite() == "creature-run");

  fixture.player().runtime.frame = 2;
  fixture.press(SDL_SCANCODE_D);
  fixture.tick();

  CHECK(fixture.shown_sprite() == "creature-run");
  CHECK(fixture.player().runtime.frame == 2);
}

TEST_CASE("resetting the player faces it right again",
          "[platformer][animation]") {
  AnimationFixture fixture;
  fixture.settle();
  fixture.press(SDL_SCANCODE_A);
  fixture.tick(5);
  REQUIRE(fixture.player().runtime.flip_x);

  fixture.behaviour.reset_player(fixture.state, fixture.platformer_state);

  CHECK(fixture.player().runtime.facing == Direction::Right);
  CHECK_FALSE(fixture.player().runtime.flip_x);
}

TEST_CASE("a paused platformer keeps its appearance",
          "[platformer][animation]") {
  AnimationFixture fixture;
  fixture.settle();
  REQUIRE(fixture.shown_sprite() == "creature-idle");

  fixture.state.paused = true;
  fixture.press(SDL_SCANCODE_D);
  fixture.tick(10);

  CHECK(fixture.shown_sprite() == "creature-idle");
  CHECK_FALSE(fixture.player().runtime.flip_x);
}
