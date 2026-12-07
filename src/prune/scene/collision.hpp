#pragma once

#include <array>
#include <optional>

#include "prune/scene/game_object.hpp"
#include "prune/scene/game_object_manager.hpp"

namespace prune::collision {

  struct Penetration {
    float normal_x = 0.0f;
    float normal_y = 0.0f;
    float depth = 0.0f;
  };

  struct Point {
    float x = 0.0f;
    float y = 0.0f;
  };

  [[nodiscard]] bool is_rotated(const GameObject& object) noexcept;

  [[nodiscard]] std::array<Point, 4> corners(const GameObject& object) noexcept;

  [[nodiscard]] std::optional<Penetration>
  penetration(const GameObject& a, const GameObject& b) noexcept;

  [[nodiscard]] bool is_overlapping(const GameObject& a,
                                    const GameObject& b) noexcept;
  [[nodiscard]] bool are_active_overlapping(const GameObject& a,
                                            const GameObject& b) noexcept;

  void resolve_against_solids(GameObject& object,
                              const GameObjectManager& objects);
} // namespace prune::collision
