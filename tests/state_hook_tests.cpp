#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <yaml-cpp/yaml.h>

#include "prune/core/defaults.hpp"
#include "prune/resources/sounds.hpp"
#include "prune/scene/artillery/artillery_events.hpp"
#include "prune/scene/artillery/artillery_factory.hpp"
#include "prune/scene/artillery/artillery_states.hpp"
#include "prune/scene/event_bindings.hpp"
#include "prune/scene/event_bindings_serializer.hpp"
#include "prune/scene/event_dispatch.hpp"
#include "prune/scene/object_state.hpp"
#include "prune/scene/platformer/platformer_events.hpp"
#include "prune/scene/platformer/platformer_factory.hpp"
#include "prune/scene/platformer/platformer_states.hpp"
#include "prune/scene/scene_event.hpp"
#include "prune/scene/simple_shooter/simple_shooter_events.hpp"
#include "prune/scene/simple_shooter/simple_shooter_factory.hpp"

using namespace prune;

namespace {

  [[nodiscard]] Reaction sound(std::string name) {
    return Reaction{PlaySound{std::move(name)}};
  }

  [[nodiscard]] std::vector<std::string>
  sound_names_of(const std::vector<Reaction>& reactions) {
    std::vector<std::string> names;

    for (const Reaction& reaction : reactions) {
      if (const auto* play = std::get_if<PlaySound>(&reaction)) {
        names.push_back(play->name);
      }
    }

    return names;
  }

  [[nodiscard]] std::vector<std::string>
  sound_names_of(const std::vector<DispatchedReaction>& dispatched) {
    std::vector<Reaction> reactions;

    for (const DispatchedReaction& entry : dispatched) {
      reactions.push_back(entry.reaction);
    }

    return sound_names_of(reactions);
  }

  [[nodiscard]] YAML::Node saved(const EventBindingLibrary& bindings) {
    YAML::Node root;
    EventBindingsSerializer::save_to_node(bindings, root);
    return YAML::Load(YAML::Dump(root));
  }

  [[nodiscard]] EventBindingLibrary with_hooks() {
    EventBindingLibrary bindings;
    StateBinding* jumping = bindings.find_or_add_state("test.jumping");
    jumping->sprite.sheet = "kenney";
    jumping->sprite.sprite = "creature-jump";
    jumping->start.push_back(sound("jump.wav"));
    jumping->start.push_back(FadeBackground{0.0f, 0.5f, 1.0f});
    jumping->stop.push_back(sound("shoot.wav"));
    return bindings;
  }

  [[nodiscard]] GameObject make_object(GameObjectId id) {
    GameObject object;
    object.identity.id = id;
    return object;
  }

} // namespace

TEST_CASE("a state change emits the old state's stop and then the new "
          "state's start",
          "[state][hooks]") {
  GameObject object = make_object(7);
  SceneEventQueue events;

  CHECK_FALSE(report_state(object, "test.a", events));
  CHECK(events.pending().empty());

  CHECK(report_state(object, "test.b", events));

  REQUIRE(events.pending().size() == 2);
  CHECK(events.pending()[0].id == "test.a");
  CHECK(events.pending()[0].kind == SceneEventKind::StateStop);
  CHECK(events.pending()[0].subject == 7);
  CHECK(events.pending()[1].id == "test.b");
  CHECK(events.pending()[1].kind == SceneEventKind::StateStart);
  CHECK(events.pending()[1].subject == 7);
  CHECK(object.runtime.state == "test.b");
}

TEST_CASE("reporting the state an object is already in emits nothing",
          "[state][hooks]") {
  GameObject object = make_object(1);
  SceneEventQueue events;

  static_cast<void>(report_state(object, "test.a", events));
  static_cast<void>(report_state(object, "test.a", events));
  static_cast<void>(report_state(object, "test.a", events));

  CHECK(events.pending().empty());
}

TEST_CASE("the first report after a restart is silent", "[state][hooks]") {
  GameObject object = make_object(1);
  SceneEventQueue events;

  static_cast<void>(report_state(object, "test.a", events));
  static_cast<void>(report_state(object, "test.b", events));
  events.clear();

  object.runtime = {};

  CHECK_FALSE(report_state(object, "test.c", events));
  CHECK(events.pending().empty());

  CHECK(report_state(object, "test.a", events));
  CHECK(events.pending().size() == 2);
}

