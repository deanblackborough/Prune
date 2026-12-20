#include "prune/tooling/reaction_row.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include <imgui.h>

#include "prune/core/overloaded.hpp"
#include "prune/tooling/imgui/property_table.hpp"

namespace prune::tooling {

  namespace {

    constexpr ImVec4 k_warning_color = ImVec4(1.0f, 0.65f, 0.3f, 1.0f);
    constexpr float k_alpha_drag_speed = 0.005f;
    constexpr float k_seconds_drag_speed = 0.05f;

    bool drag_field(const char* label, const char* id, float& value,
                    float speed, float min, float max, const char* format,
                    const ReactionRowContext& context,
                    ReactionRowResult& result) {
      float edited = value;
      const bool changed = imgui::property_table::drag_float(
          label, id, edited, speed, min, max, format);

      if (changed && std::isfinite(edited)) {
        value = std::clamp(edited, min, max);
      }

      context.tracker.capture_if_activated(context.before);

      if (std::optional<EventBindingLibrary> start =
              context.tracker.take_before_if_deactivated_after_edit()) {
        result.finished_edit = std::move(start);
      }

      return changed;
    }

    void draw_fade_fields(FadeBackground& fade,
                          const ReactionRowContext& context,
                          ReactionRowResult& result) {
      if (!imgui::property_table::begin("##fade_fields")) {
        return;
      }

      drag_field("From", "##from", fade.from_alpha, k_alpha_drag_speed,
                 k_min_fade_alpha, k_max_fade_alpha, "%.2f", context, result);
      drag_field("To", "##to", fade.to_alpha, k_alpha_drag_speed,
                 k_min_fade_alpha, k_max_fade_alpha, "%.2f", context, result);
      drag_field("Over (s)", "##seconds", fade.seconds, k_seconds_drag_speed,
                 k_min_fade_seconds, k_max_fade_seconds, "%.1f", context,
                 result);

      if (context.background_missing) {
        imgui::property_table::begin_row("Status");
        ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
        ImGui::TextWrapped("No background image, so nothing shows");
        ImGui::PopStyleColor();
      }

      imgui::property_table::end();
    }

  } // namespace

  ReactionRowResult draw_reaction_row(Reaction& reaction,
                                      const ReactionRowContext& context) {
    ReactionRowResult result;

    const std::string title(reaction_label(reaction));
    ImGui::TextUnformatted(title.c_str());

    ImGui::BeginDisabled(!context.editable);
    ImGui::SameLine();
    result.test = ImGui::SmallButton("Test");
    ImGui::SameLine();
    result.remove = ImGui::SmallButton("x");

    std::visit(
        overloaded{
            [&](FadeBackground& fade) {
              draw_fade_fields(fade, context, result);
            },
        },
        reaction);

    ImGui::EndDisabled();

    return result;
  }

} // namespace prune::tooling
