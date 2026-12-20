#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "prune/scene/reactions.hpp"

namespace prune {

  struct BackgroundFade {
    float from_alpha = k_min_fade_alpha;
    float to_alpha = k_max_fade_alpha;
    float seconds = k_default_fade_seconds;
    float elapsed = 0.0f;
    bool preview = false;

    [[nodiscard]] bool operator==(const BackgroundFade&) const = default;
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

  struct SceneEffects {
    float background_alpha = 1.0f;
    std::optional<BackgroundFade> background_fade;
    std::optional<ScreenFlash> flash;

    [[nodiscard]] bool operator==(const SceneEffects&) const = default;
  };

  [[nodiscard]] float advance_fade(BackgroundFade& fade, float dt) noexcept;

  [[nodiscard]] bool fade_finished(const BackgroundFade& fade) noexcept;

  void start_background_fade(SceneEffects& effects, const FadeBackground& fade,
                             bool preview) noexcept;

  [[nodiscard]] float flash_alpha(const ScreenFlash& flash) noexcept;

  [[nodiscard]] bool flash_finished(const ScreenFlash& flash) noexcept;

  void start_screen_flash(SceneEffects& effects, const FlashScreen& flash,
                          bool preview) noexcept;

  void advance_effects(SceneEffects& effects, float dt) noexcept;

  [[nodiscard]] bool has_preview_effect(const SceneEffects& effects) noexcept;

  [[nodiscard]] std::uint8_t unit_to_byte(float value) noexcept;

} // namespace prune
