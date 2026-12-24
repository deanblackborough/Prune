#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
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

  CHECK(has_preview_effect(effects));

  advance_effects(effects, 0.5f);
  CHECK(effects.background_alpha == Approx(0.5f));
  CHECK(has_preview_effect(effects));

  advance_effects(effects, 0.5f);
  CHECK(effects == SceneEffects{});
  CHECK_FALSE(has_preview_effect(effects));
}

TEST_CASE("a running fade is not a preview", "[effects][fade][preview]") {
  CHECK_FALSE(has_preview_effect(started_fade(0.0f, 1.0f, 1.0f, false)));
  CHECK_FALSE(has_preview_effect(SceneEffects{}));
}

TEST_CASE("advance_fade reports the alpha for the time that has passed",
          "[effects][fade]") {
  AlphaFade fade{.from_alpha = 0.0f, .to_alpha = 1.0f, .seconds = 4.0f};

  CHECK(advance_fade(fade, 1.0f) == Approx(0.25f));
  CHECK(advance_fade(fade, 1.0f) == Approx(0.5f));
  CHECK_FALSE(fade_finished(fade));
  CHECK(advance_fade(fade, 2.0f) == 1.0f);
  CHECK(fade_finished(fade));
}

TEST_CASE("applying a fade reaction starts the fade", "[effects][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;
  GameObjectManager objects;

  apply_reaction({effects, sounds, objects},
                 Reaction{FadeBackground{0.0f, 1.0f, 2.0f}},
                 k_invalid_game_object_id, false);

  CHECK(effects.background_alpha == 0.0f);
  REQUIRE(effects.background_fade.has_value());
  CHECK_FALSE(effects.background_fade->preview);

  apply_reaction({effects, sounds, objects},
                 Reaction{FadeBackground{0.0f, 1.0f, 2.0f}},
                 k_invalid_game_object_id, true);
  CHECK(effects.background_fade->preview);
  CHECK(sounds.pending().empty());
}

TEST_CASE("a flash's values are clamped when it starts", "[effects][flash]") {
  SceneEffects effects;
  start_screen_flash(effects,
                     FlashScreen{.color = {-1.0f, 0.5f, 7.0f},
                                 .strength = 4.0f,
                                 .seconds = 0.0f,
                                 .cover_hud = true},
                     false);

  REQUIRE(effects.flash.has_value());
  CHECK(effects.flash->color == std::array<float, 3>{0.0f, 0.5f, 1.0f});
  CHECK(effects.flash->strength == k_max_fade_alpha);
  CHECK(effects.flash->seconds == k_min_flash_seconds);
  CHECK(effects.flash->cover_hud);
  CHECK(effects.flash->elapsed == 0.0f);
  CHECK_FALSE(effects.flash->preview);
}

TEST_CASE("a flash fades from its strength to nothing and then clears",
          "[effects][flash]") {
  SceneEffects effects;
  start_screen_flash(effects, FlashScreen{.strength = 0.8f, .seconds = 2.0f},
                     false);

  CHECK(flash_alpha(*effects.flash) == Approx(0.8f));

  advance_effects(effects, 0.5f);
  REQUIRE(effects.flash.has_value());
  CHECK(flash_alpha(*effects.flash) == Approx(0.6f));

  advance_effects(effects, 1.0f);
  REQUIRE(effects.flash.has_value());
  CHECK(flash_alpha(*effects.flash) == Approx(0.2f));

  advance_effects(effects, 0.5f);
  CHECK_FALSE(effects.flash.has_value());
  CHECK(effects == SceneEffects{});
}

TEST_CASE("a long frame ends a flash and a negative one does not rewind it",
          "[effects][flash]") {
  SceneEffects effects;
  start_screen_flash(effects, FlashScreen{.seconds = 1.0f}, false);

  advance_effects(effects, 0.25f);
  advance_effects(effects, -5.0f);
  REQUIRE(effects.flash.has_value());
  CHECK(effects.flash->elapsed == 0.25f);

  advance_effects(effects, 100.0f);
  CHECK_FALSE(effects.flash.has_value());
}

TEST_CASE("a new flash replaces a running one", "[effects][flash]") {
  SceneEffects effects;
  start_screen_flash(effects, FlashScreen{.seconds = 2.0f}, false);
  advance_effects(effects, 1.0f);

  start_screen_flash(effects, FlashScreen{.color = {1.0f, 0.0f, 0.0f}}, false);

  REQUIRE(effects.flash.has_value());
  CHECK(effects.flash->elapsed == 0.0f);
  CHECK(effects.flash->color == std::array<float, 3>{1.0f, 0.0f, 0.0f});
}