TEST_CASE("several objects report their own subjects", "[state][hooks]") {
  GameObject first = make_object(1);
  GameObject second = make_object(2);
  SceneEventQueue events;

  static_cast<void>(report_state(first, "test.a", events));
  static_cast<void>(report_state(second, "test.a", events));
  static_cast<void>(report_state(second, "test.b", events));
  static_cast<void>(report_state(first, "test.b", events));

  REQUIRE(events.pending().size() == 4);
  CHECK(events.pending()[0].subject == 2);
  CHECK(events.pending()[1].subject == 2);
  CHECK(events.pending()[2].subject == 1);
  CHECK(events.pending()[3].subject == 1);
}

TEST_CASE("a state change runs the old state's stop before the new state's "
          "start",
          "[state][hooks][dispatch]") {
  EventBindingLibrary bindings;
  bindings.find_or_add_state("test.a")->stop.push_back(sound("a-stop.wav"));
  bindings.find_or_add_state("test.a")->start.push_back(sound("a-start.wav"));
  bindings.find_or_add_state("test.b")->stop.push_back(sound("b-stop.wav"));
  bindings.find_or_add_state("test.b")->start.push_back(sound("b-start.wav"));

  GameObject object = make_object(1);
  SceneEventQueue events;
  static_cast<void>(report_state(object, "test.a", events));
  static_cast<void>(report_state(object, "test.b", events));

  const std::vector<DispatchedReaction> reactions =
      reactions_for_events(events.pending(), bindings);

  const std::vector<std::string> expected{"a-stop.wav", "b-start.wav"};
  CHECK(sound_names_of(reactions) == expected);
}

TEST_CASE("a hook with nothing bound does nothing",
          "[state][hooks][dispatch]") {
  EventBindingLibrary bindings;
  bindings.find_or_add_state("test.b")->start.push_back(sound("b-start.wav"));
  static_cast<void>(bindings.find_or_add_state("test.c"));

  GameObject object = make_object(1);
  SceneEventQueue events;
  static_cast<void>(report_state(object, "test.a", events));
  static_cast<void>(report_state(object, "test.c", events));
  static_cast<void>(report_state(object, "test.unknown", events));

  CHECK(reactions_for_events(events.pending(), bindings).empty());
}

TEST_CASE("a state's stop hook is not its start hook",
          "[state][hooks][dispatch]") {
  EventBindingLibrary bindings;
  bindings.find_or_add_state("test.a")->stop.push_back(sound("stop.wav"));

  SceneEventQueue events;
  events.emit("test.a", 1, SceneEventKind::StateStart);

  CHECK(reactions_for_events(events.pending(), bindings).empty());

  events.emit("test.a", 1, SceneEventKind::StateStop);

  const std::vector<std::string> expected{"stop.wav"};
  CHECK(sound_names_of(reactions_for_events(events.pending(), bindings)) ==
        expected);
}

TEST_CASE("a state id never runs an event's reactions and the other way round",
          "[state][hooks][dispatch]") {
  EventBindingLibrary bindings;
  bindings.find_or_add_state("same.id")->start.push_back(sound("state.wav"));
  bindings.find_or_add_event("same.id")->reactions.push_back(
      sound("event.wav"));

  SceneEventQueue events;
  events.emit("same.id", k_invalid_game_object_id, SceneEventKind::Event);

  const std::vector<std::string> only_event{"event.wav"};
  CHECK(sound_names_of(reactions_for_events(events.pending(), bindings)) ==
        only_event);

  events.clear();
  events.emit("same.id", 1, SceneEventKind::StateStart);

  const std::vector<std::string> only_state{"state.wav"};
  CHECK(sound_names_of(reactions_for_events(events.pending(), bindings)) ==
        only_state);
}

TEST_CASE("a hook runs its reactions in the order they were added",
          "[state][hooks][dispatch]") {
  EventBindingLibrary bindings;
  StateBinding* binding = bindings.find_or_add_state("test.a");
  binding->start.push_back(sound("one.wav"));
  binding->start.push_back(sound("two.wav"));
  binding->start.push_back(sound("three.wav"));

  SceneEventQueue events;
  events.emit("test.a", 1, SceneEventKind::StateStart);

  const std::vector<std::string> expected{"one.wav", "two.wav", "three.wav"};
  CHECK(sound_names_of(reactions_for_events(events.pending(), bindings)) ==
        expected);
}

