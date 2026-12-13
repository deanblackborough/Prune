#pragma once

#include <string_view>
#include <vector>

namespace prune {

  struct FontResource {
    std::string_view key;
    std::string_view path;
    std::string_view label;
  };

  [[nodiscard]] const std::vector<FontResource>& font_resources();
  [[nodiscard]] const FontResource* find_font_resource(std::string_view key);

} // namespace prune
