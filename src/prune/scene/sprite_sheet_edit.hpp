#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/sprite_sheet.hpp"

namespace prune {

  [[nodiscard]] bool can_add_sheet(const SpriteSheetLibrary& library,
                                   std::string_view name) noexcept;

  [[nodiscard]] bool add_sheet(SpriteSheetLibrary& library,
                               std::string_view name, std::string_view image,
                               int image_width, int image_height);

  [[nodiscard]] bool remove_sheet(SpriteSheetLibrary& library,
                                  std::string_view name);

  [[nodiscard]] bool replace_sheet(SpriteSheetLibrary& library,
                                   const SpriteSheet& sheet);

  [[nodiscard]] bool can_add_sprite(const SpriteSheet& sheet,
                                    std::string_view name) noexcept;

  [[nodiscard]] bool add_sprite(SpriteSheet& sheet, std::string_view name);

  [[nodiscard]] bool remove_sprite(SpriteSheet& sheet, std::string_view name);

  [[nodiscard]] std::vector<std::string>
  objects_using_sheet(const GameObjectManager& objects,
                      std::string_view sheet_name);

  [[nodiscard]] std::vector<std::string>
  objects_using_sprite(const GameObjectManager& objects,
                       std::string_view sheet_name,
                       std::string_view sprite_name);

} // namespace prune
