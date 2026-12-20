#include "prune/scene/reactions.hpp"

#include <algorithm>

#include "prune/core/overloaded.hpp"

namespace prune {

  std::string_view reaction_kind_id(const Reaction& reaction) {
    return std::visit(
        overloaded{
            [](const FadeBackground&) { return fade_background_kind; },
            [](const PlaySound&) { return play_sound_kind; },
            [](const FlashScreen&) { return flash_screen_kind; },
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

  FlashScreen clamp_flash(const FlashScreen& flash) noexcept {
    FlashScreen clamped = flash;

    for (float& channel : clamped.color) {
      channel = std::clamp(channel, 0.0f, 1.0f);
    }

    clamped.strength =
        std::clamp(flash.strength, k_min_fade_alpha, k_max_fade_alpha);
    clamped.seconds =
        std::clamp(flash.seconds, k_min_flash_seconds, k_max_flash_seconds);
    return clamped;
  }

} // namespace prune
