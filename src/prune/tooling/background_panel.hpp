#pragma once

#include <string_view>

#include <imgui.h>

#include "prune/scene/scene_background.hpp"
#include "prune/tooling/editor/edit_tracker.hpp"

namespace prune {

  class Scene;

  class BackgroundPanel {
  public:
    void draw(Scene& scene);
    void discard_pending_edits() noexcept { m_tracker.reset(); }

  private:
    void draw_fields(Scene& scene, SceneBackground& background);
    void draw_image_row(Scene& scene, SceneBackground& background);
    void draw_checkbox_row(Scene& scene, SceneBackground& background,
                           std::string_view command_label, const char* label,
                           const char* id, bool& value);
    void draw_drag_row(Scene& scene, SceneBackground& background,
                       std::string_view command_label, const char* label,
                       const char* id, float& value, float speed, float min,
                       float max, const char* format, ImGuiSliderFlags flags);
    void commit_abandoned_edit(Scene& scene, const SceneBackground& background);

    tooling::editor::EditTracker<SceneBackground> m_tracker;
  };

} // namespace prune
