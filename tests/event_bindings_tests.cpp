#include <array>
#include <string>
#include <variant>

#include <catch2/catch_test_macros.hpp>
#include <yaml-cpp/yaml.h>

#include "prune/editor/editor_command.hpp"
#include "prune/scene/event_bindings.hpp"
#include "prune/scene/event_bindings_serializer.hpp"

namespace {

  using namespace prune;

  [[nodiscard]] EventBindingLibrary make_library() {
    EventBindingLibrary library;

    StateBinding idle;
    idle.id = "test.player.movement.idle";
    idle.sprite.sheet = "kenney";
    idle.sprite.sprite = "hero-idle";
    library.states.push_back(idle);

    StateBinding run;
    run.id = "test.player.movement.running";
    run.sprite.sheet = "kenney";
    run.sprite.sprite = "hero-run";
    run.sprite.frames_per_second = 24.5f;
    run.sprite.loop = false;
    library.states.push_back(run);

    StateBinding bare;
    bare.id = "test.player.movement.falling";
    library.states.push_back(bare);

    EventBinding started;
    started.id = "scene.started";
    started.reactions.push_back(FadeBackground{0.25f, 1.0f, 3.5f});
    started.reactions.push_back(FadeBackground{1.0f, 0.0f, 0.5f});
    started.reactions.push_back(FlashScreen{
        .color = {1.0f, 0.25f, 0.0f},
        .strength = 0.6f,
        .seconds = 0.75f,
        .cover_hud = true,
    });
    started.reactions.push_back(FadeScreen{
        .color = {0.1f, 0.2f, 0.3f},
        .from_alpha = 0.25f,
        .to_alpha = 0.75f,
        .seconds = 4.5f,
        .cover_hud = true,
    });
    started.reactions.push_back(
        ShakeScreen{.strength = 12.5f, .seconds = 0.75f});
    started.reactions.push_back(PlayAnimation{"sheet", "run", 12.5f});
    library.events.push_back(started);

    EventBinding bare_event;
    bare_event.id = "test.nothing.yet";
    library.events.push_back(bare_event);

    return library;
  }

  [[nodiscard]] YAML::Node saved_root(const EventBindingLibrary& library) {
    YAML::Node root;
    EventBindingsSerializer::save_to_node(library, root);
    return root;
  }

} // namespace

TEST_CASE("event bindings round trip through the events section",
          "[events][serializer]") {
  const EventBindingLibrary library = make_library();
  const YAML::Node root = saved_root(library);

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  CHECK(loaded == library);
}

TEST_CASE("the events section lists each state with its sprite",
          "[events][serializer]") {
  const YAML::Node root = saved_root(make_library());

  const YAML::Node states = root["events"]["states"];
  REQUIRE(states.IsSequence());
  REQUIRE(states.size() == 3);

  CHECK(states[1]["id"].as<std::string>() == "test.player.movement.running");
  CHECK(states[1]["sheet"].as<std::string>() == "kenney");
  CHECK(states[1]["sprite"].as<std::string>() == "hero-run");
  CHECK(states[1]["frames_per_second"].as<float>() == 24.5f);
  CHECK_FALSE(states[1]["loop"].as<bool>());
  CHECK(states[2]["sheet"].as<std::string>().empty());
}

TEST_CASE("an empty library saves an empty list and loads back empty",
          "[events][serializer]") {
  const YAML::Node root = saved_root({});

  REQUIRE(root["events"]["states"].IsSequence());
  CHECK(root["events"]["states"].size() == 0);

  EventBindingLibrary loaded = make_library();
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  CHECK(loaded.empty());
}

TEST_CASE("a file without an events section loads with no bindings",
          "[events][serializer]") {
  YAML::Node root = saved_root(make_library());
  root.remove("events");

  EventBindingLibrary loaded = make_library();
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  CHECK(loaded.empty());

  YAML::Node no_states = saved_root(make_library());
  no_states["events"].remove("states");

  loaded = make_library();
  REQUIRE(EventBindingsSerializer::load_from_node(no_states, loaded, error));
  CHECK(loaded.states.empty());
  CHECK(loaded.events == make_library().events);

  YAML::Node no_lists = saved_root(make_library());
  no_lists["events"].remove("states");
  no_lists["events"].remove("events");

  loaded = make_library();
  REQUIRE(EventBindingsSerializer::load_from_node(no_lists, loaded, error));
  CHECK(loaded.empty());
}

