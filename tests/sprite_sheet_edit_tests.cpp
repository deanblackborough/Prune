#include <string>

#include <catch2/catch_test_macros.hpp>

#include "prune/editor/editor_command.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/sprite_sheet.hpp"
#include "prune/scene/sprite_sheet_edit.hpp"

namespace {

  using namespace prune;

  SpriteSheetLibrary make_library() {
    SpriteSheetLibrary library;
    REQUIRE(add_sheet(library, "hero", "hero.png", 64, 32));
    REQUIRE(add_sheet(library, "tiles", "tiles.png", 128, 128));
    return library;
  }

  GameObject make_sheet_object(std::string name, std::string sheet,
                               std::string sprite) {
    GameObject object;
    object.identity.name = std::move(name);
    object.render.type = RenderType::SpriteSheet;
    object.render.sprite_sheet.sheet = std::move(sheet);
    object.render.sprite_sheet.sprite = std::move(sprite);
    return object;
  }

} // namespace

TEST_CASE("a new sheet starts as one cell covering the whole image",
          "[sprite_sheet][edit]") {
  SpriteSheetLibrary library;

  REQUIRE(add_sheet(library, "hero", "hero.png", 339, 200));
  REQUIRE(library.sheets.size() == 1);

  const SpriteSheet& sheet = library.sheets.front();
  CHECK(sheet.name == "hero");
  CHECK(sheet.image == "hero.png");
  CHECK(sheet.width == 339);
  CHECK(sheet.height == 200);
  CHECK(sheet.cells_x == 1);
  CHECK(sheet.cells_y == 1);
  CHECK(sheet.gap == 0);
  CHECK(sheet.sprites.empty());
}

TEST_CASE("a new sheet is as big as the image up to the largest allowed",
          "[sprite_sheet][edit]") {
  SpriteSheetLibrary library;

  REQUIRE(add_sheet(library, "huge", "huge.png", 100000, 0));
  CHECK(library.sheets.front().width == k_max_sheet_pixels);
  CHECK(library.sheets.front().height == 1);
}

TEST_CASE("a sheet needs a new valid name and a valid image",
          "[sprite_sheet][edit]") {
  SpriteSheetLibrary library = make_library();
  const SpriteSheetLibrary before = library;

  CHECK_FALSE(can_add_sheet(library, ""));
  CHECK_FALSE(can_add_sheet(library, "hero"));
  CHECK_FALSE(
      can_add_sheet(library, std::string(k_max_sheet_name_length + 1, 'a')));
  CHECK_FALSE(can_add_sheet(library, "two\nlines"));
  CHECK(can_add_sheet(library, "villain"));

  CHECK_FALSE(add_sheet(library, "hero", "other.png", 16, 16));
  CHECK_FALSE(add_sheet(library, "villain", "../escape.png", 16, 16));
  CHECK_FALSE(add_sheet(library, "villain", "notes.txt", 16, 16));
  CHECK(library == before);
}

TEST_CASE("a scene holds only so many sheets", "[sprite_sheet][edit]") {
  SpriteSheetLibrary library;

  for (std::size_t i = 0; i < k_max_sprite_sheets; ++i) {
    REQUIRE(add_sheet(library, "sheet-" + std::to_string(i), "a.png", 16, 16));
  }

  CHECK_FALSE(can_add_sheet(library, "one-too-many"));
  CHECK_FALSE(add_sheet(library, "one-too-many", "a.png", 16, 16));
  CHECK(library.sheets.size() == k_max_sprite_sheets);
}

TEST_CASE("removing a sheet removes only that sheet", "[sprite_sheet][edit]") {
  SpriteSheetLibrary library = make_library();

  CHECK(remove_sheet(library, "hero"));

  REQUIRE(library.sheets.size() == 1);
  CHECK(library.sheets.front().name == "tiles");

  CHECK_FALSE(remove_sheet(library, "missing"));
  CHECK(library.sheets.size() == 1);
}

TEST_CASE("replacing a sheet swaps the one with the same name",
          "[sprite_sheet][edit]") {
  SpriteSheetLibrary library = make_library();

  SpriteSheet edited = *library.find_sheet("tiles");
  edited.cells_x = 8;
  edited.gap = 2;

  REQUIRE(replace_sheet(library, edited));
  CHECK(*library.find_sheet("tiles") == edited);
  CHECK(library.sheets.front().name == "hero");
  CHECK(library.sheets.back().name == "tiles");

  SpriteSheet unknown = edited;
  unknown.name = "unknown";
  CHECK_FALSE(replace_sheet(library, unknown));
  CHECK(library.sheets.size() == 2);
}

