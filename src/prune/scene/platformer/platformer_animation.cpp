#include "prune/scene/platformer/platformer_animation.hpp"

#include <cmath>

#include "prune/scene/sprite_sheet_layout.hpp"

namespace prune {

  namespace {

    constexpr float k_min_run_speed = 1.0f;

    template <typename Animations>
    [[nodiscard]] auto& slot_of(Animations& animations,
                                PlatformerAnimationState state) noexcept {
      switch (state) {
      case PlatformerAnimationState::Run:
        return animations.run;
      case PlatformerAnimationState::Jump:
        return animations.jump;
      case PlatformerAnimationState::Fall:
        return animations.fall;
      case PlatformerAnimationState::Idle:
        break;
      }

      return animations.idle;
    }

  } // namespace

  PlatformerAnimationState
  platformer_animation_state(bool grounded, const Velocity& velocity) noexcept {
    if (!grounded) {
      return velocity.y < 0.0f ? PlatformerAnimationState::Jump
                               : PlatformerAnimationState::Fall;
    }

    return std::abs(velocity.x) > k_min_run_speed
               ? PlatformerAnimationState::Run
               : PlatformerAnimationState::Idle;
  }

  std::string_view
  platformer_animation_state_name(PlatformerAnimationState state) noexcept {
    switch (state) {
    case PlatformerAnimationState::Run:
      return "run";
    case PlatformerAnimationState::Jump:
      return "jump";
    case PlatformerAnimationState::Fall:
      return "fall";
    case PlatformerAnimationState::Idle:
      break;
    }

    return "idle";
  }

  const PlatformerAnimationSlot&
  animation_slot(const PlatformerAnimations& animations,
                 PlatformerAnimationState state) noexcept {
    return slot_of(animations, state);
  }

  PlatformerAnimationSlot&
  animation_slot(PlatformerAnimations& animations,
                 PlatformerAnimationState state) noexcept {
    return slot_of(animations, state);
  }

  std::optional<SpriteSheetVisual>
  animation_visual(const PlatformerAnimationSlot& slot) {
    if (slot.empty()) {
      return std::nullopt;
    }

    SpriteSheetVisual visual;
    visual.sheet = slot.sheet;
    visual.sprite = slot.sprite;
    visual.frames_per_second = slot.frames_per_second;
    visual.loop = slot.loop;
    return visual;
  }

  PlatformerSlotStatus
  animation_slot_status(const SpriteSheetLibrary* library,
                        const PlatformerAnimationSlot& slot) {
    if (slot.sheet.empty()) {
      return PlatformerSlotStatus::Unset;
    }

    if (slot.sprite.empty()) {
      return PlatformerSlotStatus::NeedsSprite;
    }

    const SpriteSheet* sheet =
        library != nullptr ? library->find_sheet(slot.sheet) : nullptr;

    if (sheet == nullptr || sheet->find_sprite(slot.sprite) == nullptr) {
      return PlatformerSlotStatus::NotInSheets;
    }

    const std::optional<SpriteSheetVisual> visual = animation_visual(slot);

    return visual && resolve_sprite_sheet_frame(*library, *visual, 0)
               ? PlatformerSlotStatus::Ready
               : PlatformerSlotStatus::NoDrawableCell;
  }

} // namespace prune
