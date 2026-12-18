#include "prune/scene/sprite_sheet_edit.hpp"

#include <algorithm>

#include "prune/resources/sprite_sheet_images.hpp"

namespace prune {

  namespace {

    template <typename Predicate>
    [[nodiscard]] std::vector<std::string>
    names_of_sprite_sheet_objects(const GameObjectManager& objects,
                                  Predicate&& uses) {
      std::vector<std::string> names;

      for (const GameObject& object : objects.objects()) {
        if (object.render.type == RenderType::SpriteSheet &&
            uses(object.render.sprite_sheet)) {
          names.push_back(object.identity.name);
        }
      }

      return names;
    }

  } // namespace

  bool can_add_sheet(const SpriteSheetLibrary& library,
                     std::string_view name) noexcept {
    return is_valid_sheet_name(name) &&
           library.sheets.size() < k_max_sprite_sheets &&
           library.find_sheet(name) == nullptr;
  }

  bool add_sheet(SpriteSheetLibrary& library, std::string_view name,
                 std::string_view image, int image_width, int image_height) {
    if (!can_add_sheet(library, name) || !is_valid_sheet_image_name(image)) {
      return false;
    }

    SpriteSheet sheet;
    sheet.name = std::string(name);
    sheet.image = std::string(image);
    sheet.width = std::clamp(image_width, 1, k_max_sheet_pixels);
    sheet.height = std::clamp(image_height, 1, k_max_sheet_pixels);
    sheet.cells_x = 1;
    sheet.cells_y = 1;
    sheet.gap = 0;

    library.sheets.push_back(std::move(sheet));
    return true;
  }

  bool remove_sheet(SpriteSheetLibrary& library, std::string_view name) {
    return std::erase_if(library.sheets, [&](const SpriteSheet& sheet) {
             return sheet.name == name;
           }) > 0;
  }

  bool replace_sheet(SpriteSheetLibrary& library, const SpriteSheet& sheet) {
    const auto found =
        std::ranges::find_if(library.sheets, [&](const SpriteSheet& existing) {
          return existing.name == sheet.name;
        });

    if (found == library.sheets.end()) {
      return false;
    }

    *found = sheet;
    return true;
  }

  bool can_add_sprite(const SpriteSheet& sheet,
                      std::string_view name) noexcept {
    return is_valid_sheet_name(name) &&
           sheet.sprites.size() < k_max_sprites_per_sheet &&
           sheet.find_sprite(name) == nullptr;
  }

  bool add_sprite(SpriteSheet& sheet, std::string_view name) {
    if (!can_add_sprite(sheet, name)) {
      return false;
    }

    SheetSprite sprite;
    sprite.name = std::string(name);

    sheet.sprites.push_back(std::move(sprite));
    return true;
  }

  bool remove_sprite(SpriteSheet& sheet, std::string_view name) {
    return std::erase_if(sheet.sprites, [&](const SheetSprite& sprite) {
             return sprite.name == name;
           }) > 0;
  }

  std::vector<std::string> objects_using_sheet(const GameObjectManager& objects,
                                               std::string_view sheet_name) {
    return names_of_sprite_sheet_objects(objects,
                                         [&](const SpriteSheetVisual& visual) {
                                           return visual.sheet == sheet_name;
                                         });
  }

  std::vector<std::string>
  objects_using_sprite(const GameObjectManager& objects,
                       std::string_view sheet_name,
                       std::string_view sprite_name) {
    return names_of_sprite_sheet_objects(
        objects, [&](const SpriteSheetVisual& visual) {
          return visual.sheet == sheet_name && visual.sprite == sprite_name;
        });
  }

} // namespace prune