TEST_CASE("a state entry with missing keys loads the defaults for them",
          "[events][serializer]") {
  const YAML::Node root = YAML::Load(
      "events: {states: [{id: a, sheet: kenney, sprite: hero-run}]}");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  REQUIRE(loaded.states.size() == 1);
  CHECK(loaded.states[0].id == "a");
  CHECK(loaded.states[0].sprite.sheet == "kenney");
  CHECK(loaded.states[0].sprite.sprite == "hero-run");
  CHECK(loaded.states[0].sprite.frames_per_second ==
        k_default_frames_per_second);
  CHECK(loaded.states[0].sprite.loop);

  const YAML::Node id_only = YAML::Load("events: {states: [{id: b}]}");
  REQUIRE(EventBindingsSerializer::load_from_node(id_only, loaded, error));
  REQUIRE(loaded.states.size() == 1);
  CHECK(loaded.states[0].sprite.empty());
}

TEST_CASE("a state's speed is clamped on load", "[events][serializer]") {
  const auto load_speed = [](const char* value) {
    YAML::Node root = saved_root(make_library());
    root["events"]["states"][1]["frames_per_second"] = std::string(value);

    EventBindingLibrary loaded;
    std::string error;
    REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
    return loaded.states[1].sprite.frames_per_second;
  };

  CHECK(load_speed("1000") == k_max_frames_per_second);
  CHECK(load_speed("0") == k_min_frames_per_second);
  CHECK(load_speed("-3") == k_min_frames_per_second);
  CHECK(load_speed("16") == 16.0f);
}

TEST_CASE("states the scene does not define still load",
          "[events][serializer]") {
  const YAML::Node root =
      YAML::Load("events: {states: [{id: nothing.defines.this}]}");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  CHECK(loaded.find_state("nothing.defines.this") != nullptr);
}

TEST_CASE("invalid event binding data fails to load and leaves the library "
          "alone",
          "[events][serializer]") {
  const auto fails_mentioning = [](auto&& edit, const char* expected) {
    YAML::Node root = saved_root(make_library());
    edit(root);

    EventBindingLibrary loaded;
    loaded.states.push_back(StateBinding{"untouched", {}});

    std::string error;
    CHECK_FALSE(EventBindingsSerializer::load_from_node(root, loaded, error));
    CHECK(error.find(expected) != std::string::npos);
    CHECK(loaded.states.size() == 1);
    CHECK(loaded.find_state("untouched") != nullptr);
  };

  fails_mentioning(
      [](YAML::Node& root) { root["events"] = std::string("nope"); },
      "events is not a map");

  fails_mentioning(
      [](YAML::Node& root) { root["events"]["states"] = std::string("nope"); },
      "events.states is not a list");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["states"][0] = std::string("nope");
      },
      "events.states[0] is not a map");

  fails_mentioning(
      [](YAML::Node& root) { root["events"]["states"][1].remove("id"); },
      "events.states[1].id is missing");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["states"][1]["id"] = std::string("two\nlines");
      },
      "events.states[1].id");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["states"][1]["id"] =
            std::string(k_max_event_id_length + 1, 'a');
      },
      "events.states[1].id");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["states"][1]["id"] = std::string("");
      },
      "events.states[1].id");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["states"][2]["id"] =
            std::string("test.player.movement.idle");
      },
      "events.states[2].id is listed more than once");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["states"][0]["sheet"] = std::string("two\nlines");
      },
      "events.states[0].sheet");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["states"][0]["sprite"] =
            std::string(k_max_sheet_name_length + 1, 'a');
      },
      "events.states[0].sprite");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["states"][0]["frames_per_second"] = std::string(".nan");
      },
      "events.states[0].frames_per_second");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["states"][0]["frames_per_second"] = std::string(".inf");
      },
      "events.states[0].frames_per_second");

  fails_mentioning(
      [](YAML::Node& root) {
        YAML::Node states(YAML::NodeType::Sequence);

        for (std::size_t i = 0; i <= k_max_state_bindings; ++i) {
          YAML::Node entry;
          entry["id"] = "state " + std::to_string(i);
          states.push_back(entry);
        }

        root["events"]["states"] = states;
      },
      "events.states has more than");
}

