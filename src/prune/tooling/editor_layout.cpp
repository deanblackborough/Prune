#include <algorithm>

#include "imgui.h"

#include "prune/tooling/editor_layout.hpp"

namespace prune::tooling {

  namespace {

    constexpr float k_gap = 4.0f;

    constexpr float k_rail_width = 112.0f;

    constexpr float k_outliner_share = 0.34f;
    constexpr float k_min_outliner_height = 180.0f;
    constexpr float k_max_outliner_height = 340.0f;
    constexpr float k_min_inspector_height = 200.0f;

    constexpr float k_status_padding_x = 8.0f;
    constexpr float k_status_padding_y = 3.0f;

    constexpr float k_scene_min_width = 320.0f;
    constexpr float k_scene_min_height = 240.0f;

    constexpr float k_floating_inset = 12.0f;

    constexpr float k_stats_width = 300.0f;
    constexpr float k_stats_height = 320.0f;

    constexpr float k_command_history_width = 340.0f;
    constexpr float k_command_history_height = 320.0f;

    constexpr float k_options_width = 306.0f;
    constexpr float k_options_height = 308.0f;

    constexpr float k_controls_width = 377.0f;
    constexpr float k_controls_height = 215.0f;

    struct Rect {
      ImVec2 pos;
      ImVec2 size;
    };

    struct LayoutMetrics {
      Rect rail;
      Rect viewport;
      Rect outliner;
      Rect inspector;
      Rect status;
    };

    [[nodiscard]] float sidebar_width(const float work_width) {
      return std::clamp(work_width * 0.24f, 320.0f, 380.0f);
    }

    [[nodiscard]] LayoutMetrics metrics() {
      const ImGuiViewport* viewport = ImGui::GetMainViewport();

      const float left = viewport->WorkPos.x + k_gap;
      const float top = viewport->WorkPos.y + k_gap;
      const float width = std::max(0.0f, viewport->WorkSize.x - (k_gap * 2.0f));
      const float height =
          std::max(0.0f, viewport->WorkSize.y - (k_gap * 2.0f));

      const float status_height =
          ImGui::GetTextLineHeight() + (k_status_padding_y * 2.0f);
      const float panels_height =
          std::max(k_scene_min_height, height - status_height - k_gap);

      const float sidebar_w = sidebar_width(viewport->WorkSize.x);
      const float sidebar_x = left + std::max(0.0f, width - sidebar_w);

      const float viewport_x = left + k_rail_width + k_gap;
      const float viewport_w =
          std::max(k_scene_min_width, sidebar_x - k_gap - viewport_x);

      const float outliner_h =
          std::clamp(panels_height * k_outliner_share, k_min_outliner_height,
                     k_max_outliner_height);
      const float inspector_h =
          std::max(k_min_inspector_height, panels_height - outliner_h - k_gap);

      LayoutMetrics layout{};
      layout.rail = {ImVec2(left, top), ImVec2(k_rail_width, panels_height)};
      layout.viewport = {ImVec2(viewport_x, top),
                         ImVec2(viewport_w, panels_height)};
      layout.outliner = {ImVec2(sidebar_x, top), ImVec2(sidebar_w, outliner_h)};
      layout.inspector = {ImVec2(sidebar_x, top + outliner_h + k_gap),
                          ImVec2(sidebar_w, inspector_h)};
      layout.status = {ImVec2(left, top + panels_height + k_gap),
                       ImVec2(width, status_height)};

      return layout;
    }

    void set_fixed_window(const Rect& rect) {
      ImGui::SetNextWindowPos(rect.pos, ImGuiCond_Always);
      ImGui::SetNextWindowSize(rect.size, ImGuiCond_Always);
    }

    void set_window_default(const ImVec2 position, const ImVec2 size) {
      ImGui::SetNextWindowPos(position, ImGuiCond_FirstUseEver);
      ImGui::SetNextWindowSize(size, ImGuiCond_FirstUseEver);
    }

    void set_centered_window_default(const ImVec2 size) {
      ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),
                              ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));

      ImGui::SetNextWindowSize(size, ImGuiCond_FirstUseEver);
    }

  } // namespace

  ImGuiWindowFlags EditorLayout::fixed_panel_flags() {
    return ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
           ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
           ImGuiWindowFlags_NoSavedSettings |
           ImGuiWindowFlags_NoBringToFrontOnFocus;
  }

  ImVec2 EditorLayout::status_bar_padding() {
    return ImVec2(k_status_padding_x, k_status_padding_y);
  }

  void EditorLayout::tool_rail() { set_fixed_window(metrics().rail); }

  void EditorLayout::scene_viewport() { set_fixed_window(metrics().viewport); }

  void EditorLayout::outliner() { set_fixed_window(metrics().outliner); }

  void EditorLayout::inspector() { set_fixed_window(metrics().inspector); }

  void EditorLayout::status_bar() { set_fixed_window(metrics().status); }

  void EditorLayout::stats() {
    const ImVec2 origin = metrics().viewport.pos;

    set_window_default(
        ImVec2(origin.x + k_floating_inset, origin.y + k_floating_inset),
        ImVec2(k_stats_width, k_stats_height));
  }

  void EditorLayout::command_history() {
    const ImVec2 origin = metrics().viewport.pos;

    set_window_default(
        ImVec2(origin.x + k_floating_inset,
               origin.y + k_floating_inset + k_stats_height + k_gap),
        ImVec2(k_command_history_width, k_command_history_height));
  }

  void EditorLayout::options() {
    set_centered_window_default(ImVec2(k_options_width, k_options_height));
  }

  void EditorLayout::controls() {
    set_centered_window_default(ImVec2(k_controls_width, k_controls_height));
  }

} // namespace prune::tooling
