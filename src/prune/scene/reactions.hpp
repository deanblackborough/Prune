#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "prune/core/defaults.hpp"

namespace prune {

  struct FadeBackground {
    float from_alpha = k_min_fade_alpha;
    float to_alpha = k_max_fade_alpha;
    float seconds = k_default_fade_seconds;

    [[nodiscard]] bool operator==(const FadeBackground&) const = default;
  };

  struct PlaySound {
    std::string name;

    [[nodiscard]] bool operator==(const PlaySound&) const = default;
  };

  using Reaction = std::variant<FadeBackground, PlaySound>;

  struct ReactionKind {
    std::string_view id;
    std::string_view label;
  };

  inline constexpr std::string_view fade_background_kind = "fade_background";
  inline constexpr std::string_view play_sound_kind = "play_sound";

  inline constexpr std::array<ReactionKind, 2> reaction_kinds{{
      {fade_background_kind, "Fade background"},
      {play_sound_kind, "Play sound"},
  }};

  [[nodiscard]] std::string_view reaction_kind_id(const Reaction& reaction);

  [[nodiscard]] std::string_view reaction_label(const Reaction& reaction);

  [[nodiscard]] std::optional<Reaction>
  make_default_reaction(std::string_view kind_id);

  [[nodiscard]] FadeBackground clamp_fade(const FadeBackground& fade) noexcept;

} // namespace prune