TEST_CASE("the events section lists each event with its reactions in order",
          "[events][serializer]") {
  const YAML::Node root = saved_root(make_library());

  const YAML::Node events = root["events"]["events"];
  REQUIRE(events.IsSequence());
  REQUIRE(events.size() == 2);

  CHECK(events[0]["id"].as<std::string>() == "scene.started");

  const YAML::Node reactions = events[0]["reactions"];
  REQUIRE(reactions.IsSequence());
  REQUIRE(reactions.size() == 6);
  CHECK(reactions[0]["type"].as<std::string>() == "fade_background");
  CHECK(reactions[0]["from"].as<float>() == 0.25f);
  CHECK(reactions[0]["to"].as<float>() == 1.0f);
  CHECK(reactions[0]["seconds"].as<float>() == 3.5f);
  CHECK(reactions[1]["from"].as<float>() == 1.0f);
  CHECK(reactions[1]["to"].as<float>() == 0.0f);

  CHECK(events[1]["reactions"].size() == 0);
}

TEST_CASE("a file with states but no events list loads the states only",
          "[events][serializer]") {
  const YAML::Node root = YAML::Load("events: {states: [{id: a}]}");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  CHECK(loaded.states.size() == 1);
  CHECK(loaded.events.empty());
}

TEST_CASE("a fade's values are clamped on load", "[events][serializer]") {
  const auto load_fade = [](const char* from, const char* to,
                            const char* seconds) {
    YAML::Node root = saved_root(make_library());
    YAML::Node reaction = root["events"]["events"][0]["reactions"][0];
    reaction["from"] = std::string(from);
    reaction["to"] = std::string(to);
    reaction["seconds"] = std::string(seconds);

    EventBindingLibrary loaded;
    std::string error;
    REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
    return std::get<FadeBackground>(loaded.events[0].reactions[0]);
  };

  const FadeBackground high = load_fade("-4", "9", "1000");
  CHECK(high.from_alpha == k_min_fade_alpha);
  CHECK(high.to_alpha == k_max_fade_alpha);
  CHECK(high.seconds == k_max_fade_seconds);

  const FadeBackground low = load_fade("0.5", "0.75", "0");
  CHECK(low.from_alpha == 0.5f);
  CHECK(low.to_alpha == 0.75f);
  CHECK(low.seconds == k_min_fade_seconds);
}

TEST_CASE("a flash is saved with its colour, strength, time and HUD flag",
          "[events][serializer]") {
  const YAML::Node root = saved_root(make_library());
  const YAML::Node reaction = root["events"]["events"][0]["reactions"][2];

  CHECK(reaction["type"].as<std::string>() == "flash_screen");
  REQUIRE(reaction["color"].IsSequence());
  REQUIRE(reaction["color"].size() == 3);
  CHECK(reaction["color"][1].as<float>() == 0.25f);
  CHECK(reaction["strength"].as<float>() == 0.6f);
  CHECK(reaction["seconds"].as<float>() == 0.75f);
  CHECK(reaction["cover_hud"].as<bool>());
}

TEST_CASE(
    "a screen fade is saved with its colour, opacities, time and HUD flag",
    "[events][serializer]") {
  const YAML::Node root = saved_root(make_library());
  const YAML::Node reaction = root["events"]["events"][0]["reactions"][3];

  CHECK(reaction["type"].as<std::string>() == "fade_screen");
  REQUIRE(reaction["color"].IsSequence());
  REQUIRE(reaction["color"].size() == 3);
  CHECK(reaction["color"][2].as<float>() == 0.3f);
  CHECK(reaction["from"].as<float>() == 0.25f);
  CHECK(reaction["to"].as<float>() == 0.75f);
  CHECK(reaction["seconds"].as<float>() == 4.5f);
  CHECK(reaction["cover_hud"].as<bool>());
}