TEST_CASE("a flash and a background fade run side by side",
          "[effects][flash][fade]") {
  SceneEffects effects = started_fade(0.0f, 1.0f, 4.0f);
  start_screen_flash(effects, FlashScreen{.seconds = 1.0f}, false);

  advance_effects(effects, 1.0f);

  CHECK_FALSE(effects.flash.has_value());
  REQUIRE(effects.background_fade.has_value());
  CHECK(effects.background_alpha == Approx(0.25f));

  start_screen_flash(effects, FlashScreen{.seconds = 5.0f}, false);
  advance_effects(effects, 3.0f);

  CHECK_FALSE(effects.background_fade.has_value());
  CHECK(effects.background_alpha == 1.0f);
  REQUIRE(effects.flash.has_value());
}

TEST_CASE("a preview flash is a preview effect until it finishes",
          "[effects][flash][preview]") {
  SceneEffects effects;
  start_screen_flash(effects, FlashScreen{.seconds = 1.0f}, true);

  CHECK(has_preview_effect(effects));

  advance_effects(effects, 0.5f);
  CHECK(has_preview_effect(effects));

  advance_effects(effects, 0.5f);
  CHECK_FALSE(has_preview_effect(effects));
  CHECK(effects == SceneEffects{});

  start_screen_flash(effects, FlashScreen{}, false);
  CHECK_FALSE(has_preview_effect(effects));
}

TEST_CASE("a finished preview fade leaves a running preview flash alone",
          "[effects][flash][preview]") {
  SceneEffects effects = started_fade(0.0f, 1.0f, 1.0f, true);
  start_screen_flash(effects, FlashScreen{.seconds = 3.0f}, true);

  advance_effects(effects, 1.0f);

  CHECK_FALSE(effects.background_fade.has_value());
  CHECK(effects.background_alpha == 1.0f);
  CHECK(effects.flash.has_value());
  CHECK(has_preview_effect(effects));
}

TEST_CASE("applying a flash reaction starts the flash", "[effects][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;
  GameObjectManager objects;

  apply_reaction({effects, sounds, objects},
                 Reaction{FlashScreen{.color = {1.0f, 0.0f, 0.0f},
                                      .strength = 0.5f,
                                      .seconds = 1.5f,
                                      .cover_hud = true}},
                 k_invalid_game_object_id, false);

  REQUIRE(effects.flash.has_value());
  CHECK(effects.flash->color == std::array<float, 3>{1.0f, 0.0f, 0.0f});
  CHECK(effects.flash->strength == 0.5f);
  CHECK(effects.flash->seconds == 1.5f);
  CHECK(effects.flash->cover_hud);
  CHECK_FALSE(effects.flash->preview);
  CHECK_FALSE(effects.background_fade.has_value());
  CHECK(sounds.pending().empty());

  apply_reaction({effects, sounds, objects}, Reaction{FlashScreen{}},
                 k_invalid_game_object_id, true);
  CHECK(effects.flash->preview);
}

TEST_CASE("the flash reaction is listed, labelled and made by its kind",
          "[effects][reaction]") {
  CHECK(reaction_kind_id(Reaction{FlashScreen{}}) == "flash_screen");
  CHECK(reaction_label(Reaction{FlashScreen{}}) == "Flash screen");

  const std::optional<Reaction> made = make_default_reaction("flash_screen");
  REQUIRE(made.has_value());
  CHECK(std::get<FlashScreen>(*made) == FlashScreen{});

  CHECK(std::ranges::find(reaction_kinds, flash_screen_kind,
                          &ReactionKind::id) != reaction_kinds.end());
}

TEST_CASE("the flash defaults leave the HUD uncovered", "[effects][flash]") {
  const FlashScreen flash;

  CHECK_FALSE(flash.cover_hud);
  CHECK(flash.color == std::array<float, 3>{1.0f, 1.0f, 1.0f});
  CHECK(flash.strength == k_default_flash_strength);
  CHECK(flash.seconds == k_default_flash_seconds);
}

