#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace prune {

  [[nodiscard]] bool is_valid_sheet_image_name(std::string_view name) noexcept;
  [[nodiscard]] std::string sheet_image_path(std::string_view name);

  [[nodiscard]] std::vector<std::string>
  list_sheet_images(const std::filesystem::path& folder);
  [[nodiscard]] std::vector<std::string> list_sheet_images();

} // namespace prune
