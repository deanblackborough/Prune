#include "prune/scene/event_bindings.hpp"

#include "prune/scene/sprite_sheet_layout.hpp"

namespace prune {

  std::optional<SpriteSheetVisual>
  state_sprite_visual(const StateSprite& sprite) {
    if (sprite.empty()) {
      return std::nullopt;
    }

    SpriteSheetVisual visual;
    visual.sheet = sprite.sheet;
    visual.sprite = sprite.sprite;
    visual.frames_per_second = sprite.frames_per_second;
    visual.loop = sprite.loop;
    return visual;
  }

  StateSprite animation_sprite(const PlayAnimation& animation) {
    return StateSprite{
        .sheet = animation.sheet,
        .sprite = animation.sprite,
        .frames_per_second = animation.frames_per_second,
        .loop = false,
    };
  }

  StateSpriteStatus state_sprite_status(const SpriteSheetLibrary* library,
                                        const StateSprite& sprite) {
    if (sprite.sheet.empty()) {
      return StateSpriteStatus::Unset;
    }

    if (sprite.sprite.empty()) {
      return StateSpriteStatus::NeedsSprite;
    }

    const SpriteSheet* sheet =
        library != nullptr ? library->find_sheet(sprite.sheet) : nullptr;

    if (sheet == nullptr || sheet->find_sprite(sprite.sprite) == nullptr) {
      return StateSpriteStatus::NotInSheets;
    }

    const std::optional<SpriteSheetVisual> visual = state_sprite_visual(sprite);

    return visual && resolve_sprite_sheet_frame(*library, *visual, 0)
               ? StateSpriteStatus::Ready
               : StateSpriteStatus::NoDrawableCell;
  }

} // namespace prune
