#include <cctype>

#include "imgui.h"

#include "prune/scene/game_object.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/scene.hpp"
#include "prune/tooling/imgui/literal.hpp"
#include "prune/tooling/outliner.hpp"

namespace prune {

  void Outliner::draw(GameObjectManager& objects, EditorSelection& selection,
                      const Scene& scene) {
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##object_search", "Search objects...",
                             m_object_search.data(), m_object_search.size());

    if (ImGui::BeginChild("object_list", ImVec2(0.0f, 0.0f),
                          ImGuiChildFlags_Borders) &&
        ImGui::BeginTable("##objects", 2)) {
      ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 0.6f);
      ImGui::TableSetupColumn("Concept", ImGuiTableColumnFlags_WidthStretch,
                              0.4f);

      const std::string_view filter = m_object_search.data();

      for (const auto& object : objects.objects()) {
        const ObjectConcept object_concept = scene.object_concept_for(object);
        const std::string detail = object_detail(object, object_concept);

        if (!filter.empty() &&
            !contains_case_insensitive(object.identity.name, filter) &&
            !contains_case_insensitive(detail, filter)) {
          continue;
        }

        const bool selectable =
            object_concept.selectable && object.editor.selectable;
        const bool is_selected = selection.is_selected(object.identity.id);

        ImGui::TableNextRow();

        ImGui::TableSetColumnIndex(0);
        ImGui::BeginDisabled(!selectable);
        const bool clicked = tooling::imgui::literal::selectable(
            object.identity.name, is_selected,
            static_cast<int>(object.identity.id),
            ImGuiSelectableFlags_SpanAllColumns);
        ImGui::EndDisabled();

        ImGui::TableSetColumnIndex(1);
        ImGui::TextDisabled("%s", detail.c_str());

        if (clicked) {
          if (ImGui::GetIO().KeyShift) {
            selection.toggle_selected(objects, object.identity.id);
          } else {
            selection.select(objects, object.identity.id);
          }
        }
      }

      ImGui::EndTable();
    }
    ImGui::EndChild();
  }

  std::string Outliner::object_detail(const GameObject& object,
                                      const ObjectConcept& object_concept) {
    std::string detail(object_concept.label);

    if (object_concept.runtime_only) {
      detail += " (runtime)";
    }

    if (!object.lifecycle.active) {
      detail += " (inactive)";
    }

    return detail;
  }

  bool Outliner::contains_case_insensitive(std::string_view text,
                                           std::string_view query) const {
    if (query.empty()) {
      return true;
    }

    auto to_lower = [](unsigned char c) {
      return static_cast<char>(std::tolower(c));
    };

    for (std::size_t i = 0; i + query.size() <= text.size(); ++i) {
      bool matches = true;

      for (std::size_t j = 0; j < query.size(); ++j) {
        if (to_lower(static_cast<unsigned char>(text[i + j])) !=
            to_lower(static_cast<unsigned char>(query[j]))) {
          matches = false;
          break;
        }
      }

      if (matches) {
        return true;
      }
    }

    return false;
  }
} // namespace prune