TEST_CASE("an animation is saved with its sheet, sprite and speed",
          "[events][serializer]") {
  const YAML::Node root = saved_root(make_library());
  const YAML::Node reaction = root["events"]["events"][0]["reactions"][5];

  CHECK(reaction["type"].as<std::string>() == "play_animation");
  CHECK(reaction["sheet"].as<std::string>() == "sheet");
  CHECK(reaction["sprite"].as<std::string>() == "run");
  CHECK(reaction["frames_per_second"].as<float>() == 12.5f);
  CHECK_FALSE(reaction["loop"].IsDefined());
}

TEST_CASE("an animation's speed is clamped on load", "[events][serializer]") {
  const auto load_speed = [](const char* value) {
    YAML::Node root = saved_root(make_library());
    root["events"]["events"][0]["reactions"][5]["frames_per_second"] =
        std::string(value);

    EventBindingLibrary loaded;
    std::string error;
    REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
    return std::get<PlayAnimation>(loaded.events[0].reactions[5])
        .frames_per_second;
  };

  CHECK(load_speed("5000") == k_max_frames_per_second);
  CHECK(load_speed("0.0001") == k_min_frames_per_second);
  CHECK(load_speed("-4") == k_min_frames_per_second);
  CHECK(load_speed("24") == 24.0f);
}

TEST_CASE("an animation with missing keys loads empty at the default speed",
          "[events][serializer]") {
  const YAML::Node root = YAML::Load(
      "events: {events: [{id: a, reactions: [{type: play_animation}]}]}");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  REQUIRE(loaded.events[0].reactions.size() == 1);
  CHECK(std::get<PlayAnimation>(loaded.events[0].reactions[0]) ==
        PlayAnimation{});
}

TEST_CASE("a shake is saved with its strength and time",
          "[events][serializer]") {
  const YAML::Node root = saved_root(make_library());
  const YAML::Node reaction = root["events"]["events"][0]["reactions"][4];

  CHECK(reaction["type"].as<std::string>() == "shake_screen");
  CHECK(reaction["strength"].as<float>() == 12.5f);
  CHECK(reaction["seconds"].as<float>() == 0.75f);
  CHECK_FALSE(reaction["color"].IsDefined());
  CHECK_FALSE(reaction["cover_hud"].IsDefined());
}

TEST_CASE("a shake's values are clamped on load", "[events][serializer]") {
  YAML::Node root = saved_root(make_library());
  YAML::Node reaction = root["events"]["events"][0]["reactions"][4];
  reaction["strength"] = std::string("5000");
  reaction["seconds"] = std::string("-1");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));

  const ShakeScreen shake =
      std::get<ShakeScreen>(loaded.events[0].reactions[4]);
  CHECK(shake.strength == k_max_shake_pixels);
  CHECK(shake.seconds == k_min_shake_seconds);
}

TEST_CASE("a shake with missing keys loads the defaults",
          "[events][serializer]") {
  const YAML::Node root = YAML::Load(
      "events: {events: [{id: a, reactions: [{type: shake_screen}]}]}");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  REQUIRE(loaded.events[0].reactions.size() == 1);
  CHECK(std::get<ShakeScreen>(loaded.events[0].reactions[0]) == ShakeScreen{});
}

TEST_CASE("a screen fade's values are clamped on load",
          "[events][serializer]") {
  YAML::Node root = saved_root(make_library());
  YAML::Node reaction = root["events"]["events"][0]["reactions"][3];
  reaction["color"] = YAML::Load("[-2, 0.5, 9]");
  reaction["from"] = std::string("-4");
  reaction["to"] = std::string("9");
  reaction["seconds"] = std::string("1000");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));

  const FadeScreen fade = std::get<FadeScreen>(loaded.events[0].reactions[3]);
  CHECK(fade.color == std::array<float, 3>{0.0f, 0.5f, 1.0f});
  CHECK(fade.from_alpha == k_min_fade_alpha);
  CHECK(fade.to_alpha == k_max_fade_alpha);
  CHECK(fade.seconds == k_max_fade_seconds);
}

