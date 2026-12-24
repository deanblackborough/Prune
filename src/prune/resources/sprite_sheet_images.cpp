#include "prune/resources/sprite_sheet_images.hpp"

#include "prune/core/defaults.hpp"

namespace prune {

  bool is_valid_sheet_image_name(std::string_view name) noexcept {
    return is_plain_file_name(name, ".png", k_max_sheet_image_name_length);
  }

  SheetImageListing list_sheet_images(const std::filesystem::path& folder) {
    return list_files(folder, &is_valid_sheet_image_name);
  }

  SheetImageListing list_sheet_images() {
    return list_sheet_images(
        std::filesystem::path(k_sprite_sheet_image_folder));
  }

  std::string sheet_image_path(std::string_view name) {
    if (!is_valid_sheet_image_name(name)) {
      return {};
    }

    return std::string(k_sprite_sheet_image_folder) + std::string(name);
  }

} // namespace prune
