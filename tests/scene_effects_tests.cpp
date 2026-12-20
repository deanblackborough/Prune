#include <cmath>
#include <limits>
#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/event_dispatch.hpp"
#include "prune/scene/reaction_executor.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/scene/recent_events.hpp"
#include "prune/scene/scene_effects.hpp"
#include "prune/scene/scene_event.hpp"

namespace {

  using namespace prune;
  using Catch::Approx;

  [[nodiscard]] SceneEffects started_fade(float from, float to, float seconds,
                                          bool preview = false) {
    SceneEffects effects;
    start_background_fade(effects, FadeBackground{from, to, seconds}, preview);
    return effects;
  }

} // namespace

TEST_CASE("a fade starts at its from value and says so at once",
          "[effects][fade]") {
  const SceneEffects effects = started_fade(0.0f, 1.0f, 2.0f);

  CHECK(effects.background_alpha == 0.0f);
  REQUIRE(effects.background_fade.has_value());
  CHECK(effects.background_fade->elapsed == 0.0f);
  CHECK_FALSE(effects.background_fade->preview);

  CHECK(started_fade(0.75f, 0.25f, 2.0f).background_alpha == 0.75f);
}

TEST_CASE("a fade moves in a straight line to its to value and stays there",
          "[effects][fade]") {
  SceneEffects effects = started_fade(0.0f, 1.0f, 2.0f);

  advance_effects(effects, 0.5f);
  CHECK(effects.background_alpha == Approx(0.25f));

  advance_effects(effects, 0.5f);
  CHECK(effects.background_alpha == Approx(0.5f));

  advance_effects(effects, 1.0f);
  CHECK(effects.background_alpha == 1.0f);
  CHECK_FALSE(effects.background_fade.has_value());

  advance_effects(effects, 5.0f);
  CHECK(effects.background_alpha == 1.0f);
}

TEST_CASE("a fade can run downwards", "[effects][fade]") {
  SceneEffects effects = started_fade(1.0f, 0.2f, 1.0f);

  advance_effects(effects, 0.5f);
  CHECK(effects.background_alpha == Approx(0.6f));

  advance_effects(effects, 0.5f);
  CHECK(effects.background_alpha == Approx(0.2f));
}

TEST_CASE("a long frame still lands on the to value", "[effects][fade]") {
  SceneEffects effects = started_fade(0.0f, 0.8f, 1.0f);

  advance_effects(effects, 100.0f);

  CHECK(effects.background_alpha == 0.8f);
  CHECK_FALSE(effects.background_fade.has_value());
}

TEST_CASE("a new fade replaces a running one", "[effects][fade]") {
  SceneEffects effects = started_fade(0.0f, 1.0f, 10.0f);
  advance_effects(effects, 4.0f);
  REQUIRE(effects.background_alpha == Approx(0.4f));

  start_background_fade(effects, FadeBackground{1.0f, 0.0f, 1.0f}, false);

  CHECK(effects.background_alpha == 1.0f);
  REQUIRE(effects.background_fade.has_value());
  CHECK(effects.background_fade->elapsed == 0.0f);
  CHECK(effects.background_fade->to_alpha == 0.0f);

  advance_effects(effects, 0.5f);
  CHECK(effects.background_alpha == Approx(0.5f));
}

TEST_CASE("a fade that has not been given time does not move",
          "[effects][fade]") {
  SceneEffects effects = started_fade(0.0f, 1.0f, 2.0f);

  advance_effects(effects, 0.0f);
  CHECK(effects.background_alpha == 0.0f);

  advance_effects(effects, -3.0f);
  CHECK(effects.background_alpha == 0.0f);
  CHECK(effects.background_fade.has_value());
}

TEST_CASE("effects with no fade running do nothing", "[effects][fade]") {
  SceneEffects effects;

  advance_effects(effects, 1.0f);

  CHECK(effects == SceneEffects{});
}

TEST_CASE("a fade's values are clamped when it starts", "[effects][fade]") {
  const SceneEffects effects = started_fade(-2.0f, 5.0f, 0.0f);

  CHECK(effects.background_alpha == k_min_fade_alpha);
  REQUIRE(effects.background_fade.has_value());
  CHECK(effects.background_fade->to_alpha == k_max_fade_alpha);
  CHECK(effects.background_fade->seconds == k_min_fade_seconds);
}

TEST_CASE("a preview fade clears itself when it finishes",
          "[effects][fade][preview]") {
  SceneEffects effects = started_fade(0.0f, 1.0f, 1.0f, true);

  CHECK(has_preview_fade(effects));

  advance_effects(effects, 0.5f);
  CHECK(effects.background_alpha == Approx(0.5f));
  CHECK(has_preview_fade(effects));

  advance_effects(effects, 0.5f);
  CHECK(effects == SceneEffects{});
  CHECK_FALSE(has_preview_fade(effects));
}

