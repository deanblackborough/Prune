#include "prune/scene/sprite_sheet_layout.hpp"

namespace prune {

  namespace {

    [[nodiscard]] bool in_range(int value, int min, int max) noexcept {
      return value >= min && value <= max;
    }

    [[nodiscard]] std::optional<int> cell_extent(int total, int cells,
                                                 int gap) noexcept {
      if (!in_range(total, 1, k_max_sheet_pixels) ||
          !in_range(cells, 1, k_max_sheet_cells) ||
          !in_range(gap, 0, k_max_sheet_gap)) {
        return std::nullopt;
      }

      const int usable = total - (gap * (cells - 1));

      if (usable < cells || usable % cells != 0) {
        return std::nullopt;
      }

      return usable / cells;
    }

    [[nodiscard]] bool cell_in_grid(const SpriteSheet& sheet, int row,
                                    int col) noexcept {
      return in_range(row, 1, sheet.cells_y) && in_range(col, 1, sheet.cells_x);
    }

    [[nodiscard]] int cell_index(const SpriteSheet& sheet, int row,
                                 int col) noexcept {
      return ((row - 1) * sheet.cells_x) + (col - 1);
    }

  } // namespace

  std::optional<CellSize> cell_size(const SpriteSheet& sheet) noexcept {
    const std::optional<int> width =
        cell_extent(sheet.width, sheet.cells_x, sheet.gap);
    const std::optional<int> height =
        cell_extent(sheet.height, sheet.cells_y, sheet.gap);

    if (!width || !height) {
      return std::nullopt;
    }

    return CellSize{*width, *height};
  }

  std::optional<CellRect> cell_rect(const SpriteSheet& sheet, int row,
                                    int col) noexcept {
    const std::optional<CellSize> size = cell_size(sheet);

    if (!size || !cell_in_grid(sheet, row, col)) {
      return std::nullopt;
    }

    return CellRect{(col - 1) * (size->width + sheet.gap),
                    (row - 1) * (size->height + sheet.gap), size->width,
                    size->height};
  }

  std::optional<SheetCell> cell_at(const SpriteSheet& sheet, int x,
                                   int y) noexcept {
    const std::optional<CellSize> size = cell_size(sheet);

    if (!size || !in_range(x, 0, sheet.width - 1) ||
        !in_range(y, 0, sheet.height - 1)) {
      return std::nullopt;
    }

    const int column_period = size->width + sheet.gap;
    const int row_period = size->height + sheet.gap;

    if (x % column_period >= size->width || y % row_period >= size->height) {
      return std::nullopt;
    }

    return SheetCell{(y / row_period) + 1, (x / column_period) + 1};
  }

  std::optional<CellRange> reading_order_range(const SpriteSheet& sheet,
                                               SheetCell a,
                                               SheetCell b) noexcept {
    if (!cell_in_grid(sheet, a.row, a.col) ||
        !cell_in_grid(sheet, b.row, b.col)) {
      return std::nullopt;
    }

    if (cell_index(sheet, b.row, b.col) < cell_index(sheet, a.row, a.col)) {
      return CellRange{b, a};
    }

    return CellRange{a, b};
  }

  std::optional<int> sprite_frame_of_cell(const SpriteSheet& sheet,
                                          const SheetSprite& sprite,
                                          SheetCell cell) noexcept {
    const std::optional<int> count = sprite_frame_count(sheet, sprite);

    if (!count || !cell_in_grid(sheet, cell.row, cell.col)) {
      return std::nullopt;
    }

    const int frame = cell_index(sheet, cell.row, cell.col) -
                      cell_index(sheet, sprite.start_row, sprite.start_col);

    if (!in_range(frame, 0, *count - 1)) {
      return std::nullopt;
    }

    return frame;
  }

  bool sprite_cells_in_grid(const SpriteSheet& sheet,
                            const SheetSprite& sprite) noexcept {
    return cell_in_grid(sheet, sprite.start_row, sprite.start_col) &&
           cell_in_grid(sheet, sprite.end_row, sprite.end_col);
  }

  std::optional<int> sprite_frame_count(const SpriteSheet& sheet,
                                        const SheetSprite& sprite) noexcept {
    if (!sprite_cells_in_grid(sheet, sprite)) {
      return std::nullopt;
    }

    const int start = cell_index(sheet, sprite.start_row, sprite.start_col);
    const int end = cell_index(sheet, sprite.end_row, sprite.end_col);

    if (end < start) {
      return std::nullopt;
    }

    return end - start + 1;
  }

  std::optional<SheetCell> sprite_frame_cell(const SpriteSheet& sheet,
                                             const SheetSprite& sprite,
                                             int frame) noexcept {
    const std::optional<int> count = sprite_frame_count(sheet, sprite);

    if (!count || !in_range(frame, 0, *count - 1)) {
      return std::nullopt;
    }

    const int index =
        cell_index(sheet, sprite.start_row, sprite.start_col) + frame;

    return SheetCell{(index / sheet.cells_x) + 1, (index % sheet.cells_x) + 1};
  }

  std::optional<CellRect> sprite_frame_rect(const SpriteSheet& sheet,
                                            const SheetSprite& sprite,
                                            int frame) noexcept {
    const std::optional<SheetCell> cell =
        sprite_frame_cell(sheet, sprite, frame);

    if (!cell) {
      return std::nullopt;
    }

    return cell_rect(sheet, cell->row, cell->col);
  }

  std::optional<ResolvedSpriteFrame>
  resolve_sprite_sheet_frame(const SpriteSheetLibrary& library,
                             const SpriteSheetVisual& visual,
                             int frame) noexcept {
    const SpriteSheet* sheet = library.find_sheet(visual.sheet);

    if (!sheet) {
      return std::nullopt;
    }

    const SheetSprite* sprite = sheet->find_sprite(visual.sprite);

    if (!sprite) {
      return std::nullopt;
    }

    const std::optional<CellRect> rect =
        sprite_frame_rect(*sheet, *sprite, frame);

    if (!rect) {
      return std::nullopt;
    }

    return ResolvedSpriteFrame{sheet, *rect};
  }

} // namespace prune
