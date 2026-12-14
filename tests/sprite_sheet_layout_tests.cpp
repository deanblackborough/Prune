#include <string>

#include <catch2/catch_test_macros.hpp>

#include "prune/resources/sprite_sheet_images.hpp"
#include "prune/scene/sprite_sheet.hpp"
#include "prune/scene/sprite_sheet_layout.hpp"

namespace {

  using namespace prune;

  SpriteSheet make_kenney_sheet() {
    SpriteSheet sheet;
    sheet.name = "kenney";
    sheet.image = "monochrome_tilemap_transparent.png";
    sheet.width = 339;
    sheet.height = 339;
    sheet.cells_x = 20;
    sheet.cells_y = 20;
    sheet.gap = 1;
    return sheet;
  }

  SheetSprite make_sprite(std::string name, int start_row, int start_col,
                          int end_row, int end_col) {
    SheetSprite sprite;
    sprite.name = std::move(name);
    sprite.start_row = start_row;
    sprite.start_col = start_col;
    sprite.end_row = end_row;
    sprite.end_col = end_col;
    return sprite;
  }

} // namespace

TEST_CASE("a cell's size comes from the sheet width, cell count and gap",
          "[sprite_sheet]") {
  CHECK(cell_size(make_kenney_sheet()) == CellSize{16, 16});

  SpriteSheet no_gap;
  no_gap.width = 160;
  no_gap.height = 80;
  no_gap.cells_x = 4;
  no_gap.cells_y = 2;
  CHECK(cell_size(no_gap) == CellSize{40, 40});
}

TEST_CASE("a sheet whose cells do not come out whole has no cell size",
          "[sprite_sheet]") {
  SpriteSheet sheet = make_kenney_sheet();
  sheet.width = 340;
  CHECK_FALSE(cell_size(sheet).has_value());

  sheet = make_kenney_sheet();
  sheet.height = 338;
  CHECK_FALSE(cell_size(sheet).has_value());
}

TEST_CASE("out of range sheet numbers have no cell size", "[sprite_sheet]") {
  SpriteSheet sheet = make_kenney_sheet();

  sheet.cells_x = 0;
  CHECK_FALSE(cell_size(sheet).has_value());

  sheet = make_kenney_sheet();
  sheet.cells_y = k_max_sheet_cells + 1;
  CHECK_FALSE(cell_size(sheet).has_value());

  sheet = make_kenney_sheet();
  sheet.gap = -1;
  CHECK_FALSE(cell_size(sheet).has_value());

  sheet = make_kenney_sheet();
  sheet.gap = k_max_sheet_gap + 1;
  CHECK_FALSE(cell_size(sheet).has_value());

  sheet = make_kenney_sheet();
  sheet.width = 0;
  CHECK_FALSE(cell_size(sheet).has_value());

  sheet = make_kenney_sheet();
  sheet.height = k_max_sheet_pixels + 1;
  CHECK_FALSE(cell_size(sheet).has_value());

  sheet = make_kenney_sheet();
  sheet.width = 10;
  sheet.cells_x = 20;
  sheet.gap = 1;
  CHECK_FALSE(cell_size(sheet).has_value());
}

TEST_CASE("a cell's rectangle steps by the cell size plus the gap",
          "[sprite_sheet]") {
  const SpriteSheet sheet = make_kenney_sheet();

  CHECK(cell_rect(sheet, 1, 1) == CellRect{0, 0, 16, 16});
  CHECK(cell_rect(sheet, 1, 2) == CellRect{17, 0, 16, 16});
  CHECK(cell_rect(sheet, 2, 1) == CellRect{0, 17, 16, 16});
  CHECK(cell_rect(sheet, 20, 20) == CellRect{323, 323, 16, 16});
}

TEST_CASE("a cell outside the grid has no rectangle", "[sprite_sheet]") {
  const SpriteSheet sheet = make_kenney_sheet();

  CHECK_FALSE(cell_rect(sheet, 0, 1).has_value());
  CHECK_FALSE(cell_rect(sheet, 1, 0).has_value());
  CHECK_FALSE(cell_rect(sheet, 21, 1).has_value());
  CHECK_FALSE(cell_rect(sheet, 1, 21).has_value());
  CHECK_FALSE(cell_rect(sheet, -3, -3).has_value());
}

