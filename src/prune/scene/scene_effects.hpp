#pragma once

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

  struct SceneEffects {
    float background_alpha = 1.0f;
    std::optional<BackgroundFade> background_fade;

    [[nodiscard]] bool operator==(const SceneEffects&) const = default;
  };

  [[nodiscard]] float advance_fade(BackgroundFade& fade, float dt) noexcept;

  [[nodiscard]] bool fade_finished(const BackgroundFade& fade) noexcept;

  void start_background_fade(SceneEffects& effects, const FadeBackground& fade,
                             bool preview) noexcept;

  void advance_effects(SceneEffects& effects, float dt) noexcept;

  [[nodiscard]] bool has_preview_fade(const SceneEffects& effects) noexcept;

  void apply_reaction(SceneEffects& effects, const Reaction& reaction,
                      bool preview) noexcept;

  [[nodiscard]] std::uint8_t background_alpha_mod(float alpha) noexcept;

} // namespace prune