TEST_CASE("a running fade is not a preview", "[effects][fade][preview]") {
  CHECK_FALSE(has_preview_fade(started_fade(0.0f, 1.0f, 1.0f, false)));
  CHECK_FALSE(has_preview_fade(SceneEffects{}));
}

TEST_CASE("advance_fade reports the alpha for the time that has passed",
          "[effects][fade]") {
  BackgroundFade fade{.from_alpha = 0.0f, .to_alpha = 1.0f, .seconds = 4.0f};

  CHECK(advance_fade(fade, 1.0f) == Approx(0.25f));
  CHECK(advance_fade(fade, 1.0f) == Approx(0.5f));
  CHECK_FALSE(fade_finished(fade));
  CHECK(advance_fade(fade, 2.0f) == 1.0f);
  CHECK(fade_finished(fade));
}

TEST_CASE("applying a fade reaction starts the fade", "[effects][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;

  apply_reaction({effects, sounds}, Reaction{FadeBackground{0.0f, 1.0f, 2.0f}},
                 false);

  CHECK(effects.background_alpha == 0.0f);
  REQUIRE(effects.background_fade.has_value());
  CHECK_FALSE(effects.background_fade->preview);

  apply_reaction({effects, sounds}, Reaction{FadeBackground{0.0f, 1.0f, 2.0f}},
                 true);
  CHECK(effects.background_fade->preview);
  CHECK(sounds.pending().empty());
}

TEST_CASE("the background alpha maps to a texture alpha byte",
          "[effects][alpha]") {
  CHECK(background_alpha_mod(0.0f) == 0);
  CHECK(background_alpha_mod(1.0f) == 255);
  CHECK(background_alpha_mod(0.5f) == 128);
  CHECK(background_alpha_mod(0.25f) == 64);
  CHECK(background_alpha_mod(-1.0f) == 0);
  CHECK(background_alpha_mod(3.0f) == 255);
  CHECK(background_alpha_mod(std::numeric_limits<float>::quiet_NaN()) == 255);
  CHECK(background_alpha_mod(std::numeric_limits<float>::infinity()) == 255);
}

TEST_CASE("reactions have a kind, a label and a default", "[reaction]") {
  const Reaction fade{FadeBackground{}};

  CHECK(reaction_kind_id(fade) == "fade_background");
  CHECK(reaction_label(fade) == "Fade background");

  const std::optional<Reaction> made = make_default_reaction("fade_background");
  REQUIRE(made.has_value());
  CHECK(*made == fade);

  CHECK_FALSE(make_default_reaction("explode").has_value());
  CHECK_FALSE(make_default_reaction("").has_value());

  for (const ReactionKind& kind : reaction_kinds) {
    const std::optional<Reaction> reaction = make_default_reaction(kind.id);
    REQUIRE(reaction.has_value());
    CHECK(reaction_kind_id(*reaction) == kind.id);
    CHECK(reaction_label(*reaction) == kind.label);
  }
}

TEST_CASE("a new fade reaction is the one in the plan's example",
          "[reaction]") {
  const FadeBackground fade{};

  CHECK(fade.from_alpha == 0.0f);
  CHECK(fade.to_alpha == 1.0f);
  CHECK(fade.seconds == k_default_fade_seconds);
}

TEST_CASE("an event runs its reactions in order", "[events][dispatch]") {
  EventBindingLibrary bindings;
  EventBinding* binding = bindings.find_or_add_event("test.a");
  REQUIRE(binding != nullptr);
  binding->reactions.push_back(FadeBackground{0.0f, 0.1f, 1.0f});
  binding->reactions.push_back(FadeBackground{0.0f, 0.2f, 1.0f});
  binding->reactions.push_back(FadeBackground{0.0f, 0.3f, 1.0f});

  SceneEventQueue queue;
  queue.emit("test.a");

  const std::vector<Reaction> reactions =
      reactions_for_events(queue.pending(), bindings);

  REQUIRE(reactions.size() == 3);
  CHECK(std::get<FadeBackground>(reactions[0]).to_alpha == 0.1f);
  CHECK(std::get<FadeBackground>(reactions[1]).to_alpha == 0.2f);
  CHECK(std::get<FadeBackground>(reactions[2]).to_alpha == 0.3f);
}

TEST_CASE("an event nothing is bound to does nothing", "[events][dispatch]") {
  EventBindingLibrary bindings;
  bindings.find_or_add_event("test.a")->reactions.push_back(FadeBackground{});

  SceneEventQueue queue;
  queue.emit("test.b");
  queue.emit("scene.started");

  CHECK(reactions_for_events(queue.pending(), bindings).empty());
  CHECK(reactions_for_events({}, bindings).empty());
  CHECK(reactions_for_events(queue.pending(), {}).empty());
}

