#include "prune/scene/game_object.hpp"

#include <cmath>
#include <numbers>

namespace prune {

  int max_object_size(const GameObject& object) noexcept {
    return object.render.type == RenderType::Text ? k_max_text_box_size
                                                  : k_max_object_size;
  }

  void set_render_anchor(GameObject& object, RenderAnchor anchor) noexcept {
    object.render.anchor = anchor;

    if (object.anchored_to_camera()) {
      object.collision.solid = false;
    }
  }

  bool GameObject::anchored_to_camera() const noexcept {
    return render.anchor == RenderAnchor::Camera;
  }

  const SpriteSheetVisual* GameObject::active_sprite_sheet() const noexcept {
    if (runtime.sprite_sheet_override) {
      return &*runtime.sprite_sheet_override;
    }

    if (render.type == RenderType::SpriteSheet) {
      return &render.sprite_sheet;
    }

    return nullptr;
  }

  bool GameObject::authored_flip_x() const noexcept {
    switch (render.type) {
    case RenderType::Sprite:
      return render.sprite.flip_x;

    case RenderType::SpriteSheet:
      return render.sprite_sheet.flip_x;

    case RenderType::Rectangle:
    case RenderType::Text:
      break;
    }

    return false;
  }

  bool GameObject::mirrored() const noexcept {
    return authored_flip_x() != runtime.flip_x;
  }

  RectF GameObject::bounds() const noexcept {
    const float w = static_cast<float>(size.width);
    const float h = static_cast<float>(size.height);

    if (transform.rotation_degrees == 0.0f) {
      return {transform.x, transform.y, w, h};
    }

    const float radians =
        transform.rotation_degrees * (std::numbers::pi_v<float> / 180.0f);
    const float cos_r = std::abs(std::cos(radians));
    const float sin_r = std::abs(std::sin(radians));

    const float half_w = (w * cos_r + h * sin_r) * 0.5f;
    const float half_h = (w * sin_r + h * cos_r) * 0.5f;

    const float center_x = transform.x + w * 0.5f;
    const float center_y = transform.y + h * 0.5f;

    return {center_x - half_w, center_y - half_h, half_w * 2.0f, half_h * 2.0f};
  }
} // namespace prune
