#pragma once

#include <string>
#include <string_view>

namespace prune {

  [[nodiscard]] bool is_valid_sheet_image_name(std::string_view name) noexcept;
  [[nodiscard]] std::string sheet_image_path(std::string_view name);

} // namespace prune