TEST_CASE("a binding for an event nobody fires is skipped",
          "[events][dispatch]") {
  EventBindingLibrary bindings;
  bindings.find_or_add_event("nothing.fires.this")
      ->reactions.push_back(FadeBackground{});
  bindings.find_or_add_event("test.a")->reactions.push_back(
      FadeBackground{0.0f, 0.5f, 1.0f});

  SceneEventQueue queue;
  queue.emit("test.a");

  const std::vector<Reaction> reactions =
      reactions_for_events(queue.pending(), bindings);

  REQUIRE(reactions.size() == 1);
  CHECK(std::get<FadeBackground>(reactions[0]).to_alpha == 0.5f);
}

TEST_CASE("several events in a tick run in the order they were emitted",
          "[events][dispatch]") {
  EventBindingLibrary bindings;
  bindings.find_or_add_event("test.a")->reactions.push_back(
      FadeBackground{0.0f, 0.1f, 1.0f});
  bindings.find_or_add_event("test.b")->reactions.push_back(
      FadeBackground{0.0f, 0.9f, 1.0f});

  SceneEventQueue queue;
  queue.emit("test.b");
  queue.emit("test.a");
  queue.emit("test.b");

  const std::vector<Reaction> reactions =
      reactions_for_events(queue.pending(), bindings);

  REQUIRE(reactions.size() == 3);
  CHECK(std::get<FadeBackground>(reactions[0]).to_alpha == 0.9f);
  CHECK(std::get<FadeBackground>(reactions[1]).to_alpha == 0.1f);
  CHECK(std::get<FadeBackground>(reactions[2]).to_alpha == 0.9f);
}

TEST_CASE("the recent events keep the latest ones with their time",
          "[events][recent]") {
  RecentEvents recent;

  recent.advance(1.5f);
  recent.record("test.a");
  recent.advance(0.5f);
  recent.record("test.b");

  REQUIRE(recent.entries.size() == 2);
  CHECK(recent.entries[0].id == "test.a");
  CHECK(recent.entries[0].time == 1.5f);
  CHECK(recent.entries[1].time == 2.0f);

  for (std::size_t i = 0; i < k_recent_event_limit + 3; ++i) {
    recent.record("filler " + std::to_string(i));
  }

  CHECK(recent.entries.size() == k_recent_event_limit);
  CHECK(recent.entries.back().id ==
        "filler " + std::to_string(k_recent_event_limit + 2));
}

TEST_CASE("the recent events remember the kind and subject of each entry",
          "[events][recent]") {
  RecentEvents recent;

  recent.record("test.plain");
  recent.record("test.hit", SceneEventKind::Event, "Hero");
  recent.record("test.state", SceneEventKind::StateStart, "Hero");

  REQUIRE(recent.entries.size() == 3);
  CHECK(recent.entries[0].kind == SceneEventKind::Event);
  CHECK(recent.entries[0].subject.empty());
  CHECK(recent.entries[1].kind == SceneEventKind::Event);
  CHECK(recent.entries[1].subject == "Hero");
  CHECK(recent.entries[2].kind == SceneEventKind::StateStart);
  CHECK(recent.entries[2].subject == "Hero");

  recent.clear();
  CHECK(recent.entries.empty());
}

TEST_CASE("an event fired recently can be told from one long ago",
          "[events][recent]") {
  RecentEvents recent;
  recent.record("test.a");

  CHECK(recent.fired_within("test.a", 0.5f));
  CHECK_FALSE(recent.fired_within("test.b", 0.5f));

  recent.advance(0.4f);
  CHECK(recent.fired_within("test.a", 0.5f));

  recent.advance(0.2f);
  CHECK_FALSE(recent.fired_within("test.a", 0.5f));

  recent.record("test.a");
  CHECK(recent.fired_within("test.a", 0.5f));
}

TEST_CASE("clearing the recent events starts the clock again",
          "[events][recent]") {
  RecentEvents recent;
  recent.advance(5.0f);
  recent.record("test.a");

  recent.clear();

  CHECK(recent.entries.empty());
  CHECK(recent.elapsed == 0.0f);
}

TEST_CASE("an event time reads as minutes, seconds and tenths",
          "[events][recent]") {
  CHECK(format_event_time(0.0f) == "0:00.0");
  CHECK(format_event_time(0.04f) == "0:00.0");
  CHECK(format_event_time(0.06f) == "0:00.1");
  CHECK(format_event_time(9.95f) == "0:10.0");
  CHECK(format_event_time(59.96f) == "1:00.0");
  CHECK(format_event_time(125.3f) == "2:05.3");
  CHECK(format_event_time(-4.0f) == "0:00.0");
}