TEST_CASE("a screen fade's values are clamped when it starts",
          "[effects][screenfade]") {
  SceneEffects effects;
  start_screen_fade(effects,
                    FadeScreen{.color = {-1.0f, 0.5f, 7.0f},
                               .from_alpha = -3.0f,
                               .to_alpha = 8.0f,
                               .seconds = 0.0f,
                               .cover_hud = true},
                    false);

  REQUIRE(effects.screen_fade.has_value());
  CHECK(effects.screen_fade->color == std::array<float, 3>{0.0f, 0.5f, 1.0f});
  CHECK(effects.screen_fade->cover_hud);
  CHECK(effects.screen_fade->fade.from_alpha == k_min_fade_alpha);
  CHECK(effects.screen_fade->fade.to_alpha == k_max_fade_alpha);
  CHECK(effects.screen_fade->fade.seconds == k_min_fade_seconds);
  CHECK(effects.screen_fade->fade.elapsed == 0.0f);
  CHECK_FALSE(effects.screen_fade->fade.preview);
}

TEST_CASE("a screen fade moves to its target and holds it",
          "[effects][screenfade]") {
  SceneEffects effects;
  start_screen_fade(effects, FadeScreen{.seconds = 2.0f}, false);

  CHECK(fade_alpha(effects.screen_fade->fade) == 0.0f);

  advance_effects(effects, 0.5f);
  CHECK(fade_alpha(effects.screen_fade->fade) == Approx(0.25f));

  advance_effects(effects, 1.5f);
  REQUIRE(effects.screen_fade.has_value());
  CHECK(fade_finished(effects.screen_fade->fade));
  CHECK(fade_alpha(effects.screen_fade->fade) == 1.0f);

  advance_effects(effects, 100.0f);
  advance_effects(effects, 100.0f);
  REQUIRE(effects.screen_fade.has_value());
  CHECK(fade_alpha(effects.screen_fade->fade) == 1.0f);
  CHECK(effects.screen_fade->fade.elapsed == 2.0f);
}

TEST_CASE("a new screen fade replaces the old one, colour and all",
          "[effects][screenfade]") {
  SceneEffects effects;
  start_screen_fade(effects, FadeScreen{.seconds = 2.0f}, false);
  advance_effects(effects, 5.0f);

  start_screen_fade(effects,
                    FadeScreen{.color = {1.0f, 1.0f, 1.0f},
                               .from_alpha = 1.0f,
                               .to_alpha = 0.0f,
                               .seconds = 1.0f},
                    false);

  REQUIRE(effects.screen_fade.has_value());
  CHECK(effects.screen_fade->color == std::array<float, 3>{1.0f, 1.0f, 1.0f});
  CHECK(effects.screen_fade->fade.elapsed == 0.0f);
  CHECK(fade_alpha(effects.screen_fade->fade) == 1.0f);
}

TEST_CASE("a preview screen fade clears itself when it finishes",
          "[effects][screenfade][preview]") {
  SceneEffects effects;
  start_screen_fade(effects, FadeScreen{.seconds = 1.0f}, true);

  CHECK(has_preview_effect(effects));

  advance_effects(effects, 0.5f);
  CHECK(has_preview_effect(effects));

  advance_effects(effects, 0.5f);
  CHECK(effects == SceneEffects{});
  CHECK_FALSE(has_preview_effect(effects));

  start_screen_fade(effects, FadeScreen{.seconds = 1.0f}, false);
  CHECK_FALSE(has_preview_effect(effects));
}

TEST_CASE("the screen fade, the flash and the background fade are independent",
          "[effects][screenfade][flash][fade]") {
  SceneEffects effects = started_fade(0.0f, 1.0f, 10.0f);
  start_screen_fade(effects, FadeScreen{.seconds = 2.0f}, false);
  start_screen_flash(effects, FlashScreen{.seconds = 1.0f}, false);

  advance_effects(effects, 1.0f);
  CHECK_FALSE(effects.flash.has_value());
  REQUIRE(effects.screen_fade.has_value());
  CHECK(fade_alpha(effects.screen_fade->fade) == Approx(0.5f));
  CHECK(effects.background_alpha == Approx(0.1f));

  advance_effects(effects, 1.0f);
  REQUIRE(effects.screen_fade.has_value());
  CHECK(fade_alpha(effects.screen_fade->fade) == 1.0f);
  REQUIRE(effects.background_fade.has_value());
}

TEST_CASE("a finished preview flash leaves a held screen fade alone",
          "[effects][screenfade][flash][preview]") {
  SceneEffects effects;
  start_screen_fade(effects, FadeScreen{.seconds = 1.0f}, false);
  start_screen_flash(effects, FlashScreen{.seconds = 0.5f}, true);

  advance_effects(effects, 1.0f);

  CHECK_FALSE(effects.flash.has_value());
  REQUIRE(effects.screen_fade.has_value());
  CHECK(fade_alpha(effects.screen_fade->fade) == 1.0f);
  CHECK_FALSE(has_preview_effect(effects));
}

