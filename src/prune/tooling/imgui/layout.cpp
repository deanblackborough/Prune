#include "prune/tooling/imgui/layout.hpp"

namespace prune::tooling::imgui::layout {

  bool collapsing_header(const char* label, bool default_open) {
    const ImGuiTreeNodeFlags flags =
        default_open ? ImGuiTreeNodeFlags_DefaultOpen : 0;

    ImGui::PushStyleColor(ImGuiCol_Header,
                          ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,
                          ImGui::GetStyleColorVec4(ImGuiCol_FrameBgHovered));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive,
                          ImGui::GetStyleColorVec4(ImGuiCol_FrameBgActive));

    const bool open = ImGui::CollapsingHeader(label, flags);

    ImGui::PopStyleColor(3);
    return open;
  }

  void separator() { ImGui::Separator(); }

  void spacing(int count) {
    for (int i = 0; i < count; ++i) {
      ImGui::Spacing();
    }
  }

  void text(const char* text) { ImGui::TextUnformatted(text); }

  void text_wrapped(const char* text) { ImGui::TextWrapped("%s", text); }

  void header_text(const char* text) {
    ImGui::Spacing();
    ImGui::TextUnformatted(text);
    ImGui::Separator();
    ImGui::Spacing();
  }
} // namespace prune::tooling::imgui::layout
