#include "prune/tooling/imgui/literal.hpp"

namespace prune::tooling::imgui::literal {

  namespace {

    void draw_clipped_text(ImVec2 position, ImVec2 clip_min, ImVec2 clip_max,
                           std::string_view text) {
      ImGui::PushClipRect(clip_min, clip_max, true);
      ImGui::GetWindowDrawList()->AddText(
          position, ImGui::GetColorU32(ImGuiCol_Text), text.data(),
          text.data() + text.size());
      ImGui::PopClipRect();
    }

  } // namespace

  bool selectable(std::string_view text, bool selected, int id,
                  ImGuiSelectableFlags flags) {
    ImGui::PushID(id);

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::Selectable("##row", selected, flags);

    draw_clipped_text(position, ImGui::GetItemRectMin(),
                      ImGui::GetItemRectMax(), text);

    ImGui::PopID();
    return clicked;
  }

  void combo_preview(std::string_view text) {
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const ImVec2 padding = ImGui::GetStyle().FramePadding;

    draw_clipped_text(ImVec2(min.x + padding.x, min.y + padding.y), min,
                      ImVec2(max.x - ImGui::GetFrameHeight(), max.y), text);
  }

} // namespace prune::tooling::imgui::literal
