#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "prune/core/defaults.hpp"

namespace prune {

  struct SheetSprite {
    std::string name;
    int start_row = 1;
    int start_col = 1;
    int end_row = 1;
    int end_col = 1;

    [[nodiscard]] bool operator==(const SheetSprite&) const = default;
  };

  struct SpriteSheet {
    std::string name;
    std::string image;
    int width = 0;
    int height = 0;
    int cells_x = 1;
    int cells_y = 1;
    int gap = 0;
    std::vector<SheetSprite> sprites;

    [[nodiscard]] const SheetSprite*
    find_sprite(std::string_view sprite_name) const noexcept {
      const auto found =
          std::ranges::find_if(sprites, [&](const SheetSprite& sprite) {
            return sprite.name == sprite_name;
          });

      return found == sprites.end() ? nullptr : &*found;
    }

    [[nodiscard]] bool operator==(const SpriteSheet&) const = default;
  };

  struct SpriteSheetLibrary {
    std::vector<SpriteSheet> sheets;

    [[nodiscard]] const SpriteSheet*
    find_sheet(std::string_view sheet_name) const noexcept {
      const auto found =
          std::ranges::find_if(sheets, [&](const SpriteSheet& sheet) {
            return sheet.name == sheet_name;
          });

      return found == sheets.end() ? nullptr : &*found;
    }

    [[nodiscard]] bool empty() const noexcept { return sheets.empty(); }

    [[nodiscard]] bool operator==(const SpriteSheetLibrary&) const = default;
  };

  [[nodiscard]] inline bool
  has_valid_sheet_text(std::string_view text) noexcept {
    return text.size() <= k_max_sheet_name_length &&
           std::ranges::none_of(text, [](char character) {
             const auto code = static_cast<unsigned char>(character);
             return code < 0x20 || code == 0x7f;
           });
  }

  [[nodiscard]] inline bool
  is_valid_sheet_name(std::string_view name) noexcept {
    return !name.empty() && has_valid_sheet_text(name);
  }

} // namespace prune
