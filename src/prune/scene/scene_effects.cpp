#include "prune/scene/scene_effects.hpp"

#include <algorithm>
#include <cmath>

namespace prune {

  float advance_fade(BackgroundFade& fade, float dt) noexcept {
    fade.elapsed += std::max(dt, 0.0f);

    if (fade_finished(fade)) {
      return fade.to_alpha;
    }

    const float progress = fade.elapsed / fade.seconds;
    return fade.from_alpha + (fade.to_alpha - fade.from_alpha) * progress;
  }

  bool fade_finished(const BackgroundFade& fade) noexcept {
    return fade.elapsed >= fade.seconds;
  }

  void start_background_fade(SceneEffects& effects, const FadeBackground& fade,
                             bool preview) noexcept {
    const FadeBackground clamped = clamp_fade(fade);

    effects.background_alpha = clamped.from_alpha;
    effects.background_fade = BackgroundFade{
        .from_alpha = clamped.from_alpha,
        .to_alpha = clamped.to_alpha,
        .seconds = clamped.seconds,
        .elapsed = 0.0f,
        .preview = preview,
    };
  }

  float flash_alpha(const ScreenFlash& flash) noexcept {
    if (flash_finished(flash)) {
      return 0.0f;
    }

    return flash.strength * (1.0f - flash.elapsed / flash.seconds);
  }

  bool flash_finished(const ScreenFlash& flash) noexcept {
    return flash.elapsed >= flash.seconds;
  }

  void start_screen_flash(SceneEffects& effects, const FlashScreen& flash,
                          bool preview) noexcept {
    const FlashScreen clamped = clamp_flash(flash);

    effects.flash = ScreenFlash{
        .color = clamped.color,
        .strength = clamped.strength,
        .seconds = clamped.seconds,
        .elapsed = 0.0f,
        .cover_hud = clamped.cover_hud,
        .preview = preview,
    };
  }

  namespace {

    void advance_background_fade(SceneEffects& effects, float dt) noexcept {
      if (!effects.background_fade) {
        return;
      }

      BackgroundFade& fade = *effects.background_fade;
      effects.background_alpha = advance_fade(fade, dt);

      if (!fade_finished(fade)) {
        return;
      }

      if (fade.preview) {
        effects.background_alpha = 1.0f;
      }

      effects.background_fade.reset();
    }

    void advance_screen_flash(SceneEffects& effects, float dt) noexcept {
      if (!effects.flash) {
        return;
      }

      effects.flash->elapsed += std::max(dt, 0.0f);

      if (flash_finished(*effects.flash)) {
        effects.flash.reset();
      }
    }

  } // namespace

  void advance_effects(SceneEffects& effects, float dt) noexcept {
    advance_background_fade(effects, dt);
    advance_screen_flash(effects, dt);
  }

  bool has_preview_effect(const SceneEffects& effects) noexcept {
    return (effects.background_fade && effects.background_fade->preview) ||
           (effects.flash && effects.flash->preview);
  }

  std::uint8_t unit_to_byte(float value) noexcept {
    if (!std::isfinite(value)) {
      return 255;
    }

    const float clamped = std::clamp(value, 0.0f, 1.0f);
    return static_cast<std::uint8_t>(std::lround(clamped * 255.0f));
  }

} // namespace prune
