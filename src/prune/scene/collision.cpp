#include <array>
#include <cmath>
#include <numbers>

#include "prune/scene/collision.hpp"

namespace prune::collision {

  namespace {

    struct OrientedRect {
      float centre_x;
      float centre_y;
      float half_width;
      float half_height;
      float axis_x;
      float axis_y;
    };

    struct Axis {
      float x;
      float y;
    };

    [[nodiscard]] OrientedRect
    oriented_rect(const GameObject& object) noexcept {
      const float width = static_cast<float>(object.size.width);
      const float height = static_cast<float>(object.size.height);
      const float radians = object.transform.rotation_degrees *
                            (std::numbers::pi_v<float> / 180.0f);

      return {object.transform.x + (width * 0.5f),
              object.transform.y + (height * 0.5f),
              width * 0.5f,
              height * 0.5f,
              std::cos(radians),
              std::sin(radians)};
    }

    [[nodiscard]] float projected_radius(const OrientedRect& rect,
                                         const Axis& axis) noexcept {
      const float along_width = (axis.x * rect.axis_x) + (axis.y * rect.axis_y);
      const float along_height =
          (axis.y * rect.axis_x) - (axis.x * rect.axis_y);

      return (rect.half_width * std::abs(along_width)) +
             (rect.half_height * std::abs(along_height));
    }

    void resolve_oriented(GameObject& object, const GameObject& other) {
      const std::optional<Penetration> hit = penetration(object, other);
      if (!hit) {
        return;
      }

      object.transform.x += hit->normal_x * hit->depth;
      object.transform.y += hit->normal_y * hit->depth;

      const float into_solid = (object.runtime.velocity.x * hit->normal_x) +
                               (object.runtime.velocity.y * hit->normal_y);
      if (into_solid < 0.0f) {
        object.runtime.velocity.x -= into_solid * hit->normal_x;
        object.runtime.velocity.y -= into_solid * hit->normal_y;
      }
    }

  } // namespace

  bool is_rotated(const GameObject& object) noexcept {
    return object.transform.rotation_degrees != 0.0f;
  }

  std::array<Point, 4> corners(const GameObject& object) noexcept {
    const OrientedRect rect = oriented_rect(object);

    const float width_x = rect.axis_x * rect.half_width;
    const float width_y = rect.axis_y * rect.half_width;
    const float height_x = -rect.axis_y * rect.half_height;
    const float height_y = rect.axis_x * rect.half_height;

    return {Point{rect.centre_x - width_x - height_x,
                  rect.centre_y - width_y - height_y},
            Point{rect.centre_x + width_x - height_x,
                  rect.centre_y + width_y - height_y},
            Point{rect.centre_x + width_x + height_x,
                  rect.centre_y + width_y + height_y},
            Point{rect.centre_x - width_x + height_x,
                  rect.centre_y - width_y + height_y}};
  }

  std::optional<Penetration> penetration(const GameObject& a,
                                         const GameObject& b) noexcept {
    const OrientedRect rect_a = oriented_rect(a);
    const OrientedRect rect_b = oriented_rect(b);

    const float centre_dx = rect_a.centre_x - rect_b.centre_x;
    const float centre_dy = rect_a.centre_y - rect_b.centre_y;

    const std::array<Axis, 4> axes{Axis{rect_a.axis_x, rect_a.axis_y},
                                   Axis{-rect_a.axis_y, rect_a.axis_x},
                                   Axis{rect_b.axis_x, rect_b.axis_y},
                                   Axis{-rect_b.axis_y, rect_b.axis_x}};

    std::optional<Penetration> smallest;

    for (const Axis& axis : axes) {
      const float distance = (centre_dx * axis.x) + (centre_dy * axis.y);
      const float overlap = projected_radius(rect_a, axis) +
                            projected_radius(rect_b, axis) - std::abs(distance);

      if (overlap <= 0.0f) {
        return std::nullopt;
      }

      if (!smallest || overlap < smallest->depth) {
        const float direction = distance < 0.0f ? -1.0f : 1.0f;
        smallest = Penetration{axis.x * direction, axis.y * direction, overlap};
      }
    }

    return smallest;
  }

  bool is_overlapping(const GameObject& a, const GameObject& b) noexcept {
    if (is_rotated(a) || is_rotated(b)) {
      return penetration(a, b).has_value();
    }

    const RectF a_bounds = a.bounds();
    const RectF b_bounds = b.bounds();

    return a_bounds.x < (b_bounds.x + b_bounds.width) &&
           (a_bounds.x + a_bounds.width) > b_bounds.x &&
           a_bounds.y < (b_bounds.y + b_bounds.height) &&
           (a_bounds.y + a_bounds.height) > b_bounds.y;
  }

  bool are_active_overlapping(const GameObject& a,
                              const GameObject& b) noexcept {
    return a.lifecycle.active && b.lifecycle.active && is_overlapping(a, b);
  }

  void resolve_against_solids(GameObject& object,
                              const GameObjectManager& objects) {
    for (const auto& other : objects.objects()) {
      if (other.identity.id == object.identity.id || !other.lifecycle.active ||
          !other.collision.solid) {
        continue;
      }

      if (!are_active_overlapping(object, other)) {
        continue;
      }

      if (is_rotated(object) || is_rotated(other)) {
        resolve_oriented(object, other);
        continue;
      }

      const RectF object_bounds = object.bounds();
      const RectF other_bounds = other.bounds();

      const float overlap_left =
          (object_bounds.x + object_bounds.width) - other_bounds.x;
      const float overlap_right =
          (other_bounds.x + other_bounds.width) - object_bounds.x;
      const float overlap_top =
          (object_bounds.y + object_bounds.height) - other_bounds.y;
      const float overlap_bottom =
          (other_bounds.y + other_bounds.height) - object_bounds.y;

      const float resolve_x =
          (overlap_left < overlap_right) ? -overlap_left : overlap_right;
      const float resolve_y =
          (overlap_top < overlap_bottom) ? -overlap_top : overlap_bottom;

      if (std::abs(resolve_x) < std::abs(resolve_y)) {
        object.transform.x += resolve_x;
        object.runtime.velocity.x = 0.0f;
      } else {
        object.transform.y += resolve_y;
        object.runtime.velocity.y = 0.0f;
      }
    }
  }
} // namespace prune::collision
