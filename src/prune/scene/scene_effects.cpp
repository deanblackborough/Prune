#include "prune/scene/scene_effects.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace prune {

  float advance_fade(AlphaFade& fade, float dt) noexcept {
    fade.elapsed += std::max(dt, 0.0f);
    return fade_alpha(fade);
  }

  float fade_alpha(const AlphaFade& fade) noexcept {
    if (fade_finished(fade)) {
      return fade.to_alpha;
    }

    const float progress = fade.elapsed / fade.seconds;
    return fade.from_alpha + (fade.to_alpha - fade.from_alpha) * progress;
  }

  bool fade_finished(const AlphaFade& fade) noexcept {
    return fade.elapsed >= fade.seconds;
  }

  void start_background_fade(SceneEffects& effects, const FadeBackground& fade,
                             bool preview) noexcept {
    const FadeBackground clamped = clamp_fade(fade);

    effects.background_alpha = clamped.from_alpha;
    effects.background_fade = AlphaFade{
        .from_alpha = clamped.from_alpha,
        .to_alpha = clamped.to_alpha,
        .seconds = clamped.seconds,
        .elapsed = 0.0f,
        .preview = preview,
    };
  }

  void start_screen_fade(SceneEffects& effects, const FadeScreen& fade,
                         bool preview) noexcept {
    const FadeScreen clamped = clamp_screen_fade(fade);

    effects.screen_fade = ScreenFade{
        .color = clamped.color,
        .cover_hud = clamped.cover_hud,
        .fade =
            AlphaFade{
                .from_alpha = clamped.from_alpha,
                .to_alpha = clamped.to_alpha,
                .seconds = clamped.seconds,
                .elapsed = 0.0f,
                .preview = preview,
            },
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

  bool shake_finished(const ScreenShake& shake) noexcept {
    return shake.elapsed >= shake.seconds;
  }

  ShakeOffset shake_offset(const ScreenShake& shake) noexcept {
    if (shake_finished(shake)) {
      return ShakeOffset{};
    }

    constexpr float two_pi = 2.0f * std::numbers::pi_v<float>;
    const float remaining = 1.0f - shake.elapsed / shake.seconds;
    const float amplitude = shake.strength * remaining;

    return ShakeOffset{
        .x = amplitude * std::cos(two_pi * k_shake_x_hertz * shake.elapsed),
        .y = amplitude * std::cos(two_pi * k_shake_y_hertz * shake.elapsed +
                                  k_shake_y_phase_radians),
    };
  }

  void start_screen_shake(SceneEffects& effects, const ShakeScreen& shake,
                          bool preview) noexcept {
    const ShakeScreen clamped = clamp_shake(shake);

    effects.shake = ScreenShake{
        .strength = clamped.strength,
        .seconds = clamped.seconds,
        .elapsed = 0.0f,
        .preview = preview,
    };
  }

  namespace {

    void advance_background_fade(SceneEffects& effects, float dt) noexcept {
      if (!effects.background_fade) {
        return;
      }

      AlphaFade& fade = *effects.background_fade;
      effects.background_alpha = advance_fade(fade, dt);

      if (!fade_finished(fade)) {
        return;
      }

      if (fade.preview) {
        effects.background_alpha = 1.0f;
      }

      effects.background_fade.reset();
    }

    void advance_screen_fade(SceneEffects& effects, float dt) noexcept {
      if (!effects.screen_fade) {
        return;
      }

      AlphaFade& fade = effects.screen_fade->fade;

      if (fade_finished(fade)) {
        return;
      }

      static_cast<void>(advance_fade(fade, dt));

      if (fade.preview && fade_finished(fade)) {
        effects.screen_fade.reset();
      }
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

    void advance_screen_shake(SceneEffects& effects, float dt) noexcept {
      if (!effects.shake) {
        return;
      }

      effects.shake->elapsed += std::max(dt, 0.0f);

      if (shake_finished(*effects.shake)) {
        effects.shake.reset();
      }
    }

  } // namespace

  void advance_effects(SceneEffects& effects, float dt) noexcept {
    advance_background_fade(effects, dt);
    advance_screen_fade(effects, dt);
    advance_screen_flash(effects, dt);
    advance_screen_shake(effects, dt);
  }

  bool has_preview_effect(const SceneEffects& effects) noexcept {
    return (effects.background_fade && effects.background_fade->preview) ||
           (effects.screen_fade && effects.screen_fade->fade.preview) ||
           (effects.flash && effects.flash->preview) ||
           (effects.shake && effects.shake->preview);
  }

  std::uint8_t unit_to_byte(float value) noexcept {
    if (!std::isfinite(value)) {
      return 255;
    }

    const float clamped = std::clamp(value, 0.0f, 1.0f);
    return static_cast<std::uint8_t>(std::lround(clamped * 255.0f));
  }

} // namespace prune