TEST_CASE("a screen fade with missing keys loads black, clear to opaque, and "
          "no HUD cover",
          "[events][serializer]") {
  const YAML::Node root = YAML::Load(
      "events: {events: [{id: a, reactions: [{type: fade_screen}]}]}");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  REQUIRE(loaded.events[0].reactions.size() == 1);

  const FadeScreen fade = std::get<FadeScreen>(loaded.events[0].reactions[0]);
  CHECK(fade == FadeScreen{});
  CHECK(fade.color == std::array<float, 3>{0.0f, 0.0f, 0.0f});
  CHECK(fade.from_alpha == k_min_fade_alpha);
  CHECK(fade.to_alpha == k_max_fade_alpha);
  CHECK_FALSE(fade.cover_hud);
}

TEST_CASE("a flash's values are clamped on load", "[events][serializer]") {
  YAML::Node root = saved_root(make_library());
  YAML::Node reaction = root["events"]["events"][0]["reactions"][2];
  reaction["color"] = YAML::Load("[-2, 0.5, 9]");
  reaction["strength"] = std::string("4");
  reaction["seconds"] = std::string("1000");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));

  const FlashScreen flash =
      std::get<FlashScreen>(loaded.events[0].reactions[2]);
  CHECK(flash.color == std::array<float, 3>{0.0f, 0.5f, 1.0f});
  CHECK(flash.strength == k_max_fade_alpha);
  CHECK(flash.seconds == k_max_flash_seconds);
}

TEST_CASE("a flash with missing keys loads the defaults and no HUD cover",
          "[events][serializer]") {
  const YAML::Node root = YAML::Load(
      "events: {events: [{id: a, reactions: [{type: flash_screen}]}]}");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  REQUIRE(loaded.events[0].reactions.size() == 1);
  CHECK(std::get<FlashScreen>(loaded.events[0].reactions[0]) == FlashScreen{});
}

TEST_CASE("a reaction with missing keys loads the defaults for them",
          "[events][serializer]") {
  const YAML::Node root = YAML::Load(
      "events: {events: [{id: a, reactions: [{type: fade_background}]}]}");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  REQUIRE(loaded.events.size() == 1);
  REQUIRE(loaded.events[0].reactions.size() == 1);
  CHECK(std::get<FadeBackground>(loaded.events[0].reactions[0]) ==
        FadeBackground{});

  const YAML::Node id_only = YAML::Load("events: {events: [{id: b}]}");
  REQUIRE(EventBindingsSerializer::load_from_node(id_only, loaded, error));
  REQUIRE(loaded.events.size() == 1);
  CHECK(loaded.events[0].reactions.empty());
}

TEST_CASE("events the scene does not define still load",
          "[events][serializer]") {
  const YAML::Node root =
      YAML::Load("events: {events: [{id: nothing.fires.this}]}");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  CHECK(loaded.find_event("nothing.fires.this") != nullptr);
}

