#pragma once

#include "imgui.h"

namespace prune::tooling {

  class EditorLayout {
  public:
    [[nodiscard]] static ImGuiWindowFlags fixed_panel_flags();
    [[nodiscard]] static ImVec2 status_bar_padding();

    static void tool_rail();
    static void scene_viewport();
    static void outliner();
    static void inspector();
    static void status_bar();

    static void stats();
    static void command_history();
    static void options();
    static void controls();
  };
} // namespace prune::tooling