TEST_CASE("applying a screen fade reaction starts the fade",
          "[effects][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;
  GameObjectManager objects;

  apply_reaction({effects, sounds, objects},
                 Reaction{FadeScreen{.color = {0.0f, 0.0f, 1.0f},
                                     .from_alpha = 0.25f,
                                     .to_alpha = 0.75f,
                                     .seconds = 3.0f,
                                     .cover_hud = true}},
                 k_invalid_game_object_id, false);

  REQUIRE(effects.screen_fade.has_value());
  CHECK(effects.screen_fade->color == std::array<float, 3>{0.0f, 0.0f, 1.0f});
  CHECK(effects.screen_fade->cover_hud);
  CHECK(effects.screen_fade->fade.from_alpha == 0.25f);
  CHECK(effects.screen_fade->fade.to_alpha == 0.75f);
  CHECK(effects.screen_fade->fade.seconds == 3.0f);
  CHECK_FALSE(effects.screen_fade->fade.preview);
  CHECK_FALSE(effects.flash.has_value());
  CHECK_FALSE(effects.background_fade.has_value());
  CHECK(sounds.pending().empty());

  apply_reaction({effects, sounds, objects}, Reaction{FadeScreen{}},
                 k_invalid_game_object_id, true);
  CHECK(effects.screen_fade->fade.preview);
}

TEST_CASE("the screen fade reaction is listed, labelled and made by its kind",
          "[effects][reaction]") {
  CHECK(reaction_kind_id(Reaction{FadeScreen{}}) == "fade_screen");
  CHECK(reaction_label(Reaction{FadeScreen{}}) == "Fade screen");

  const std::optional<Reaction> made = make_default_reaction("fade_screen");
  REQUIRE(made.has_value());
  CHECK(std::get<FadeScreen>(*made) == FadeScreen{});

  CHECK(std::ranges::find(reaction_kinds, fade_screen_kind,
                          &ReactionKind::id) != reaction_kinds.end());
}

TEST_CASE("a screen fade starts black, clear to opaque, and under the HUD",
          "[effects][screenfade]") {
  const FadeScreen fade;

  CHECK(fade.color == std::array<float, 3>{0.0f, 0.0f, 0.0f});
  CHECK(fade.from_alpha == k_min_fade_alpha);
  CHECK(fade.to_alpha == k_max_fade_alpha);
  CHECK(fade.seconds == k_default_fade_seconds);
  CHECK_FALSE(fade.cover_hud);
}

TEST_CASE("a shake's values are clamped when it starts", "[effects][shake]") {
  SceneEffects effects;
  start_screen_shake(effects, ShakeScreen{.strength = 500.0f, .seconds = 0.0f},
                     false);

  REQUIRE(effects.shake.has_value());
  CHECK(effects.shake->strength == k_max_shake_pixels);
  CHECK(effects.shake->seconds == k_min_shake_seconds);
  CHECK(effects.shake->elapsed == 0.0f);
  CHECK_FALSE(effects.shake->preview);

  start_screen_shake(effects, ShakeScreen{.strength = -3.0f, .seconds = 900.0f},
                     false);
  CHECK(effects.shake->strength == k_min_shake_pixels);
  CHECK(effects.shake->seconds == k_max_shake_seconds);
}

TEST_CASE("a shake starts with a full-strength jolt along x",
          "[effects][shake]") {
  const ScreenShake shake{.strength = 10.0f, .seconds = 1.0f};
  const ShakeOffset offset = shake_offset(shake);

  CHECK(offset.x == 10.0f);
  CHECK(offset.y == Approx(10.0f * std::cos(k_shake_y_phase_radians)));
}

TEST_CASE("a shake is a fixed function of how long it has run",
          "[effects][shake]") {
  const ScreenShake halfway{
      .strength = 10.0f, .seconds = 1.0f, .elapsed = 0.5f};
  const ShakeOffset offset = shake_offset(halfway);

  CHECK(offset.x == Approx(-5.0f).margin(0.001));
  CHECK(offset.y ==
        Approx(-5.0f * std::cos(k_shake_y_phase_radians)).margin(0.001));
  CHECK(shake_offset(halfway) == offset);
}

