#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "prune/scene/reactions.hpp"

namespace prune {

  struct AlphaFade {
    float from_alpha = k_min_fade_alpha;
    float to_alpha = k_max_fade_alpha;
    float seconds = k_default_fade_seconds;
    float elapsed = 0.0f;
    bool preview = false;

    [[nodiscard]] bool operator==(const AlphaFade&) const = default;
  };

  struct ScreenFade {
    std::array<float, 3> color{0.0f, 0.0f, 0.0f};
    bool cover_hud = false;
    AlphaFade fade;

    [[nodiscard]] bool operator==(const ScreenFade&) const = default;
  };

  struct ScreenFlash {
    std::array<float, 3> color{1.0f, 1.0f, 1.0f};
    float strength = k_default_flash_strength;
    float seconds = k_default_flash_seconds;
    float elapsed = 0.0f;
    bool cover_hud = false;
    bool preview = false;

    [[nodiscard]] bool operator==(const ScreenFlash&) const = default;
  };

  struct ScreenShake {
    float strength = k_default_shake_pixels;
    float seconds = k_default_shake_seconds;
    float elapsed = 0.0f;
    bool preview = false;

    [[nodiscard]] bool operator==(const ScreenShake&) const = default;
  };

  struct ShakeOffset {
    float x = 0.0f;
    float y = 0.0f;

    [[nodiscard]] bool operator==(const ShakeOffset&) const = default;
  };

  struct SceneEffects {
    float background_alpha = 1.0f;
    std::optional<AlphaFade> background_fade;
    std::optional<ScreenFade> screen_fade;
    std::optional<ScreenFlash> flash;
    std::optional<ScreenShake> shake;

    [[nodiscard]] bool operator==(const SceneEffects&) const = default;
  };

  [[nodiscard]] float advance_fade(AlphaFade& fade, float dt) noexcept;

  [[nodiscard]] float fade_alpha(const AlphaFade& fade) noexcept;

  [[nodiscard]] bool fade_finished(const AlphaFade& fade) noexcept;

  void start_background_fade(SceneEffects& effects, const FadeBackground& fade,
                             bool preview) noexcept;

  void start_screen_fade(SceneEffects& effects, const FadeScreen& fade,
                         bool preview) noexcept;

  [[nodiscard]] float flash_alpha(const ScreenFlash& flash) noexcept;

  [[nodiscard]] bool flash_finished(const ScreenFlash& flash) noexcept;

  void start_screen_flash(SceneEffects& effects, const FlashScreen& flash,
                          bool preview) noexcept;

  [[nodiscard]] bool shake_finished(const ScreenShake& shake) noexcept;

  [[nodiscard]] ShakeOffset shake_offset(const ScreenShake& shake) noexcept;

  void start_screen_shake(SceneEffects& effects, const ShakeScreen& shake,
                          bool preview) noexcept;

  void advance_effects(SceneEffects& effects, float dt) noexcept;

  [[nodiscard]] bool has_preview_effect(const SceneEffects& effects) noexcept;

  [[nodiscard]] std::uint8_t unit_to_byte(float value) noexcept;

} // namespace prune
