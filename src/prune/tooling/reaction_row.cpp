#include "prune/tooling/reaction_row.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include <imgui.h>

#include "prune/core/defaults.hpp"
#include "prune/core/overloaded.hpp"
#include "prune/resources/sounds.hpp"
#include "prune/tooling/imgui/literal.hpp"
#include "prune/tooling/imgui/property_table.hpp"

namespace prune::tooling {

  namespace {

    constexpr ImVec4 k_warning_color = ImVec4(1.0f, 0.65f, 0.3f, 1.0f);
    constexpr float k_alpha_drag_speed = 0.005f;
    constexpr float k_seconds_drag_speed = 0.05f;
    constexpr float k_pixels_drag_speed = 0.25f;
    constexpr float k_fps_drag_speed = 0.1f;

    void track_edit(const ReactionRowContext& context,
                    ReactionRowResult& result) {
      context.tracker.capture_if_activated(context.before);

      if (std::optional<EventBindingLibrary> start =
              context.tracker.take_before_if_deactivated_after_edit()) {
        result.finished_edit = std::move(start);
      }
    }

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

      track_edit(context, result);

      return changed;
    }

    void draw_color_row(std::array<float, 3>& color,
                        const ReactionRowContext& context,
                        ReactionRowResult& result) {
      float edited[3] = {color[0], color[1], color[2]};

      if (imgui::property_table::color3("Colour", "##color", edited)) {
        for (std::size_t i = 0; i < color.size(); ++i) {
          if (std::isfinite(edited[i])) {
            color[i] = std::clamp(edited[i], 0.0f, 1.0f);
          }
        }
      }

      track_edit(context, result);
    }

    void draw_cover_hud_row(bool& cover_hud, const ReactionRowContext& context,
                            ReactionRowResult& result) {
      if (imgui::property_table::checkbox("Cover HUD", "##cover_hud",
                                          cover_hud)) {
        result.finished_edit = context.before;
      }
    }

    void draw_flash_fields(FlashScreen& flash,
                           const ReactionRowContext& context,
                           ReactionRowResult& result) {
      if (!imgui::property_table::begin("##flash_fields")) {
        return;
      }

      draw_color_row(flash.color, context, result);
      drag_field("Strength", "##strength", flash.strength, k_alpha_drag_speed,
                 k_min_fade_alpha, k_max_fade_alpha, "%.2f", context, result);
      drag_field("Over (s)", "##seconds", flash.seconds, k_seconds_drag_speed,
                 k_min_flash_seconds, k_max_flash_seconds, "%.2f", context,
                 result);
      draw_cover_hud_row(flash.cover_hud, context, result);

      imgui::property_table::end();
    }

    void draw_shake_fields(ShakeScreen& shake,
                           const ReactionRowContext& context,
                           ReactionRowResult& result) {
      if (!imgui::property_table::begin("##shake_fields")) {
        return;
      }

      drag_field("Strength (px)", "##strength", shake.strength,
                 k_pixels_drag_speed, k_min_shake_pixels, k_max_shake_pixels,
                 "%.1f", context, result);
      drag_field("Over (s)", "##seconds", shake.seconds, k_seconds_drag_speed,
                 k_min_shake_seconds, k_max_shake_seconds, "%.2f", context,
                 result);

      imgui::property_table::end();
    }

