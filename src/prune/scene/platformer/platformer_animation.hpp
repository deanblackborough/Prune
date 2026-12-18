#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "prune/scene/game_object.hpp"
#include "prune/scene/platformer/platformer_state.hpp"
#include "prune/scene/sprite_sheet.hpp"

namespace prune {

  enum class PlatformerAnimationState { Idle, Run, Jump, Fall };

  inline constexpr std::array<PlatformerAnimationState, 4>
      k_platformer_animation_states{
          PlatformerAnimationState::Idle, PlatformerAnimationState::Run,
          PlatformerAnimationState::Jump, PlatformerAnimationState::Fall};

  [[nodiscard]] PlatformerAnimationState
  platformer_animation_state(bool grounded, const Velocity& velocity) noexcept;

  [[nodiscard]] std::string_view
  platformer_animation_state_name(PlatformerAnimationState state) noexcept;

  [[nodiscard]] const PlatformerAnimationSlot&
  animation_slot(const PlatformerAnimations& animations,
                 PlatformerAnimationState state) noexcept;

  [[nodiscard]] PlatformerAnimationSlot&
  animation_slot(PlatformerAnimations& animations,
                 PlatformerAnimationState state) noexcept;

  [[nodiscard]] std::optional<SpriteSheetVisual>
  animation_visual(const PlatformerAnimationSlot& slot);

  enum class PlatformerSlotStatus {
    Unset,
    NeedsSprite,
    NotInSheets,
    NoDrawableCell,
    Ready
  };

  [[nodiscard]] PlatformerSlotStatus
  animation_slot_status(const SpriteSheetLibrary* library,
                        const PlatformerAnimationSlot& slot);

} // namespace prune
