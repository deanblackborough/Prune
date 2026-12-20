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

  struct FlashScreen {
    std::array<float, 3> color{1.0f, 1.0f, 1.0f};
    float strength = k_default_flash_strength;
    float seconds = k_default_flash_seconds;
    bool cover_hud = false;

    [[nodiscard]] bool operator==(const FlashScreen&) const = default;
  };

  struct FadeScreen {
    std::array<float, 3> color{0.0f, 0.0f, 0.0f};
    float from_alpha = k_min_fade_alpha;
    float to_alpha = k_max_fade_alpha;
    float seconds = k_default_fade_seconds;
    bool cover_hud = false;

    [[nodiscard]] bool operator==(const FadeScreen&) const = default;
  };

  struct ShakeScreen {
    float strength = k_default_shake_pixels;
    float seconds = k_default_shake_seconds;

    [[nodiscard]] bool operator==(const ShakeScreen&) const = default;
  };

  using Reaction = std::variant<FadeBackground, PlaySound, FlashScreen,
                                FadeScreen, ShakeScreen>;

  struct ReactionKind {
    std::string_view id;
    std::string_view label;
  };

  inline constexpr std::string_view fade_background_kind = "fade_background";
  inline constexpr std::string_view play_sound_kind = "play_sound";
  inline constexpr std::string_view flash_screen_kind = "flash_screen";
  inline constexpr std::string_view fade_screen_kind = "fade_screen";
  inline constexpr std::string_view shake_screen_kind = "shake_screen";

  inline constexpr std::array<ReactionKind, 5> reaction_kinds{{
      {fade_background_kind, "Fade background"},
      {play_sound_kind, "Play sound"},
      {flash_screen_kind, "Flash screen"},
      {fade_screen_kind, "Fade screen"},
      {shake_screen_kind, "Shake screen"},
  }};

  [[nodiscard]] std::string_view reaction_kind_id(const Reaction& reaction);

  [[nodiscard]] std::string_view reaction_label(const Reaction& reaction);

  [[nodiscard]] std::optional<Reaction>
  make_default_reaction(std::string_view kind_id);

  [[nodiscard]] FadeBackground clamp_fade(const FadeBackground& fade) noexcept;

  [[nodiscard]] FlashScreen clamp_flash(const FlashScreen& flash) noexcept;

  [[nodiscard]] FadeScreen clamp_screen_fade(const FadeScreen& fade) noexcept;

  [[nodiscard]] ShakeScreen clamp_shake(const ShakeScreen& shake) noexcept;

} // namespace prune
