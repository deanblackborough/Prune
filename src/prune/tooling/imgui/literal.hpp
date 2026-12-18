#pragma once

#include <imgui.h>

#include <string>
#include <string_view>
#include <utility>

namespace prune::tooling::imgui::literal {

  bool selectable(std::string_view text, bool selected, int id,
                  ImGuiSelectableFlags flags = ImGuiSelectableFlags_None);

  void combo_preview(std::string_view text);

  template <typename DrawItems>
  void combo(const char* id, std::string preview, DrawItems&& draw_items) {
    if (ImGui::BeginCombo(id, "")) {
      std::forward<DrawItems>(draw_items)();
      ImGui::EndCombo();
    }

    combo_preview(preview);
  }

} // namespace prune::tooling::imgui::literal
