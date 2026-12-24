#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "prune/core/defaults.hpp"

namespace prune {

  using GameObjectId = std::uint32_t;
  constexpr GameObjectId k_invalid_game_object_id = 0;

  enum class GameObjectType { Authored = 0, Runtime };

  struct EditorFlags {
    bool selectable = true;
    bool renameable = true;
    bool movable = true;
    bool deletable = true;
    bool cloneable = true;
  };

  struct ObjectBehaviour {
    bool persistent = true;
    std::string id;
  };

  enum class Direction { Up = 0, Down, Left, Right };

  enum class RenderType { Rectangle = 0, Sprite, Text, SpriteSheet };

  enum class RenderAnchor { World = 0, Camera };

  struct Transform {
    float x = 0.0f;
    float y = 0.0f;
    float rotation_degrees = 0.0f;
  };

  struct Velocity {
    float x = 0.0f;
    float y = 0.0f;
  };

  struct RectF {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
  };

  struct Size {
    int width = k_default_object_size;
    int height = k_default_object_size;
  };

  struct CollisionSettings {
    bool solid = false;
  };

  struct RectangleVisual {
    float color[3] = {0.3f, 0.8f, 0.5f};
  };

  struct SpriteVisual {
    std::string sprite_key = std::string(k_default_sprite_key);
    bool flip_x = false;
  };

  struct SpriteSheetVisual {
    std::string sheet;
    std::string sprite;
    float frames_per_second = k_default_frames_per_second;
    bool loop = true;
    bool flip_x = false;

    [[nodiscard]] bool operator==(const SpriteSheetVisual&) const = default;
  };

  struct TextVisual {
    std::string text = std::string(k_default_text);
    std::string font_key = std::string(k_default_font_key);
    int size_px = k_default_text_size;
    float color[3] = {1.0f, 1.0f, 1.0f};
  };

  struct RenderData {
    RenderType type = RenderType::Rectangle;
    RenderAnchor anchor = RenderAnchor::World;
    bool visible = true;
    int z_index = 0;

    RectangleVisual rectangle{};
    SpriteVisual sprite{};
    TextVisual text{};
    SpriteSheetVisual sprite_sheet{};
  };

  struct ObjectIdentity {
    GameObjectId id = k_invalid_game_object_id;
    std::string name = "Object";
    GameObjectType type = GameObjectType::Authored;
  };

  // The authored concept this object represents (e.g. "platformer.player"),
  // set once by the owning scene's factory. Distinct from behaviour.id:
  // this answers "what is this object", not "what runtime behaviour does it
  // currently run" — the two happen to share values today, but behaviour
  // toggles will need them to vary independently.
  struct ObjectSemantics {
    std::string concept_id;
  };

  struct OneShotAnimation {
    float elapsed = 0.0f;
    bool preview = false;
  };

  struct ObjectRuntimeState {
    Velocity velocity{};
    Direction facing = Direction::Right;
    float lifetime_remaining = 0.0f;
    int frame = 0;
    float frame_elapsed = 0.0f;
    bool flip_x = false;
    std::optional<SpriteSheetVisual> sprite_sheet_override;
    std::optional<OneShotAnimation> one_shot;
    std::string state;
  };

  struct ObjectLifecycle {
    bool active = true;
  };

  struct GameObject {
    ObjectIdentity identity{};
    ObjectSemantics semantics{};

    Transform transform{};
    Size size{};

    CollisionSettings collision{};
    RenderData render{};

    EditorFlags editor{};
    ObjectBehaviour behaviour{};
    ObjectLifecycle lifecycle{};

    ObjectRuntimeState runtime{};

    [[nodiscard]] RectF bounds() const noexcept;
    [[nodiscard]] bool anchored_to_camera() const noexcept;
    [[nodiscard]] const SpriteSheetVisual* active_sprite_sheet() const noexcept;
    [[nodiscard]] bool authored_flip_x() const noexcept;
    [[nodiscard]] bool mirrored() const noexcept;
  };

  [[nodiscard]] int max_object_size(const GameObject& object) noexcept;

  void set_render_anchor(GameObject& object, RenderAnchor anchor) noexcept;

} // namespace prune
