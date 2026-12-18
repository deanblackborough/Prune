#pragma once

#include <optional>

#include "prune/scene/game_object.hpp"
#include "prune/scene/sprite_sheet.hpp"

namespace prune {

  struct CellSize {
    int width = 0;
    int height = 0;

    [[nodiscard]] bool operator==(const CellSize&) const = default;
  };

  struct CellRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    [[nodiscard]] bool operator==(const CellRect&) const = default;
  };

  struct SheetCell {
    int row = 1;
    int col = 1;

    [[nodiscard]] bool operator==(const SheetCell&) const = default;
  };

  struct CellRange {
    SheetCell first;
    SheetCell last;

    [[nodiscard]] bool operator==(const CellRange&) const = default;
  };

  struct ResolvedSpriteFrame {
    const SpriteSheet* sheet = nullptr;
    CellRect rect{};
  };

  // Rows and columns are counted from 1 everywhere. Every function returns
  // nullopt for a definition that cannot be drawn instead of guessing.

  [[nodiscard]] std::optional<CellSize>
  cell_size(const SpriteSheet& sheet) noexcept;

  [[nodiscard]] std::optional<CellRect> cell_rect(const SpriteSheet& sheet,
                                                  int row, int col) noexcept;

  [[nodiscard]] std::optional<SheetCell> cell_at(const SpriteSheet& sheet,
                                                 int x, int y) noexcept;

  [[nodiscard]] std::optional<CellRange>
  reading_order_range(const SpriteSheet& sheet, SheetCell a,
                      SheetCell b) noexcept;

  [[nodiscard]] std::optional<int>
  sprite_frame_of_cell(const SpriteSheet& sheet, const SheetSprite& sprite,
                       SheetCell cell) noexcept;

  [[nodiscard]] bool sprite_cells_in_grid(const SpriteSheet& sheet,
                                          const SheetSprite& sprite) noexcept;

  [[nodiscard]] std::optional<int>
  sprite_frame_count(const SpriteSheet& sheet,
                     const SheetSprite& sprite) noexcept;

  [[nodiscard]] std::optional<SheetCell>
  sprite_frame_cell(const SpriteSheet& sheet, const SheetSprite& sprite,
                    int frame) noexcept;

  [[nodiscard]] std::optional<CellRect>
  sprite_frame_rect(const SpriteSheet& sheet, const SheetSprite& sprite,
                    int frame) noexcept;

  [[nodiscard]] std::optional<ResolvedSpriteFrame>
  resolve_sprite_sheet_frame(const SpriteSheetLibrary& library,
                             const SpriteSheetVisual& visual,
                             int frame) noexcept;

} // namespace prune
