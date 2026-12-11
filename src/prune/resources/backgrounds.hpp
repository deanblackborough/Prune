#pragma once

#include <string_view>
#include <vector>

namespace prune {

  struct BackgroundResource {
    std::string_view key;
    std::string_view path;
    std::string_view label;
  };

  [[nodiscard]] const std::vector<BackgroundResource>& background_resources();
  [[nodiscard]] const BackgroundResource*
  find_background_resource(std::string_view key);

} // namespace prune