    void draw_screen_fade_fields(FadeScreen& fade,
                                 const ReactionRowContext& context,
                                 ReactionRowResult& result) {
      if (!imgui::property_table::begin("##screen_fade_fields")) {
        return;
      }

      draw_color_row(fade.color, context, result);
      drag_field("From", "##from", fade.from_alpha, k_alpha_drag_speed,
                 k_min_fade_alpha, k_max_fade_alpha, "%.2f", context, result);
      drag_field("To", "##to", fade.to_alpha, k_alpha_drag_speed,
                 k_min_fade_alpha, k_max_fade_alpha, "%.2f", context, result);
      drag_field("Over (s)", "##seconds", fade.seconds, k_seconds_drag_speed,
                 k_min_fade_seconds, k_max_fade_seconds, "%.1f", context,
                 result);
      draw_cover_hud_row(fade.cover_hud, context, result);

      imgui::property_table::end();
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

    [[nodiscard]] const char* animation_warning(StateSpriteStatus status) {
      switch (status) {
      case StateSpriteStatus::Unset:
        return "Pick a sheet";
      case StateSpriteStatus::NeedsSprite:
        return "Pick a sprite";
      case StateSpriteStatus::NotInSheets:
        return "Not in this scene's sheets";
      case StateSpriteStatus::NoDrawableCell:
        return "No cell to draw, so a placeholder is shown";
      case StateSpriteStatus::Ready:
        break;
      }

      return nullptr;
    }

    void draw_animation_sheet_row(PlayAnimation& animation,
                                  const ReactionRowContext& context,
                                  ReactionRowResult& result) {
      imgui::property_table::begin_row("Sheet");

      imgui::literal::combo(
          "##animation_sheet",
          animation.sheet.empty() ? std::string("None") : animation.sheet, [&] {
            if (context.sheets == nullptr) {
              return;
            }

            int row = 0;

            for (const SpriteSheet& sheet : context.sheets->sheets) {
              const bool selected = sheet.name == animation.sheet;

              if (imgui::literal::selectable(sheet.name, selected, row++) &&
                  !selected) {
                animation.sheet = sheet.name;
                animation.sprite = sheet.sprites.empty()
                                       ? std::string()
                                       : sheet.sprites.front().name;
                result.finished_edit = context.before;
              }
            }
          });
    }

    void draw_animation_sprite_row(PlayAnimation& animation,
                                   const ReactionRowContext& context,
                                   ReactionRowResult& result) {
      const SpriteSheet* sheet =
          context.sheets != nullptr
              ? context.sheets->find_sheet(animation.sheet)
              : nullptr;

      imgui::property_table::begin_row("Sprite");

      ImGui::BeginDisabled(sheet == nullptr);

      imgui::literal::combo(
          "##animation_sprite",
          animation.sprite.empty() ? std::string("None") : animation.sprite,
          [&] {
            if (sheet == nullptr) {
              return;
            }

            int row = 0;

            for (const SheetSprite& sprite : sheet->sprites) {
              const bool selected = sprite.name == animation.sprite;

              if (imgui::literal::selectable(sprite.name, selected, row++) &&
                  !selected) {
                animation.sprite = sprite.name;
                result.finished_edit = context.before;
              }
            }
          });

      ImGui::EndDisabled();
    }

    void draw_animation_fields(PlayAnimation& animation,
                               const ReactionRowContext& context,
                               ReactionRowResult& result) {
      if (!imgui::property_table::begin("##animation_fields")) {
        return;
      }

      draw_animation_sheet_row(animation, context, result);
      draw_animation_sprite_row(animation, context, result);
      drag_field("Speed (fps)", "##animation_fps", animation.frames_per_second,
                 k_fps_drag_speed, k_min_frames_per_second,
                 k_max_frames_per_second, "%.1f", context, result);

      if (const char* warning = animation_warning(state_sprite_status(
              context.sheets, animation_sprite(animation)))) {
        imgui::property_table::begin_row("Status");
        ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
        ImGui::TextWrapped("%s", warning);
        ImGui::PopStyleColor();
      }

      imgui::property_table::end();
    }

    void draw_sound_fields(PlaySound& sound, const ReactionRowContext& context,
                           ReactionRowResult& result) {
      SoundChoices& choices = context.sounds;
      choices.ensure_scanned();

      if (!imgui::property_table::begin("##sound_fields")) {
        return;
      }

      const bool chosen = !sound.name.empty();
      const bool known =
          !chosen || std::ranges::find(choices.names(), sound.name) !=
                         choices.names().end();
      const std::string preview =
          !chosen ? std::string("None")
                  : (known ? sound.name : sound.name + " (missing)");

      imgui::property_table::begin_row("Sound");

      imgui::literal::combo("##sound", preview, [&] {
        if (ImGui::IsWindowAppearing()) {
          choices.refresh();
        }

        if (!choices.error().empty()) {
          ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
          ImGui::TextWrapped("%s", choices.error().c_str());
          ImGui::PopStyleColor();
        } else if (choices.names().empty()) {
          ImGui::TextDisabled("No .wav files in %s", k_sound_folder.data());
        }

        int row = 0;

        for (const std::string& name : choices.names()) {
          const bool selected = name == sound.name;

          if (imgui::literal::selectable(name, selected, row++) && !selected) {
            sound.name = name;
            result.finished_edit = context.before;
          }
        }
      });

      if (!chosen || !known) {
        imgui::property_table::begin_row("Status");
        ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
        ImGui::TextWrapped("%s", !chosen ? "Pick a sound"
                                         : "Not in the sound folder");
        ImGui::PopStyleColor();
      }

      imgui::property_table::end();
    }

  } // namespace

  void SoundChoices::refresh() {
    SoundListing listing = list_sounds();
    m_names = std::move(listing.names);
    m_error = listing.error ? std::string("Could not read the sound folder: ") +
                                  listing.error.message()
                            : std::string();
    m_scanned = true;
  }

  void SoundChoices::ensure_scanned() {
    if (!m_scanned) {
      refresh();
    }
  }

  void SoundChoices::reset() noexcept {
    m_names.clear();
    m_error.clear();
    m_scanned = false;
  }

  ReactionRowResult draw_reaction_row(Reaction& reaction,
                                      const ReactionRowContext& context) {
    ReactionRowResult result;

    const std::string title(reaction_label(reaction));
    ImGui::TextUnformatted(title.c_str());

    ImGui::BeginDisabled(!context.editable);
    ImGui::SameLine();
    result.test = ImGui::SmallButton("Test");

    const float remove_width =
        ImGui::CalcTextSize("x").x + ImGui::GetStyle().FramePadding.x * 2.0f;
    const float right_edge =
        ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;

    ImGui::SameLine(right_edge - remove_width);
    result.remove = ImGui::SmallButton("x");

    std::visit(overloaded{
                   [&](FadeBackground& fade) {
                     draw_fade_fields(fade, context, result);
                   },
                   [&](PlaySound& sound) {
                     draw_sound_fields(sound, context, result);
                   },
                   [&](FlashScreen& flash) {
                     draw_flash_fields(flash, context, result);
                   },
                   [&](FadeScreen& fade) {
                     draw_screen_fade_fields(fade, context, result);
                   },
                   [&](ShakeScreen& shake) {
                     draw_shake_fields(shake, context, result);
                   },
                   [&](PlayAnimation& animation) {
                     draw_animation_fields(animation, context, result);
                   },
               },
               reaction);

    ImGui::EndDisabled();

    return result;
  }

} // namespace prune::tooling