TEST_CASE("a state binding with only hooks is not empty", "[state][hooks]") {
  StateBinding binding;
  CHECK(binding.empty());

  binding.start.push_back(sound("jump.wav"));
  CHECK_FALSE(binding.empty());

  binding.start.clear();
  binding.stop.push_back(sound("jump.wav"));
  CHECK_FALSE(binding.empty());

  binding.stop.clear();
  binding.sprite.sprite = "creature-jump";
  CHECK_FALSE(binding.empty());
}

TEST_CASE("find_reactions picks the list for the kind", "[state][hooks]") {
  EventBindingLibrary bindings = with_hooks();
  bindings.find_or_add_event("test.event")->reactions.push_back(sound("e.wav"));

  const auto* start =
      bindings.find_reactions(SceneEventKind::StateStart, "test.jumping");
  const auto* stop =
      bindings.find_reactions(SceneEventKind::StateStop, "test.jumping");
  const auto* event =
      bindings.find_reactions(SceneEventKind::Event, "test.event");

  REQUIRE(start != nullptr);
  REQUIRE(stop != nullptr);
  REQUIRE(event != nullptr);
  CHECK(start->size() == 2);
  CHECK(stop->size() == 1);
  CHECK(event->size() == 1);

  CHECK(bindings.find_reactions(SceneEventKind::StateStart, "nope") == nullptr);
  CHECK(bindings.find_reactions(SceneEventKind::Event, "test.jumping") ==
        nullptr);
  CHECK(bindings.find_reactions(SceneEventKind::StateStart, "test.event") ==
        nullptr);
}

TEST_CASE("find_or_add_reactions adds the binding and respects the limit",
          "[state][hooks]") {
  EventBindingLibrary bindings;

  std::vector<Reaction>* start =
      bindings.find_or_add_reactions(SceneEventKind::StateStart, "test.a");
  REQUIRE(start != nullptr);
  start->push_back(sound("a.wav"));

  std::vector<Reaction>* stop =
      bindings.find_or_add_reactions(SceneEventKind::StateStop, "test.a");
  REQUIRE(stop != nullptr);
  CHECK(bindings.states.size() == 1);
  CHECK(bindings.find_state("test.a")->start.size() == 1);

  std::vector<Reaction>* event =
      bindings.find_or_add_reactions(SceneEventKind::Event, "test.event");
  REQUIRE(event != nullptr);
  CHECK(bindings.events.size() == 1);

  while (bindings.states.size() < k_max_state_bindings) {
    REQUIRE(bindings.find_or_add_state(
                "state " + std::to_string(bindings.states.size())) != nullptr);
  }

  CHECK(bindings.find_or_add_reactions(SceneEventKind::StateStart,
                                       "too many") == nullptr);
}

TEST_CASE("erase_if_unused removes only the binding that has nothing left",
          "[state][hooks]") {
  EventBindingLibrary bindings = with_hooks();
  static_cast<void>(bindings.find_or_add_state("test.other"));
  static_cast<void>(bindings.find_or_add_event("test.event"));

  bindings.erase_if_unused(SceneEventKind::StateStart, "test.jumping");
  CHECK(bindings.find_state("test.jumping") != nullptr);

  bindings.find_state("test.jumping")->start.clear();
  bindings.find_state("test.jumping")->stop.clear();
  bindings.find_state("test.jumping")->sprite = {};

  bindings.erase_if_unused(SceneEventKind::StateStop, "test.jumping");
  CHECK(bindings.find_state("test.jumping") == nullptr);
  CHECK(bindings.find_state("test.other") != nullptr);

  bindings.erase_if_unused(SceneEventKind::Event, "test.event");
  CHECK(bindings.find_event("test.event") == nullptr);
}

TEST_CASE("state hooks and play sound round-trip through the scene file",
          "[state][hooks][serializer]") {
  const EventBindingLibrary original = with_hooks();

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(
      EventBindingsSerializer::load_from_node(saved(original), loaded, error));
  CHECK(error.empty());
  CHECK(loaded == original);

  const StateBinding* binding = loaded.find_state("test.jumping");
  REQUIRE(binding != nullptr);
  REQUIRE(binding->start.size() == 2);
  CHECK(std::get<PlaySound>(binding->start[0]).name == "jump.wav");
  CHECK(std::get<FadeBackground>(binding->start[1]).to_alpha == 0.5f);
  REQUIRE(binding->stop.size() == 1);
  CHECK(std::get<PlaySound>(binding->stop[0]).name == "shoot.wav");
}