TEST_CASE("a shake never leaves its shrinking envelope", "[effects][shake]") {
  ScreenShake shake{.strength = 20.0f, .seconds = 2.0f};

  for (int step = 0; step < 200; ++step) {
    shake.elapsed = static_cast<float>(step) * 0.01f;
    const float envelope = shake.strength * (1.0f - shake.elapsed / 2.0f);
    const ShakeOffset offset = shake_offset(shake);

    CHECK(std::abs(offset.x) <= envelope + 0.001f);
    CHECK(std::abs(offset.y) <= envelope + 0.001f);
  }
}

TEST_CASE("a shake's offset does not depend on how the time was sliced",
          "[effects][shake]") {
  SceneEffects steps;
  SceneEffects once;
  start_screen_shake(steps, ShakeScreen{.strength = 12.0f, .seconds = 2.0f},
                     false);
  start_screen_shake(once, ShakeScreen{.strength = 12.0f, .seconds = 2.0f},
                     false);

  for (int i = 0; i < 10; ++i) {
    advance_effects(steps, 0.05f);
  }
  advance_effects(once, 0.5f);

  const ShakeOffset a = shake_offset(*steps.shake);
  const ShakeOffset b = shake_offset(*once.shake);
  CHECK(a.x == Approx(b.x).margin(0.01));
  CHECK(a.y == Approx(b.y).margin(0.01));
}

TEST_CASE("a shake ends and clears itself, even on a long or negative frame",
          "[effects][shake]") {
  SceneEffects effects;
  start_screen_shake(effects, ShakeScreen{.seconds = 1.0f}, false);

  advance_effects(effects, 0.5f);
  CHECK(effects.shake.has_value());

  advance_effects(effects, -3.0f);
  REQUIRE(effects.shake.has_value());
  CHECK(effects.shake->elapsed == 0.5f);

  advance_effects(effects, 0.5f);
  CHECK(effects == SceneEffects{});

  start_screen_shake(effects, ShakeScreen{.seconds = 1.0f}, false);
  advance_effects(effects, 1000.0f);
  CHECK(effects == SceneEffects{});

  const ScreenShake finished{
      .strength = 10.0f, .seconds = 1.0f, .elapsed = 1.0f};
  CHECK(shake_finished(finished));
  CHECK(shake_offset(finished) == ShakeOffset{});
}

TEST_CASE("a new shake replaces a running one", "[effects][shake]") {
  SceneEffects effects;
  start_screen_shake(effects, ShakeScreen{.strength = 10.0f, .seconds = 2.0f},
                     false);
  advance_effects(effects, 1.5f);

  start_screen_shake(effects, ShakeScreen{.strength = 30.0f, .seconds = 1.0f},
                     false);

  REQUIRE(effects.shake.has_value());
  CHECK(effects.shake->strength == 30.0f);
  CHECK(effects.shake->seconds == 1.0f);
  CHECK(effects.shake->elapsed == 0.0f);
}

TEST_CASE("a preview shake keeps the scene updating and then clears itself",
          "[effects][shake][preview]") {
  SceneEffects effects;
  start_screen_shake(effects, ShakeScreen{.seconds = 1.0f}, true);
  CHECK(has_preview_effect(effects));

  advance_effects(effects, 0.5f);
  CHECK(has_preview_effect(effects));

  advance_effects(effects, 0.5f);
  CHECK(effects == SceneEffects{});
  CHECK_FALSE(has_preview_effect(effects));

  start_screen_shake(effects, ShakeScreen{.seconds = 1.0f}, false);
  CHECK_FALSE(has_preview_effect(effects));
}

TEST_CASE("a shake runs alongside the fades and the flash without clearing "
          "them",
          "[effects][shake][flash][fade][screenfade]") {
  SceneEffects effects = started_fade(0.0f, 1.0f, 10.0f);
  start_screen_fade(effects, FadeScreen{.seconds = 2.0f}, false);
  start_screen_flash(effects, FlashScreen{.seconds = 5.0f}, false);
  start_screen_shake(effects, ShakeScreen{.seconds = 0.5f}, false);

  advance_effects(effects, 1.0f);

  CHECK_FALSE(effects.shake.has_value());
  CHECK(effects.flash.has_value());
  CHECK(effects.screen_fade.has_value());
  CHECK(effects.background_fade.has_value());

  start_screen_shake(effects, ShakeScreen{.seconds = 5.0f}, true);
  advance_effects(effects, 1.0f);
  CHECK(effects.shake.has_value());
  CHECK(effects.screen_fade.has_value());
}