TEST_CASE("invalid event list data fails to load and leaves the library "
          "alone",
          "[events][serializer]") {
  const auto fails_mentioning = [](auto&& edit, const char* expected) {
    YAML::Node root = saved_root(make_library());
    edit(root);

    EventBindingLibrary loaded;
    loaded.events.push_back(EventBinding{"untouched", {}});

    std::string error;
    CHECK_FALSE(EventBindingsSerializer::load_from_node(root, loaded, error));
    CHECK(error.find(expected) != std::string::npos);
    CHECK(loaded.events.size() == 1);
    CHECK(loaded.find_event("untouched") != nullptr);
  };

  fails_mentioning(
      [](YAML::Node& root) { root["events"]["events"] = std::string("nope"); },
      "events.events is not a list");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0] = std::string("nope");
      },
      "events.events[0] is not a map");

  fails_mentioning(
      [](YAML::Node& root) { root["events"]["events"][1].remove("id"); },
      "events.events[1].id is missing");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][1]["id"] = std::string("two\nlines");
      },
      "events.events[1].id");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][1]["id"] = std::string("scene.started");
      },
      "events.events[1].id is listed more than once");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"] = std::string("nope");
      },
      "events.events[0].reactions is not a list");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][1] = std::string("nope");
      },
      "events.events[0].reactions[1] is not a map");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][1].remove("type");
      },
      "events.events[0].reactions[1].type is missing");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][0]["type"] =
            std::string("explode");
      },
      "events.events[0].reactions[0].type is not a known reaction: explode");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][0]["from"] =
            std::string(".nan");
      },
      "events.events[0].reactions[0].from");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][0]["seconds"] =
            std::string(".inf");
      },
      "events.events[0].reactions[0].seconds");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][2]["color"] =
            YAML::Load("[1, 0]");
      },
      "events.events[0].reactions[2].color must be a list of three numbers");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][2]["color"] =
            std::string("red");
      },
      "events.events[0].reactions[2].color must be a list of three numbers");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][2]["color"] =
            YAML::Load("[1, .nan, 0]");
      },
      "events.events[0].reactions[2].color must be a list of three numbers");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][2]["strength"] =
            std::string(".inf");
      },
      "events.events[0].reactions[2].strength");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][3]["color"] =
            YAML::Load("[1, 2, 3, 4]");
      },
      "events.events[0].reactions[3].color must be a list of three numbers");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][3]["to"] = std::string(".nan");
      },
      "events.events[0].reactions[3].to");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][3]["seconds"] =
            std::string(".inf");
      },
      "events.events[0].reactions[3].seconds");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][4]["strength"] =
            std::string(".nan");
      },
      "events.events[0].reactions[4].strength");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][4]["seconds"] =
            std::string(".inf");
      },
      "events.events[0].reactions[4].seconds");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][5]["frames_per_second"] =
            std::string(".nan");
      },
      "events.events[0].reactions[5].frames_per_second");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][5]["sheet"] =
            std::string("two\nlines");
      },
      "events.events[0].reactions[5].sheet");

  fails_mentioning(
      [](YAML::Node& root) {
        root["events"]["events"][0]["reactions"][5]["sprite"] =
            std::string(k_max_sheet_name_length + 1, 'x');
      },
      "events.events[0].reactions[5].sprite");

  fails_mentioning(
      [](YAML::Node& root) {
        YAML::Node reactions(YAML::NodeType::Sequence);

        for (std::size_t i = 0; i <= k_max_reactions_per_list; ++i) {
          YAML::Node reaction;
          reaction["type"] = "fade_background";
          reactions.push_back(reaction);
        }

        root["events"]["events"][0]["reactions"] = reactions;
      },
      "events.events[0].reactions has more than");

  fails_mentioning(
      [](YAML::Node& root) {
        YAML::Node events(YAML::NodeType::Sequence);

        for (std::size_t i = 0; i <= k_max_event_bindings; ++i) {
          YAML::Node entry;
          entry["id"] = "event " + std::to_string(i);
          events.push_back(entry);
        }

        root["events"]["events"] = events;
      },
      "events.events has more than");
}

TEST_CASE("find_or_add_event adds once and stops at the limit",
          "[events][library]") {
  EventBindingLibrary library;

  EventBinding* first = library.find_or_add_event("a");
  REQUIRE(first != nullptr);
  CHECK(library.find_or_add_event("a") == library.find_event("a"));
  CHECK(library.events.size() == 1);

  for (std::size_t i = 1; i < k_max_event_bindings; ++i) {
    REQUIRE(library.find_or_add_event("event " + std::to_string(i)) != nullptr);
  }

  CHECK(library.events.size() == k_max_event_bindings);
  CHECK(library.find_or_add_event("one too many") == nullptr);
  CHECK(library.find_or_add_event("a") != nullptr);
}

TEST_CASE("a library with only events is not empty", "[events][library]") {
  EventBindingLibrary library;
  CHECK(library.empty());

  library.events.push_back(EventBinding{"a", {}});
  CHECK_FALSE(library.empty());
}

TEST_CASE("make_event_bindings_change produces an EventBindingsChange payload "
          "that marks dirty and affects no objects",
          "[editor][command-payload][events]") {
  const EventBindingLibrary before;
  const EventBindingLibrary after = make_library();

  const EditorCommand command =
      make_event_bindings_change("Change player sprite", before, after, "id");

  CHECK(command.label == "Change player sprite");
  CHECK(command.detail == "id");
  CHECK(command.makes_dirty);
  REQUIRE(std::holds_alternative<EventBindingsChange>(command.payload));

  const auto& payload = std::get<EventBindingsChange>(command.payload);
  CHECK(payload.before == before);
  CHECK(payload.after == after);

  CHECK(affected_ids(command).empty());
  CHECK(affected_ids_summary(command).count == 0);
}