TEST_CASE("a new sprite is a single first cell", "[sprite_sheet][edit]") {
  SpriteSheet sheet = *make_library().find_sheet("hero");

  REQUIRE(add_sprite(sheet, "idle"));
  REQUIRE(sheet.sprites.size() == 1);

  const SheetSprite& sprite = sheet.sprites.front();
  CHECK(sprite.name == "idle");
  CHECK(sprite.start_row == 1);
  CHECK(sprite.start_col == 1);
  CHECK(sprite.end_row == 1);
  CHECK(sprite.end_col == 1);
}

TEST_CASE("a sprite needs a new valid name within its sheet",
          "[sprite_sheet][edit]") {
  SpriteSheet sheet = *make_library().find_sheet("hero");
  REQUIRE(add_sprite(sheet, "idle"));
  const SpriteSheet before = sheet;

  CHECK_FALSE(can_add_sprite(sheet, ""));
  CHECK_FALSE(can_add_sprite(sheet, "idle"));
  CHECK_FALSE(can_add_sprite(sheet, "bad\tname"));
  CHECK(can_add_sprite(sheet, "run"));

  CHECK_FALSE(add_sprite(sheet, "idle"));
  CHECK(sheet == before);
}

TEST_CASE("a sheet holds only so many sprites", "[sprite_sheet][edit]") {
  SpriteSheet sheet = *make_library().find_sheet("hero");

  for (std::size_t i = 0; i < k_max_sprites_per_sheet; ++i) {
    REQUIRE(add_sprite(sheet, "sprite-" + std::to_string(i)));
  }

  CHECK_FALSE(can_add_sprite(sheet, "one-too-many"));
  CHECK_FALSE(add_sprite(sheet, "one-too-many"));
  CHECK(sheet.sprites.size() == k_max_sprites_per_sheet);
}

TEST_CASE("removing a sprite removes only that sprite",
          "[sprite_sheet][edit]") {
  SpriteSheet sheet = *make_library().find_sheet("hero");
  REQUIRE(add_sprite(sheet, "idle"));
  REQUIRE(add_sprite(sheet, "run"));

  CHECK(remove_sprite(sheet, "idle"));

  REQUIRE(sheet.sprites.size() == 1);
  CHECK(sheet.sprites.front().name == "run");

  CHECK_FALSE(remove_sprite(sheet, "missing"));
  CHECK(sheet.sprites.size() == 1);
}

TEST_CASE("objects using a sheet or sprite are found by name",
          "[sprite_sheet][edit]") {
  GameObjectManager objects;

  objects.create_object(make_sheet_object("Hero A", "hero", "idle"));
  objects.create_object(make_sheet_object("Hero B", "hero", "run"));
  objects.create_object(make_sheet_object("Floor", "tiles", "grass"));

  GameObject rectangle = make_sheet_object("Plain", "hero", "idle");
  rectangle.render.type = RenderType::Rectangle;
  objects.create_object(rectangle);

  const std::vector<std::string> hero_users =
      objects_using_sheet(objects, "hero");
  CHECK(hero_users == std::vector<std::string>{"Hero A", "Hero B"});

  CHECK(objects_using_sheet(objects, "tiles") ==
        std::vector<std::string>{"Floor"});
  CHECK(objects_using_sheet(objects, "missing").empty());

  CHECK(objects_using_sprite(objects, "hero", "idle") ==
        std::vector<std::string>{"Hero A"});
  CHECK(objects_using_sprite(objects, "hero", "jump").empty());
  CHECK(objects_using_sprite(objects, "tiles", "idle").empty());
}

TEST_CASE("make_sprite_sheets_change produces a SpriteSheetsChange payload "
          "that marks dirty and affects no objects",
          "[editor][command-payload][sprite_sheet]") {
  const SpriteSheetLibrary before;
  const SpriteSheetLibrary after = make_library();

  const EditorCommand command =
      make_sprite_sheets_change("Add sprite sheet", before, after, "hero");

  CHECK(command.label == "Add sprite sheet");
  CHECK(command.detail == "hero");
  CHECK(command.makes_dirty);
  REQUIRE(std::holds_alternative<SpriteSheetsChange>(command.payload));

  const auto& payload = std::get<SpriteSheetsChange>(command.payload);
  CHECK(payload.before == before);
  CHECK(payload.after == after);

  CHECK(affected_ids(command).empty());
  CHECK(affected_ids_summary(command).count == 0);
}
