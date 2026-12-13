#pragma once

#include <string_view>

#include "prune/scene/game_object.hpp"

namespace prune {

  struct ObjectConcept {
    std::string_view id;
    std::string_view label;
    std::string_view purpose;
    std::string_view collision_rule;
    bool runtime_only = false;
    bool selectable = true;
    bool editable = true;
  };

  namespace object_concepts {

    inline constexpr ObjectConcept scene_object{
        "scene.object",
        "Object",
        "An authored scene object with no additional scene-specific meaning.",
        "Uses the object's generic collision settings.",
        false,
        true,
        true};

    inline constexpr ObjectConcept runtime_object{
        "runtime.object",
        "Runtime Object",
        "An object created by gameplay code while the scene is running.",
        "Depends on the scene-specific runtime behaviour.",
        true,
        false,
        false};

    inline constexpr ObjectConcept scene_text{
        "scene.text",
        "Text",
        "Text placed in the scene for display. It has no behaviour of its own.",
        "Does not collide by default. A world-anchored text box can be made "
        "solid, and then blocks like any solid object.",
        false,
        true,
        true};

    [[nodiscard]] inline bool is_text(const GameObject& object) noexcept {
      return object.semantics.concept_id == scene_text.id;
    }

    [[nodiscard]] inline bool
    supports_camera_anchor(const GameObject& object) noexcept {
      return is_text(object) || object.semantics.concept_id == scene_object.id;
    }

    [[nodiscard]] inline ObjectConcept
    fallback_for(const GameObject& object) noexcept {
      if (is_text(object)) {
        return scene_text;
      }

      return object.identity.type == GameObjectType::Runtime ? runtime_object
                                                             : scene_object;
    }

  } // namespace object_concepts

} // namespace prune
