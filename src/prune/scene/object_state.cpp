#include "prune/scene/object_state.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace prune {

  bool report_state(ObjectRuntimeState& runtime, std::string_view state) {
    if (runtime.state == state) {
      return false;
    }

    const bool first_report = runtime.state.empty();
    runtime.state.assign(state);
    return !first_report;
  }

  bool report_state(GameObject& object, std::string_view state,
                    SceneEventQueue& events) {
    if (object.runtime.state == state) {
      return false;
    }

    const std::string previous = object.runtime.state;

    if (!report_state(object.runtime, state)) {
      return false;
    }

    events.emit(previous, object.identity.id, SceneEventKind::StateStop);
    events.emit(state, object.identity.id, SceneEventKind::StateStart);
    return true;
  }

  void apply_state_sprite(GameObject& object,
                          const EventBindingLibrary& bindings) {
    if (object.runtime.state.empty() || object.runtime.one_shot) {
      return;
    }

    const StateBinding* binding = bindings.find_state(object.runtime.state);
    std::optional<SpriteSheetVisual> chosen =
        binding != nullptr ? state_sprite_visual(binding->sprite)
                           : std::nullopt;

    if (object.runtime.sprite_sheet_override == chosen) {
      return;
    }

    object.runtime.sprite_sheet_override = std::move(chosen);
    object.runtime.frame = 0;
    object.runtime.frame_elapsed = 0.0f;
  }

  bool start_one_shot(GameObject& object, const PlayAnimation& animation,
                      bool preview) {
    if (!object.lifecycle.active || object.runtime.one_shot) {
      return false;
    }

    std::optional<SpriteSheetVisual> visual =
        state_sprite_visual(animation_sprite(clamp_animation(animation)));

    if (!visual) {
      return false;
    }

    object.runtime.sprite_sheet_override = std::move(visual);
    object.runtime.frame = 0;
    object.runtime.frame_elapsed = 0.0f;
    object.runtime.one_shot =
        OneShotAnimation{.elapsed = 0.0f, .preview = preview};
    return true;
  }

  void finish_one_shot(ObjectRuntimeState& runtime) noexcept {
    runtime.sprite_sheet_override.reset();
    runtime.one_shot.reset();
    runtime.frame = 0;
    runtime.frame_elapsed = 0.0f;
  }

  bool has_preview_one_shot(const GameObjectManager& objects) {
    return std::ranges::any_of(objects.objects(), [](const GameObject& object) {
      return object.runtime.one_shot && object.runtime.one_shot->preview;
    });
  }

  void clear_preview_one_shots(GameObjectManager& objects) {
    for (GameObject& object : objects.objects()) {
      if (object.runtime.one_shot && object.runtime.one_shot->preview) {
        finish_one_shot(object.runtime);
      }
    }
  }

  void apply_state_sprites(GameObjectManager& objects,
                           const EventBindingLibrary& bindings) {
    for (GameObject& object : objects.objects()) {
      apply_state_sprite(object, bindings);
    }
  }

  int count_active_objects_with_concept(const GameObjectManager& objects,
                                        std::string_view concept_id) noexcept {
    return static_cast<int>(
        std::ranges::count_if(objects.objects(), [&](const GameObject& object) {
          return object.lifecycle.active &&
                 object.semantics.concept_id == concept_id;
        }));
  }

  bool any_active_object_in_state(const GameObjectManager& objects,
                                  std::string_view concept_id,
                                  std::string_view state_id) noexcept {
    if (state_id.empty()) {
      return false;
    }

    return std::ranges::any_of(
        objects.objects(), [&](const GameObject& object) {
          return object.lifecycle.active &&
                 object.semantics.concept_id == concept_id &&
                 object.runtime.state == state_id;
        });
  }

} // namespace prune