TEST_CASE("a sprite with the same start and finish is one frame",
          "[sprite_sheet]") {
  const SpriteSheet sheet = make_kenney_sheet();
  const SheetSprite sprite = make_sprite("idle", 13, 1, 13, 1);

  CHECK(sprite_frame_count(sheet, sprite) == 1);
  CHECK(sprite_frame_cell(sheet, sprite, 0) == SheetCell{13, 1});
  CHECK_FALSE(sprite_frame_cell(sheet, sprite, 1).has_value());
}

TEST_CASE("a range along a row reads left to right", "[sprite_sheet]") {
  const SpriteSheet sheet = make_kenney_sheet();
  const SheetSprite sprite = make_sprite("run", 1, 1, 1, 4);

  REQUIRE(sprite_frame_count(sheet, sprite) == 4);
  CHECK(sprite_frame_cell(sheet, sprite, 0) == SheetCell{1, 1});
  CHECK(sprite_frame_cell(sheet, sprite, 3) == SheetCell{1, 4});
  CHECK(sprite_frame_rect(sheet, sprite, 3) == CellRect{51, 0, 16, 16});
}

TEST_CASE("a range that runs past the end of a row continues on the next",
          "[sprite_sheet]") {
  const SpriteSheet sheet = make_kenney_sheet();
  const SheetSprite sprite = make_sprite("wrap", 1, 19, 2, 2);

  REQUIRE(sprite_frame_count(sheet, sprite) == 4);
  CHECK(sprite_frame_cell(sheet, sprite, 0) == SheetCell{1, 19});
  CHECK(sprite_frame_cell(sheet, sprite, 1) == SheetCell{1, 20});
  CHECK(sprite_frame_cell(sheet, sprite, 2) == SheetCell{2, 1});
  CHECK(sprite_frame_cell(sheet, sprite, 3) == SheetCell{2, 2});
  CHECK(sprite_frame_rect(sheet, sprite, 2) == CellRect{0, 17, 16, 16});
}

TEST_CASE("a range that ends before it starts has no frames",
          "[sprite_sheet]") {
  const SpriteSheet sheet = make_kenney_sheet();

  CHECK_FALSE(
      sprite_frame_count(sheet, make_sprite("bad", 1, 4, 1, 1)).has_value());
  CHECK_FALSE(
      sprite_frame_count(sheet, make_sprite("bad", 2, 1, 1, 20)).has_value());
}

TEST_CASE("a range outside the grid has no frames", "[sprite_sheet]") {
  const SpriteSheet sheet = make_kenney_sheet();

  CHECK_FALSE(
      sprite_frame_count(sheet, make_sprite("bad", 1, 1, 1, 21)).has_value());
  CHECK_FALSE(
      sprite_frame_count(sheet, make_sprite("bad", 0, 1, 1, 1)).has_value());
  CHECK_FALSE(
      sprite_frame_count(sheet, make_sprite("bad", 20, 20, 21, 1)).has_value());
}

TEST_CASE("a range on a sheet with fewer cells is checked against that sheet",
          "[sprite_sheet]") {
  SpriteSheet sheet = make_kenney_sheet();
  sheet.sprites.push_back(make_sprite("far", 10, 10, 10, 10));

  sheet.width = 160;
  sheet.height = 80;
  sheet.cells_x = 4;
  sheet.cells_y = 2;
  sheet.gap = 0;

  CHECK_FALSE(sprite_frame_count(sheet, sheet.sprites.front()).has_value());
}

