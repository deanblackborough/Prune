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
    if (object.runtime.state.empty()) {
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