TEST_CASE("a finished preview shake leaves a held screen fade alone",
          "[effects][shake][screenfade][preview]") {
  SceneEffects effects;
  start_screen_fade(effects, FadeScreen{.seconds = 1.0f}, false);
  start_screen_shake(effects, ShakeScreen{.seconds = 0.5f}, true);

  advance_effects(effects, 1.0f);

  CHECK_FALSE(effects.shake.has_value());
  REQUIRE(effects.screen_fade.has_value());
  CHECK(fade_alpha(effects.screen_fade->fade) == 1.0f);
  CHECK_FALSE(has_preview_effect(effects));
}

TEST_CASE("applying a shake reaction starts the shake", "[effects][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;
  GameObjectManager objects;

  apply_reaction({effects, sounds, objects},
                 Reaction{ShakeScreen{.strength = 20.0f, .seconds = 1.5f}},
                 k_invalid_game_object_id, false);

  REQUIRE(effects.shake.has_value());
  CHECK(effects.shake->strength == 20.0f);
  CHECK(effects.shake->seconds == 1.5f);
  CHECK_FALSE(effects.shake->preview);
  CHECK_FALSE(effects.flash.has_value());
  CHECK_FALSE(effects.screen_fade.has_value());
  CHECK_FALSE(effects.background_fade.has_value());
  CHECK(sounds.pending().empty());

  apply_reaction({effects, sounds, objects}, Reaction{ShakeScreen{}},
                 k_invalid_game_object_id, true);
  CHECK(effects.shake->preview);
}

TEST_CASE("the shake reaction is listed, labelled and made by its kind",
          "[effects][reaction]") {
  CHECK(reaction_kind_id(Reaction{ShakeScreen{}}) == "shake_screen");
  CHECK(reaction_label(Reaction{ShakeScreen{}}) == "Shake screen");

  const std::optional<Reaction> made = make_default_reaction("shake_screen");
  REQUIRE(made.has_value());
  CHECK(std::get<ShakeScreen>(*made) == ShakeScreen{});

  CHECK(std::ranges::find(reaction_kinds, shake_screen_kind,
                          &ReactionKind::id) != reaction_kinds.end());
}

TEST_CASE("a shake starts as a short, small jolt", "[effects][shake]") {
  const ShakeScreen shake;

  CHECK(shake.strength == k_default_shake_pixels);
  CHECK(shake.seconds == k_default_shake_seconds);
  CHECK(shake.strength >= k_min_shake_pixels);
  CHECK(shake.strength <= k_max_shake_pixels);
}

TEST_CASE("a unit value maps to a colour or alpha byte", "[effects][alpha]") {
  CHECK(unit_to_byte(0.0f) == 0);
  CHECK(unit_to_byte(1.0f) == 255);
}

TEST_CASE("the background alpha maps to a texture alpha byte",
          "[effects][alpha]") {
  CHECK(unit_to_byte(0.0f) == 0);
  CHECK(unit_to_byte(1.0f) == 255);
  CHECK(unit_to_byte(0.5f) == 128);
  CHECK(unit_to_byte(0.25f) == 64);
  CHECK(unit_to_byte(-1.0f) == 0);
  CHECK(unit_to_byte(3.0f) == 255);
  CHECK(unit_to_byte(std::numeric_limits<float>::quiet_NaN()) == 255);
  CHECK(unit_to_byte(std::numeric_limits<float>::infinity()) == 255);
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

  const std::vector<DispatchedReaction> reactions =
      reactions_for_events(queue.pending(), bindings);

  REQUIRE(reactions.size() == 3);
  CHECK(std::get<FadeBackground>(reactions[0].reaction).to_alpha == 0.1f);
  CHECK(std::get<FadeBackground>(reactions[1].reaction).to_alpha == 0.2f);
  CHECK(std::get<FadeBackground>(reactions[2].reaction).to_alpha == 0.3f);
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

  const std::vector<DispatchedReaction> reactions =
      reactions_for_events(queue.pending(), bindings);

  REQUIRE(reactions.size() == 1);
  CHECK(std::get<FadeBackground>(reactions[0].reaction).to_alpha == 0.5f);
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

  const std::vector<DispatchedReaction> reactions =
      reactions_for_events(queue.pending(), bindings);

  REQUIRE(reactions.size() == 3);
  CHECK(std::get<FadeBackground>(reactions[0].reaction).to_alpha == 0.9f);
  CHECK(std::get<FadeBackground>(reactions[1].reaction).to_alpha == 0.1f);
  CHECK(std::get<FadeBackground>(reactions[2].reaction).to_alpha == 0.9f);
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