TEST_CASE("a visual resolves to its sheet and the first cell of its sprite",
          "[sprite_sheet]") {
  SpriteSheetLibrary library;
  SpriteSheet sheet = make_kenney_sheet();
  sheet.sprites.push_back(make_sprite("run", 2, 3, 2, 6));
  library.sheets.push_back(sheet);

  SpriteSheetVisual visual;
  visual.sheet = "kenney";
  visual.sprite = "run";

  const auto first = resolve_sprite_sheet_frame(library, visual, 0);
  REQUIRE(first.has_value());
  CHECK(first->sheet == library.find_sheet("kenney"));
  CHECK(first->rect == CellRect{34, 17, 16, 16});

  const auto last = resolve_sprite_sheet_frame(library, visual, 3);
  REQUIRE(last.has_value());
  CHECK(last->rect == CellRect{85, 17, 16, 16});

  CHECK_FALSE(resolve_sprite_sheet_frame(library, visual, 4).has_value());
}

TEST_CASE("a visual that cannot be resolved has no frame", "[sprite_sheet]") {
  SpriteSheetLibrary library;
  SpriteSheet sheet = make_kenney_sheet();
  sheet.sprites.push_back(make_sprite("run", 2, 3, 2, 6));
  sheet.sprites.push_back(make_sprite("broken", 1, 5, 1, 1));
  library.sheets.push_back(sheet);

  SpriteSheetVisual visual;
  visual.sheet = "kenney";
  visual.sprite = "run";
  REQUIRE(resolve_sprite_sheet_frame(library, visual, 0).has_value());

  visual.sheet = "other";
  CHECK_FALSE(resolve_sprite_sheet_frame(library, visual, 0).has_value());

  visual.sheet = "kenney";
  visual.sprite = "missing";
  CHECK_FALSE(resolve_sprite_sheet_frame(library, visual, 0).has_value());

  visual.sprite = "broken";
  CHECK_FALSE(resolve_sprite_sheet_frame(library, visual, 0).has_value());

  visual.sheet.clear();
  visual.sprite.clear();
  CHECK_FALSE(
      resolve_sprite_sheet_frame(SpriteSheetLibrary{}, visual, 0).has_value());
}

TEST_CASE("sheet and sprite names are short single lines", "[sprite_sheet]") {
  CHECK(is_valid_sheet_name("kenney 1-bit"));
  CHECK(is_valid_sheet_name(std::string(k_max_sheet_name_length, 'a')));

  CHECK_FALSE(is_valid_sheet_name(""));
  CHECK_FALSE(
      is_valid_sheet_name(std::string(k_max_sheet_name_length + 1, 'a')));
  CHECK_FALSE(is_valid_sheet_name("two\nlines"));
  CHECK_FALSE(is_valid_sheet_name(std::string("tab\there")));

  CHECK(has_valid_sheet_text(""));
  CHECK_FALSE(has_valid_sheet_text("bell\a"));
}

TEST_CASE("a sheet image must be a plain png file name", "[sprite_sheet]") {
  CHECK(is_valid_sheet_image_name("monochrome_tilemap_transparent.png"));
  CHECK(is_valid_sheet_image_name("Sheet 1.PNG"));

  CHECK_FALSE(is_valid_sheet_image_name(""));
  CHECK_FALSE(is_valid_sheet_image_name("sheet"));
  CHECK_FALSE(is_valid_sheet_image_name("sheet.jpg"));
  CHECK_FALSE(is_valid_sheet_image_name(".png"));
  CHECK_FALSE(is_valid_sheet_image_name(".hidden.png"));
  CHECK_FALSE(is_valid_sheet_image_name("../sheet.png"));
  CHECK_FALSE(is_valid_sheet_image_name("sheet..png"));
  CHECK_FALSE(is_valid_sheet_image_name("folder/sheet.png"));
  CHECK_FALSE(is_valid_sheet_image_name("folder\\sheet.png"));
  CHECK_FALSE(is_valid_sheet_image_name("C:sheet.png"));
  CHECK_FALSE(is_valid_sheet_image_name(
      std::string(k_max_sheet_image_name_length, 'a') + ".png"));
}

TEST_CASE("a sheet image path is the sheets folder plus the name",
          "[sprite_sheet]") {
  CHECK(sheet_image_path("sheet.png") == "assets/sprite-sheets/sheet.png");
  CHECK(sheet_image_path("../sheet.png").empty());
  CHECK(sheet_image_path("").empty());
}
