#include "prune/scene/scene_effects.hpp"

#include <algorithm>
#include <cmath>

#include "prune/core/overloaded.hpp"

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

  void advance_effects(SceneEffects& effects, float dt) noexcept {
    if (!effects.background_fade) {
      return;
    }

    BackgroundFade& fade = *effects.background_fade;
    effects.background_alpha = advance_fade(fade, dt);

    if (!fade_finished(fade)) {
      return;
    }

    if (fade.preview) {
      effects = {};
    } else {
      effects.background_fade.reset();
    }
  }

  bool has_preview_fade(const SceneEffects& effects) noexcept {
    return effects.background_fade && effects.background_fade->preview;
  }

  void apply_reaction(SceneEffects& effects, const Reaction& reaction,
                      bool preview) noexcept {
    std::visit(
        overloaded{
            [&](const FadeBackground& fade) {
              start_background_fade(effects, fade, preview);
            },
        },
        reaction);
  }

  std::uint8_t background_alpha_mod(float alpha) noexcept {
    if (!std::isfinite(alpha)) {
      return 255;
    }

    const float clamped = std::clamp(alpha, 0.0f, 1.0f);
    return static_cast<std::uint8_t>(std::lround(clamped * 255.0f));
  }

} // namespace prune