TEST_CASE("the seeded platformer and artillery bindings round-trip",
          "[state][hooks][serializer]") {
  for (const EventBindingLibrary& original :
       {platformer_factory::create_default_event_bindings(),
        artillery_factory::create_default_event_bindings()}) {
    EventBindingLibrary loaded;
    std::string error;
    REQUIRE(EventBindingsSerializer::load_from_node(saved(original), loaded,
                                                    error));
    CHECK(loaded == original);
  }
}

TEST_CASE("empty hooks are left out of the file and load as empty",
          "[state][hooks][serializer]") {
  EventBindingLibrary original;
  original.find_or_add_state("test.a")->sprite.sprite = "creature-idle";

  const YAML::Node root = saved(original);
  const YAML::Node state = root["events"]["states"][0];

  CHECK_FALSE(state["start"]);
  CHECK_FALSE(state["stop"]);

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  CHECK(loaded.find_state("test.a")->start.empty());
  CHECK(loaded.find_state("test.a")->stop.empty());
}

TEST_CASE("a state saved before hooks existed still loads",
          "[state][hooks][serializer]") {
  const YAML::Node root = YAML::Load(R"(
events:
  states:
    - id: test.a
      sheet: kenney
      sprite: creature-idle
      frames_per_second: 8
      loop: true
)");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));

  const StateBinding* binding = loaded.find_state("test.a");
  REQUIRE(binding != nullptr);
  CHECK(binding->sprite.sprite == "creature-idle");
  CHECK(binding->start.empty());
  CHECK(binding->stop.empty());
}

TEST_CASE("a play sound with no name loads as not chosen yet",
          "[state][hooks][serializer]") {
  const YAML::Node root = YAML::Load(R"(
events:
  states:
    - id: test.a
      start:
        - type: play_sound
)");

  EventBindingLibrary loaded;
  std::string error;
  REQUIRE(EventBindingsSerializer::load_from_node(root, loaded, error));
  REQUIRE(loaded.find_state("test.a")->start.size() == 1);
  CHECK(
      std::get<PlaySound>(loaded.find_state("test.a")->start[0]).name.empty());
}

TEST_CASE("invalid hooks are refused with a path to the problem and leave the "
          "library alone",
          "[state][hooks][serializer]") {
  const auto fails_mentioning = [](const char* yaml, const char* expected) {
    EventBindingLibrary loaded;
    static_cast<void>(loaded.find_or_add_state("untouched"));

    std::string error;
    CHECK_FALSE(EventBindingsSerializer::load_from_node(YAML::Load(yaml),
                                                        loaded, error));
    CHECK(error.find(expected) != std::string::npos);
    CHECK(loaded.states.size() == 1);
    CHECK(loaded.find_state("untouched") != nullptr);
  };

  fails_mentioning(R"(
events:
  states:
    - id: test.a
      start: nope
)",
                   "events.states[0].start is not a list.");

  fails_mentioning(R"(
events:
  states:
    - id: test.a
      stop:
        - nope
)",
                   "events.states[0].stop[0] is not a map.");

  fails_mentioning(R"(
events:
  states:
    - id: test.a
      start:
        - name: jump.wav
)",
                   "events.states[0].start[0].type is missing.");

  fails_mentioning(R"(
events:
  states:
    - id: test.a
      start:
        - type: explode
)",
                   "events.states[0].start[0].type is not a known reaction: "
                   "explode");

  fails_mentioning(R"(
events:
  states:
    - id: test.a
      start:
        - type: play_sound
          name: ../jump.wav
)",
                   "events.states[0].start[0].name must be a .wav file name.");

  fails_mentioning(R"(
events:
  states:
    - id: test.a
      start:
        - type: play_sound
          name: jump.mp3
)",
                   "events.states[0].start[0].name must be a .wav file name.");

  fails_mentioning(R"(
events:
  events:
    - id: test.a
      reactions:
        - type: play_sound
          name: "two\nlines.wav"
)",
                   "events.events[0].reactions[0].name must be a .wav file "
                   "name.");
}

