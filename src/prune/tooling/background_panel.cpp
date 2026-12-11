#include "prune/tooling/background_panel.hpp"

#include <cmath>
#include <optional>
#include <string>

#include "prune/editor/editor_command.hpp"
#include "prune/resources/backgrounds.hpp"
#include "prune/scene/scene.hpp"
#include "prune/tooling/imgui/layout.hpp"
#include "prune/tooling/imgui/property_table.hpp"

namespace prune {

  namespace {

    void record_change(Scene& scene, std::string_view label,
                       const SceneBackground& before,
                       const SceneBackground& after,
                       std::string_view detail = {}) {
      if (before == after) {
        return;
      }

      scene.record_editor_command(
          make_background_change(label, before, after, detail));
    }

    [[nodiscard]] std::string image_label(const SceneBackground& background) {
      if (!background.has_image()) {
        return "None";
      }

      if (const BackgroundResource* resource =
              find_background_resource(background.image_key)) {
        return std::string(resource->label);
      }

      return background.image_key;
    }

  } // namespace

  void BackgroundPanel::draw(Scene& scene) {
    const WorldSceneContext context = scene.world_scene_context();

    if (context.background == nullptr) {
      m_tracker.reset();
      return;
    }

    SceneBackground& background = *context.background;

    if (tooling::imgui::layout::collapsing_header("Background")) {
      draw_fields(scene, background);
    }

    commit_abandoned_edit(scene, background);
  }

  void BackgroundPanel::draw_fields(Scene& scene, SceneBackground& background) {
    if (!tooling::imgui::property_table::begin("##background")) {
      return;
    }

    ImGui::BeginDisabled(!scene.runtime_stopped());

    draw_image_row(scene, background);

    ImGui::BeginDisabled(!background.has_image());

    draw_checkbox_row(scene, background, "Change background repeat X",
                      "Repeat X", "##background_repeat_x",
                      background.repeat_x);
    draw_checkbox_row(scene, background, "Change background repeat Y",
                      "Repeat Y", "##background_repeat_y",
                      background.repeat_y);

    draw_drag_row(scene, background, "Change background scale", "Scale",
                  "##background_scale", background.scale, 0.01f,
                  k_min_background_scale, k_max_background_scale, "%.2f",
                  ImGuiSliderFlags_AlwaysClamp);

    draw_drag_row(scene, background, "Change background offset X", "Offset X",
                  "##background_offset_x", background.offset_x, 1.0f, 0.0f,
                  0.0f, "%.1f", ImGuiSliderFlags_None);
    ImGui::SetItemTooltip("World position of the image's top-left corner");

    draw_drag_row(scene, background, "Change background offset Y", "Offset Y",
                  "##background_offset_y", background.offset_y, 1.0f, 0.0f,
                  0.0f, "%.1f", ImGuiSliderFlags_None);
    ImGui::SetItemTooltip("World position of the image's top-left corner");

    draw_checkbox_row(scene, background, "Change background smoothing",
                      "Smooth", "##background_smooth", background.smooth);
    ImGui::SetItemTooltip("Linear filtering for painted art. Off keeps pixels "
                          "sharp.");

    ImGui::EndDisabled();
    ImGui::EndDisabled();

    tooling::imgui::property_table::end();
  }

  void BackgroundPanel::draw_image_row(Scene& scene,
                                       SceneBackground& background) {
    const SceneBackground before = background;
    const std::string preview = image_label(background);

    tooling::imgui::property_table::begin_row("Image");

    if (!ImGui::BeginCombo("##background_image", preview.c_str())) {
      return;
    }

    if (ImGui::Selectable("None", !background.has_image())) {
      background.image_key.clear();
      record_change(scene, "Change background image", before, background,
                    "None");
    }

    for (const BackgroundResource& resource : background_resources()) {
      const bool selected = background.image_key == resource.key;
      const std::string label(resource.label);

      if (ImGui::Selectable(label.c_str(), selected)) {
        background.image_key = std::string(resource.key);
        record_change(scene, "Change background image", before, background,
                      resource.label);
      }

      if (selected) {
        ImGui::SetItemDefaultFocus();
      }
    }

    ImGui::EndCombo();
  }

  void BackgroundPanel::draw_checkbox_row(Scene& scene,
                                          SceneBackground& background,
                                          std::string_view command_label,
                                          const char* label, const char* id,
                                          bool& value) {
    const SceneBackground before = background;

    if (tooling::imgui::property_table::checkbox(label, id, value)) {
      record_change(scene, command_label, before, background);
    }
  }

  void BackgroundPanel::draw_drag_row(Scene& scene, SceneBackground& background,
                                      std::string_view command_label,
                                      const char* label, const char* id,
                                      float& value, float speed, float min,
                                      float max, const char* format,
                                      ImGuiSliderFlags flags) {
    const SceneBackground before = background;
    const float previous = value;

    tooling::imgui::property_table::begin_row(label);
    ImGui::DragFloat(id, &value, speed, min, max, format, flags);

    if (!std::isfinite(value)) {
      value = previous;
    }

    m_tracker.capture_if_activated(before);

    if (const std::optional<SceneBackground> start =
            m_tracker.take_before_if_deactivated_after_edit()) {
      record_change(scene, command_label, *start, background);
    }
  }

  void BackgroundPanel::commit_abandoned_edit(
      Scene& scene, const SceneBackground& background) {
    if (!ImGui::IsMouseReleased(ImGuiMouseButton_Left) ||
        ImGui::IsAnyItemActive()) {
      return;
    }

    if (const std::optional<SceneBackground> start = m_tracker.take_pending()) {
      record_change(scene, "Change background", *start, background);
    }
  }

} // namespace prune
