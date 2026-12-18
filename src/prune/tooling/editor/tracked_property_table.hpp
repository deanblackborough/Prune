#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "prune/editor/editor_command.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/tooling/editor/edit_tracker.hpp"

namespace prune {
  class Scene;
}

namespace prune::tooling::editor::tracked_property_table {

  // Which GameObject field an inspector control edits. Used only for the
  // "did this field actually change" check and the undo-history label —
  // unrelated to EditorCommand's own payload shape.
  enum class TrackedField {
    Position,
    Rotation,
    Size,
    RenderType,
    Colour,
    ZIndex,
    Flag,
    Sprite,
    SpriteSheet,
    Rename,
    Text,
    FontSize,
    Font,
    Anchor,
  };

  class ObjectEditTracker {
  public:
    void capture_if_activated(const GameObject& before);
    void commit_if_deactivated_after_edit(Scene& scene, TrackedField field,
                                          const GameObject& after,
                                          std::string_view detail = {});
    void reset() noexcept;

  private:
    EditTracker<GameObject> m_tracker;
  };

  bool drag_float(ObjectEditTracker& tracker, Scene& scene, TrackedField field,
                  GameObject& object, const char* label, const char* id,
                  float& value, float speed = 1.0f, float min = 0.0f,
                  float max = 0.0f, const char* format = "%.3f",
                  std::string_view detail = {});

  bool slider_int(ObjectEditTracker& tracker, Scene& scene, TrackedField field,
                  GameObject& object, const char* label, const char* id,
                  int& value, int min, int max, std::string_view detail = {});

  bool drag_int(ObjectEditTracker& tracker, Scene& scene, TrackedField field,
                GameObject& object, const char* label, const char* id,
                int& value, float speed = 1.0f, int min = 0, int max = 0,
                std::string_view detail = {});

  bool input_text(ObjectEditTracker& tracker, Scene& scene, TrackedField field,
                  GameObject& object, const char* label, const char* id,
                  char* buffer, std::size_t buffer_size, std::string& value,
                  std::string_view detail = {});

  bool color3(ObjectEditTracker& tracker, Scene& scene, TrackedField field,
              GameObject& object, const char* label, const char* id,
              float color[3], std::string_view detail = {});

  bool checkbox(Scene& scene, TrackedField field, GameObject& object,
                const char* label, const char* id, bool& value,
                std::string_view detail = {});

  bool sprite_picker(Scene& scene, TrackedField field, GameObject& object,
                     const char* label, const char* id, std::string& sprite_key,
                     std::string_view detail = {});

  bool commit_if_changed(Scene& scene, TrackedField field,
                         const GameObject& before, const GameObject& after,
                         std::string_view detail = {});

} // namespace prune::tooling::editor::tracked_property_table