TEST_CASE("a hook with too many reactions is refused",
          "[state][hooks][serializer]") {
  EventBindingLibrary original;
  StateBinding* binding = original.find_or_add_state("test.a");

  for (std::size_t i = 0; i <= k_max_reactions_per_list; ++i) {
    binding->start.push_back(sound("jump.wav"));
  }

  EventBindingLibrary loaded;
  std::string error;
  CHECK_FALSE(
      EventBindingsSerializer::load_from_node(saved(original), loaded, error));
  CHECK(error.find("events.states[0].start has more than") !=
        std::string::npos);

  binding->start.resize(k_max_reactions_per_list);
  CHECK(
      EventBindingsSerializer::load_from_node(saved(original), loaded, error));
}

TEST_CASE("a new platformer scene's jump sound is bound to the jumping state's "
          "start",
          "[state][hooks][seed]") {
  const EventBindingLibrary bindings =
      platformer_factory::create_default_event_bindings();

  const StateBinding* jumping = bindings.find_state(platformer_states::jumping);
  REQUIRE(jumping != nullptr);

  const std::vector<std::string> expected{std::string(sound_names::jump)};
  CHECK(sound_names_of(jumping->start) == expected);
  CHECK(jumping->stop.empty());

  for (const StateBinding& binding : bindings.states) {
    if (binding.id != platformer_states::jumping) {
      CHECK(binding.start.empty());
      CHECK(binding.stop.empty());
    }
  }

  CHECK(bindings.events.size() == 1);
}

TEST_CASE("a new artillery scene's shot sound is bound to the shot in flight "
          "state's start",
          "[state][hooks][seed]") {
  const EventBindingLibrary bindings =
      artillery_factory::create_default_event_bindings();

  REQUIRE(bindings.states.size() == 1);

  const StateBinding* in_flight =
      bindings.find_state(artillery_states::shot_in_flight);
  REQUIRE(in_flight != nullptr);

  const std::vector<std::string> expected{std::string(sound_names::shoot)};
  CHECK(sound_names_of(in_flight->start) == expected);
  CHECK(in_flight->stop.empty());
  CHECK(in_flight->sprite == StateSprite{});
  CHECK(bindings.events.size() == 1);
}

TEST_CASE("a new platformer scene's hit sound is bound to its hit event",
          "[events][seed]") {
  const EventBindingLibrary bindings =
      platformer_factory::create_default_event_bindings();

  const EventBinding* hit = bindings.find_event(platformer_events::player_hit);
  REQUIRE(hit != nullptr);
  CHECK(sound_names_of(hit->reactions) ==
        std::vector<std::string>{std::string(sound_names::explosion)});
}

TEST_CASE("a new shooter scene's shot and enemy sounds are bound to their "
          "events",
          "[events][seed]") {
  const EventBindingLibrary bindings =
      simple_shooter_factory::create_default_event_bindings();

  REQUIRE(bindings.events.size() == 2);
  CHECK(bindings.states.empty());

  const EventBinding* fired =
      bindings.find_event(simple_shooter_events::player_fired);
  REQUIRE(fired != nullptr);
  CHECK(sound_names_of(fired->reactions) ==
        std::vector<std::string>{std::string(sound_names::shoot)});

  const EventBinding* destroyed =
      bindings.find_event(simple_shooter_events::enemy_destroyed);
  REQUIRE(destroyed != nullptr);
  CHECK(sound_names_of(destroyed->reactions) ==
        std::vector<std::string>{std::string(sound_names::explosion)});
}

TEST_CASE("a new artillery scene's hit sound is bound to its tank hit event",
          "[events][seed]") {
  const EventBindingLibrary bindings =
      artillery_factory::create_default_event_bindings();

  const EventBinding* hit = bindings.find_event(artillery_events::tank_hit);
  REQUIRE(hit != nullptr);
  CHECK(sound_names_of(hit->reactions) ==
        std::vector<std::string>{std::string(sound_names::explosion)});
}

TEST_CASE("a seeded hook leaves the state's sprite untouched",
          "[state][hooks][seed]") {
  EventBindingLibrary bindings =
      artillery_factory::create_default_event_bindings();
  GameObject object = make_object(1);
  object.runtime.state = std::string(artillery_states::shot_in_flight);

  apply_state_sprite(object, bindings);

  CHECK_FALSE(object.runtime.sprite_sheet_override.has_value());
}
