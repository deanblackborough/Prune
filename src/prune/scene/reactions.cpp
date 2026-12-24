#include "prune/scene/reactions.hpp"

#include <algorithm>

#include "prune/core/overloaded.hpp"

namespace prune {

  namespace {

    [[nodiscard]] std::array<float, 3>
    clamp_color(std::array<float, 3> color) noexcept {
      for (float& channel : color) {
        channel = std::clamp(channel, 0.0f, 1.0f);
      }

      return color;
    }

  } // namespace

  std::string_view reaction_kind_id(const Reaction& reaction) {
    return std::visit(
        overloaded{
            [](const FadeBackground&) { return fade_background_kind; },
            [](const PlaySound&) { return play_sound_kind; },
            [](const FlashScreen&) { return flash_screen_kind; },
            [](const FadeScreen&) { return fade_screen_kind; },
            [](const ShakeScreen&) { return shake_screen_kind; },
            [](const PlayAnimation&) { return play_animation_kind; },
        },
        reaction);
  }

  std::string_view reaction_label(const Reaction& reaction) {
    const std::string_view id = reaction_kind_id(reaction);
    const auto kind = std::ranges::find(reaction_kinds, id, &ReactionKind::id);

    return kind != reaction_kinds.end() ? kind->label : id;
  }

  std::optional<Reaction> make_default_reaction(std::string_view kind_id) {
    if (kind_id == fade_background_kind) {
      return Reaction{FadeBackground{}};
    }

    if (kind_id == play_sound_kind) {
      return Reaction{PlaySound{}};
    }

    if (kind_id == flash_screen_kind) {
      return Reaction{FlashScreen{}};
    }

    if (kind_id == fade_screen_kind) {
      return Reaction{FadeScreen{}};
    }

    if (kind_id == shake_screen_kind) {
      return Reaction{ShakeScreen{}};
    }

    if (kind_id == play_animation_kind) {
      return Reaction{PlayAnimation{}};
    }

    return std::nullopt;
  }

  FadeBackground clamp_fade(const FadeBackground& fade) noexcept {
    FadeBackground clamped = fade;
    clamped.from_alpha =
        std::clamp(fade.from_alpha, k_min_fade_alpha, k_max_fade_alpha);
    clamped.to_alpha =
        std::clamp(fade.to_alpha, k_min_fade_alpha, k_max_fade_alpha);
    clamped.seconds =
        std::clamp(fade.seconds, k_min_fade_seconds, k_max_fade_seconds);
    return clamped;
  }

  FadeScreen clamp_screen_fade(const FadeScreen& fade) noexcept {
    FadeScreen clamped = fade;
    clamped.color = clamp_color(fade.color);
    clamped.from_alpha =
        std::clamp(fade.from_alpha, k_min_fade_alpha, k_max_fade_alpha);
    clamped.to_alpha =
        std::clamp(fade.to_alpha, k_min_fade_alpha, k_max_fade_alpha);
    clamped.seconds =
        std::clamp(fade.seconds, k_min_fade_seconds, k_max_fade_seconds);
    return clamped;
  }

  PlayAnimation clamp_animation(const PlayAnimation& animation) noexcept {
    PlayAnimation clamped = animation;
    clamped.frames_per_second =
        std::clamp(animation.frames_per_second, k_min_frames_per_second,
                   k_max_frames_per_second);
    return clamped;
  }

  bool reaction_needs_subject(const Reaction& reaction) {
    return std::holds_alternative<PlayAnimation>(reaction);
  }

  ShakeScreen clamp_shake(const ShakeScreen& shake) noexcept {
    ShakeScreen clamped = shake;
    clamped.strength =
        std::clamp(shake.strength, k_min_shake_pixels, k_max_shake_pixels);
    clamped.seconds =
        std::clamp(shake.seconds, k_min_shake_seconds, k_max_shake_seconds);
    return clamped;
  }

  FlashScreen clamp_flash(const FlashScreen& flash) noexcept {
    FlashScreen clamped = flash;
    clamped.color = clamp_color(flash.color);

    clamped.strength =
        std::clamp(flash.strength, k_min_fade_alpha, k_max_fade_alpha);
    clamped.seconds =
        std::clamp(flash.seconds, k_min_flash_seconds, k_max_flash_seconds);
    return clamped;
  }

} // namespace prune
