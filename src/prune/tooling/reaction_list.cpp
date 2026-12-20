#include "prune/tooling/reaction_list.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "prune/core/defaults.hpp"
#include "prune/editor/editor_command.hpp"
#include "prune/scene/scene.hpp"

namespace prune::tooling {

  namespace {

    constexpr std::string_view k_edit_label = "Change reaction";
    constexpr float k_fired_outline_seconds = 0.5f;

    [[nodiscard]] bool is_playing(const Scene& scene) {
      return !scene.runtime_stopped() && !scene.runtime_paused();
    }

    void record(Scene& scene, std::string_view label,
                const EventBindingLibrary& before,
                const EventBindingLibrary& after, std::string_view detail) {
      if (before == after) {
        return;
      }

      scene.record_editor_command(
          make_event_bindings_change(label, before, after, detail));
    }

    void draw_add_popup(const ReactionListContext& context, SceneEventKind kind,
                        std::string_view id, std::string_view detail,
                        std::string_view subject_concept, bool full) {
      ImGui::BeginDisabled(!context.editable || full);

      if (ImGui::SmallButton("+ Add")) {
        ImGui::OpenPopup("##add_reaction");
      }

      const ImVec2 button_min = ImGui::GetItemRectMin();
      const ImVec2 button_max = ImGui::GetItemRectMax();

      ImGui::EndDisabled();

      ImGui::SetNextWindowPos(ImVec2(button_min.x, button_max.y));

      if (!ImGui::BeginPopup("##add_reaction")) {
        return;
      }

      for (const ReactionKind& reaction_kind : reaction_kinds) {
        if (reaction_kind.needs_subject && subject_concept.empty()) {
          continue;
        }

        const std::string label(reaction_kind.label);

        if (!ImGui::Selectable(label.c_str())) {
          continue;
        }

        const std::optional<Reaction> reaction =
            make_default_reaction(reaction_kind.id);
        std::vector<Reaction>* target =
            context.library.find_or_add_reactions(kind, id);

        if (reaction && target != nullptr &&
            target->size() < k_max_reactions_per_list) {
          target->push_back(*reaction);
          record(context.scene, "Add reaction", context.before, context.library,
                 detail);
        }
      }

      ImGui::EndPopup();
    }

  } // namespace

  void draw_reaction_list(const ReactionListContext& context,
                          SceneEventKind kind, std::string_view id,
                          std::string_view detail,
                          std::string_view subject_concept) {
    ImGui::PushID(static_cast<int>(kind));
    ImGui::PushID(id.data(), id.data() + id.size());

    std::vector<Reaction>* reactions = context.library.find_reactions(kind, id);
    std::optional<std::size_t> remove_index;

    if (reactions != nullptr) {
      for (std::size_t i = 0; i < reactions->size(); ++i) {
        ImGui::PushID(static_cast<int>(i));

        const ReactionRowContext row_context{context.tracker,
                                             context.before,
                                             context.sounds,
                                             context.editable,
                                             context.background_missing,
                                             context.sheets};
        const ReactionRowResult result =
            draw_reaction_row((*reactions)[i], row_context);

        if (result.finished_edit) {
          record(context.scene, k_edit_label, *result.finished_edit,
                 context.library, detail);
        }

        if (result.test) {
          context.scene.preview_reaction((*reactions)[i], subject_concept);
        }

        if (result.remove) {
          remove_index = i;
        }

        ImGui::PopID();
      }
    }

    if (remove_index) {
      reactions->erase(reactions->begin() +
                       static_cast<std::ptrdiff_t>(*remove_index));
      context.library.erase_if_unused(kind, id);
      record(context.scene, "Remove reaction", context.before, context.library,
             detail);
      reactions = context.library.find_reactions(kind, id);
    }

    const bool empty = reactions == nullptr || reactions->empty();
    const bool full = !empty && reactions->size() >= k_max_reactions_per_list;

    draw_add_popup(context, kind, id, detail, subject_concept, full);

    if (empty) {
      ImGui::SameLine();
      ImGui::TextDisabled("Nothing yet.");
    }

    ImGui::PopID();
    ImGui::PopID();
  }

  void draw_event_block(const ReactionListContext& context,
                        const EventDescriptor& descriptor,
                        const RecentEvents* recent) {
    ImGui::PushID(std::string(descriptor.id).c_str());

    const bool fired =
        recent != nullptr && is_playing(context.scene) &&
        recent->fired_within(descriptor.id, k_fired_outline_seconds);
    const ImVec2 outline_start = ImGui::GetCursorScreenPos();

    const std::string title(descriptor.label);
    ImGui::SeparatorText(title.c_str());

    draw_reaction_list(
        context, SceneEventKind::Event, descriptor.id, descriptor.id,
        descriptor.has_subject ? descriptor.owner : std::string_view{});

    if (fired) {
      const ImVec2 outline_end(outline_start.x +
                                   ImGui::GetContentRegionAvail().x,
                               ImGui::GetCursorScreenPos().y);
      ImGui::GetWindowDrawList()->AddRect(
          outline_start, outline_end,
          ImGui::GetColorU32(ImGuiCol_PlotHistogram));
    }

    ImGui::PopID();
  }

  std::string state_hook_title(std::string_view owner,
                               std::string_view state_label,
                               SceneEventKind kind) {
    return std::format("{} {}:{}", owner, state_label,
                       kind == SceneEventKind::StateStop ? "Stop" : "Start");
  }

} // namespace prune::tooling
