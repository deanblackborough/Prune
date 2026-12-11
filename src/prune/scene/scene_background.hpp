#pragma once

#include <string>

namespace prune {

  inline constexpr float k_min_background_scale = 0.05f;
  inline constexpr float k_max_background_scale = 16.0f;

  struct SceneBackground {
    std::string image_key;
    bool repeat_x = false;
    bool repeat_y = false;
    float scale = 1.0f;
    float offset_x = 0.0f;
    float offset_y = 0.0f;
    bool smooth = false;

    [[nodiscard]] bool has_image() const noexcept {
      return !image_key.empty();
    }

    [[nodiscard]] bool operator==(const SceneBackground&) const = default;
  };

} // namespace prune
