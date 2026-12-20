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
