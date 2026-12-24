#include "prune/tooling/sprite_sheets_panel.hpp"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <format>
#include <span>

#include <SDL_image.h>
#include <imgui.h>

#include "prune/editor/editor_command.hpp"
#include "prune/resources/sprite_sheet_images.hpp"
#include "prune/scene/scene.hpp"
#include "prune/scene/sprite_sheet_edit.hpp"
#include "prune/tooling/imgui/layout.hpp"
#include "prune/tooling/imgui/literal.hpp"
#include "prune/tooling/imgui/property_table.hpp"

namespace prune {

  namespace {

    constexpr int k_min_zoom = 1;
    constexpr int k_max_zoom = 8;
    constexpr float k_view_height = 260.0f;
    constexpr float k_list_height = 96.0f;
    constexpr float k_drag_speed = 0.25f;
    constexpr float k_min_grid_cell_size = 4.0f;
    constexpr float k_min_numbered_cell_size = 14.0f;
    constexpr std::size_t k_named_users_shown = 4;

    constexpr ImU32 k_backdrop_color = IM_COL32(34, 36, 44, 255);
    constexpr ImU32 k_grid_color = IM_COL32(255, 255, 255, 48);
    constexpr ImU32 k_range_fill_color = IM_COL32(255, 200, 60, 80);
    constexpr ImU32 k_range_border_color = IM_COL32(255, 200, 60, 230);
    constexpr ImU32 k_number_color = IM_COL32(255, 255, 255, 255);
    constexpr ImU32 k_hover_color = IM_COL32(90, 200, 255, 255);
    constexpr ImVec4 k_warning_color = ImVec4(1.0f, 0.65f, 0.3f, 1.0f);

    void record(Scene& scene, std::string_view label,
                const SpriteSheetLibrary& before,
                const SpriteSheetLibrary& after, std::string_view detail = {}) {
      if (before == after) {
        return;
      }

      scene.record_editor_command(
          make_sprite_sheets_change(label, before, after, detail));
    }

    [[nodiscard]] std::string trimmed(std::string_view text) {
      const auto is_space = [](char character) {
        return std::isspace(static_cast<unsigned char>(character)) != 0;
      };

      while (!text.empty() && is_space(text.front())) {
        text.remove_prefix(1);
      }

      while (!text.empty() && is_space(text.back())) {
        text.remove_suffix(1);
      }

      return std::string(text);
    }

    [[nodiscard]] std::string
    join_names(const std::vector<std::string>& names) {
      std::string joined;
      const std::size_t shown = std::min(names.size(), k_named_users_shown);

      for (std::size_t i = 0; i < shown; ++i) {
        if (i > 0) {
          joined += ", ";
        }
        joined += names[i];
      }

      if (names.size() > shown) {
        joined += std::format(" and {} more", names.size() - shown);
      }

      return joined;
    }

    [[nodiscard]] std::string range_text(const SpriteSheet& sheet,
                                         const SheetSprite& sprite) {
      std::string text =
          std::format("{}:{} -> {}:{}", sprite.start_row, sprite.start_col,
                      sprite.end_row, sprite.end_col);

      if (const std::optional<int> count = sprite_frame_count(sheet, sprite)) {
        text +=
            std::format("  ({} {})", *count, *count == 1 ? "frame" : "frames");
      } else {
        text += "  (outside the sheet)";
      }

      return text;
    }

    [[nodiscard]] SpriteSheet* find_sheet(SpriteSheetLibrary& library,
                                          std::string_view name) {
      const auto found =
          std::ranges::find_if(library.sheets, [&](const SpriteSheet& sheet) {
            return sheet.name == name;
          });

      return found == library.sheets.end() ? nullptr : &*found;
    }

    [[nodiscard]] SheetSprite* find_sprite(SpriteSheet& sheet,
                                           std::string_view name) {
      const auto found =
          std::ranges::find_if(sheet.sprites, [&](const SheetSprite& sprite) {
            return sprite.name == name;
          });

      return found == sheet.sprites.end() ? nullptr : &*found;
    }

    [[nodiscard]] std::optional<SheetCell> cell_under(const SpriteSheet& sheet,
                                                      ImVec2 local) {
      const bool inside = local.x >= 0.0f && local.y >= 0.0f &&
                          local.x < static_cast<float>(sheet.width) &&
                          local.y < static_cast<float>(sheet.height);

      if (!inside) {
        return std::nullopt;
      }

      return cell_at(sheet, static_cast<int>(local.x),
                     static_cast<int>(local.y));
    }

    [[nodiscard]] ImVec2 cell_corner(const CellRect& rect, ImVec2 origin,
                                     float zoom) {
      return ImVec2(origin.x + (static_cast<float>(rect.x) * zoom),
                    origin.y + (static_cast<float>(rect.y) * zoom));
    }

    [[nodiscard]] ImVec2 cell_extent(const CellRect& rect, float zoom) {
      return ImVec2(static_cast<float>(rect.width) * zoom,
                    static_cast<float>(rect.height) * zoom);
    }

    [[nodiscard]] int visible_index(float clip_edge, float origin, float period,
                                    int last_index) {
      const float index = std::floor((clip_edge - origin) / period);
      return static_cast<int>(
          std::clamp(index, 0.0f, static_cast<float>(last_index)));
    }

    void scroll_to_sprite(const SpriteSheet& sheet, const SheetSprite* sprite,
                          float zoom) {
      if (sprite == nullptr) {
        return;
      }

      const std::optional<CellRect> rect =
          cell_rect(sheet, sprite->start_row, sprite->start_col);

      if (!rect) {
        return;
      }

      const ImVec2 start = ImGui::GetCursorStartPos();
      const ImVec2 extent = cell_extent(*rect, zoom);
      const ImVec2 corner = cell_corner(*rect, ImVec2(0.0f, 0.0f), zoom);

      ImGui::SetScrollFromPosX(start.x + corner.x + (extent.x * 0.5f), 0.5f);
      ImGui::SetScrollFromPosY(start.y + corner.y + (extent.y * 0.5f), 0.5f);
    }

    void draw_grid(ImDrawList& draw_list, const SpriteSheet& sheet,
                   ImVec2 origin, float zoom) {
      const std::optional<CellSize> size = cell_size(sheet);

      if (!size) {
        return;
      }

      const float cell_width = static_cast<float>(size->width) * zoom;
      const float cell_height = static_cast<float>(size->height) * zoom;

      if (cell_width < k_min_grid_cell_size ||
          cell_height < k_min_grid_cell_size) {
        return;
      }

      const float period_x = static_cast<float>(size->width + sheet.gap) * zoom;
      const float period_y =
          static_cast<float>(size->height + sheet.gap) * zoom;
      const ImVec2 clip_min = draw_list.GetClipRectMin();
      const ImVec2 clip_max = draw_list.GetClipRectMax();

      const int first_col =
          visible_index(clip_min.x, origin.x, period_x, sheet.cells_x - 1);
      const int last_col =
          visible_index(clip_max.x, origin.x, period_x, sheet.cells_x - 1);
      const int first_row =
          visible_index(clip_min.y, origin.y, period_y, sheet.cells_y - 1);
      const int last_row =
          visible_index(clip_max.y, origin.y, period_y, sheet.cells_y - 1);

      for (int row = first_row; row <= last_row; ++row) {
        for (int col = first_col; col <= last_col; ++col) {
          const ImVec2 top_left(origin.x + (static_cast<float>(col) * period_x),
                                origin.y +
                                    (static_cast<float>(row) * period_y));

          draw_list.AddRect(
              top_left,
              ImVec2(top_left.x + cell_width, top_left.y + cell_height),
              k_grid_color);
        }
      }
    }

    void draw_range(ImDrawList& draw_list, const SpriteSheet& sheet,
                    const SheetSprite& shown, ImVec2 origin, float zoom) {
      const std::optional<int> count = sprite_frame_count(sheet, shown);

      if (!count) {
        return;
      }

      const ImVec2 clip_min = draw_list.GetClipRectMin();
      const ImVec2 clip_max = draw_list.GetClipRectMax();

      for (int frame = 0; frame < *count; ++frame) {
        const std::optional<CellRect> rect =
            sprite_frame_rect(sheet, shown, frame);

        if (!rect) {
          continue;
        }

        const ImVec2 top_left = cell_corner(*rect, origin, zoom);
        const ImVec2 extent = cell_extent(*rect, zoom);
        const ImVec2 bottom_right(top_left.x + extent.x, top_left.y + extent.y);

        if (bottom_right.x < clip_min.x || top_left.x > clip_max.x ||
            bottom_right.y < clip_min.y || top_left.y > clip_max.y) {
          continue;
        }

        draw_list.AddRectFilled(top_left, bottom_right, k_range_fill_color);
        draw_list.AddRect(top_left, bottom_right, k_range_border_color);

        if (extent.x >= k_min_numbered_cell_size &&
            extent.y >= k_min_numbered_cell_size) {
          const std::string number = std::format("{}", frame + 1);
          draw_list.AddText(ImVec2(top_left.x + 2.0f, top_left.y + 1.0f),
                            k_number_color, number.c_str());
        }
      }
    }

    struct AddRowResult {
      std::string name;
      bool can_add = false;
      bool submitted = false;
    };

    template <typename CanAdd>
    [[nodiscard]] AddRowResult draw_add_row(std::span<char> buffer,
                                            const char* id, const char* hint,
                                            CanAdd&& can_add_name) {
      const ImGuiStyle& style = ImGui::GetStyle();
      const float button_width =
          ImGui::CalcTextSize("Add").x + (style.FramePadding.x * 2.0f);

      ImGui::PushID(id);
      ImGui::SetNextItemWidth(-(button_width + style.ItemSpacing.x));

      const bool entered =
          ImGui::InputTextWithHint("##name", hint, buffer.data(), buffer.size(),
                                   ImGuiInputTextFlags_EnterReturnsTrue);

      AddRowResult result;
      result.name = trimmed(buffer.data());
      result.can_add = can_add_name(std::string_view(result.name));

      ImGui::SameLine();
      ImGui::BeginDisabled(!result.can_add);
      result.submitted = ImGui::Button("Add") || entered;
      ImGui::EndDisabled();
      ImGui::PopID();

      return result;
    }

    void hint_text(const char* text) {
      ImGui::PushStyleColor(ImGuiCol_Text,
                            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      ImGui::TextWrapped("%s", text);
      ImGui::PopStyleColor();
    }

    void warning_text(const std::string& text) {
      ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
      ImGui::TextWrapped("%s", text.c_str());
      ImGui::PopStyleColor();
    }

  } // namespace

  SpriteSheetsPanel::~SpriteSheetsPanel() { destroy_texture(); }

  void SpriteSheetsPanel::reset() {
    m_selected_sheet.clear();
    m_selected_sprite.clear();
    m_sheet_notice.clear();
    m_sprite_notice.clear();
    m_new_sheet_name = {};
    m_new_sprite_name = {};
    m_anchor.reset();
    m_drag_anchor.reset();
    m_drag_current.reset();
    discard_pending_edits();
    m_scroll_to_sprite = false;
    m_images.clear();
    m_images_error.clear();
    m_images_scanned = false;
  }

  void SpriteSheetsPanel::draw(Scene& scene, SDL_Renderer* renderer) {
    const WorldSceneContext context = scene.world_scene_context();

    if (context.sprite_sheets == nullptr) {
      reset();
      return;
    }

    SpriteSheetLibrary& library = *context.sprite_sheets;
    const bool editable = scene.runtime_stopped();

    validate_selection(library);
    draw_new_sheet_section(scene, library, renderer, editable);
    validate_selection(library);
    draw_sheet_selector(scene, library, editable);
    validate_selection(library);

    SpriteSheet* sheet = find_sheet(library, m_selected_sheet);

    if (sheet == nullptr) {
      commit_abandoned_edit(scene, library);
      return;
    }

    const SpriteSheet before = *sheet;

    draw_sheet_fields(scene, library, *sheet, before, renderer, editable);
    draw_sheet_view(scene, library, *sheet, editable);
    draw_sprites(scene, library, *sheet, before, editable);

    commit_abandoned_edit(scene, library);
  }

  void
  SpriteSheetsPanel::validate_selection(const SpriteSheetLibrary& library) {
    const SpriteSheet* sheet = library.find_sheet(m_selected_sheet);

    if (sheet == nullptr) {
      if (library.sheets.empty()) {
        m_selected_sheet.clear();
        m_selected_sprite.clear();
        m_anchor.reset();
        m_drag_anchor.reset();
        m_drag_current.reset();
        m_tracker.reset();
        return;
      }

      select_sheet(library, library.sheets.front().name);
      return;
    }

    if (sheet->find_sprite(m_selected_sprite) == nullptr) {
      select_sprite(sheet->sprites.empty() ? std::string()
                                           : sheet->sprites.front().name);
    }
  }

  void SpriteSheetsPanel::select_sheet(const SpriteSheetLibrary& library,
                                       std::string name) {
    const SpriteSheet* sheet = library.find_sheet(name);

    m_selected_sheet = std::move(name);
    m_sheet_notice.clear();
    m_tracker.reset();
    select_sprite(sheet == nullptr || sheet->sprites.empty()
                      ? std::string()
                      : sheet->sprites.front().name);
  }

  void SpriteSheetsPanel::select_sprite(std::string name) {
    m_selected_sprite = std::move(name);
    m_scroll_to_sprite = !m_selected_sprite.empty();
    m_sprite_notice.clear();
    m_anchor.reset();
    m_drag_anchor.reset();
    m_drag_current.reset();
  }

  void SpriteSheetsPanel::draw_new_sheet_section(Scene& scene,
                                                 SpriteSheetLibrary& library,
                                                 SDL_Renderer* renderer,
                                                 bool editable) {
    tooling::imgui::layout::header_text("Add sheet");

    ImGui::BeginDisabled(!editable);
    draw_new_sheet_row(scene, library, renderer);
    ImGui::EndDisabled();

    if (library.sheets.empty()) {
      hint_text("A new sheet starts from the first readable image in "
                "assets/sprite-sheets/. Change the image afterwards.");
    }
  }

  void SpriteSheetsPanel::draw_sheet_selector(Scene& scene,
                                              SpriteSheetLibrary& library,
                                              bool editable) {
    tooling::imgui::layout::spacing(2);
    tooling::imgui::layout::header_text("Sheets");

    if (library.sheets.empty()) {
      hint_text("No sprite sheets yet.");
    } else {
      if (tooling::imgui::property_table::begin("##sprite_sheet_pick")) {
        tooling::imgui::property_table::begin_row("Sheet");

        tooling::imgui::literal::combo("##sprite_sheet", m_selected_sheet, [&] {
          int id = 0;

          for (const SpriteSheet& sheet : library.sheets) {
            const bool selected = sheet.name == m_selected_sheet;

            if (tooling::imgui::literal::selectable(sheet.name, selected,
                                                    id++)) {
              select_sheet(library, sheet.name);
            }

            if (selected) {
              ImGui::SetItemDefaultFocus();
            }
          }
        });

        tooling::imgui::property_table::end();
      }

      ImGui::BeginDisabled(!editable);
      draw_delete_sheet_button(scene, library);
      ImGui::EndDisabled();
    }

    if (!m_sheet_notice.empty()) {
      warning_text(m_sheet_notice);
    }
  }

  void SpriteSheetsPanel::draw_new_sheet_row(Scene& scene,
                                             SpriteSheetLibrary& library,
                                             SDL_Renderer* renderer) {
    const AddRowResult row = draw_add_row(
        m_new_sheet_name, "new_sheet", "New sheet name",
        [&](std::string_view name) { return can_add_sheet(library, name); });

    if (!row.submitted) {
      return;
    }

    if (!row.can_add) {
      m_sheet_notice = "A sheet needs a name that is not already used.";
      return;
    }

    refresh_images();

    if (m_images.empty()) {
      m_sheet_notice =
          m_images_error.empty()
              ? "There are no .png images in assets/sprite-sheets/ to use."
              : m_images_error;
      return;
    }

    const auto readable =
        std::ranges::find_if(m_images, [&](const std::string& candidate) {
          return load_texture(renderer, candidate, TextureLoad::Reread);
        });

    if (readable == m_images.end()) {
      m_sheet_notice = m_images.size() == 1
                           ? std::format("Could not read {}.", m_images.front())
                           : "Could not read any of the .png images in "
                             "assets/sprite-sheets/.";
      return;
    }

    const std::string image = *readable;
    const SpriteSheetLibrary before = library;

    if (add_sheet(library, row.name, image, m_texture_width,
                  m_texture_height)) {
      record(scene, "Add sprite sheet", before, library, row.name);
      select_sheet(library, row.name);
      m_new_sheet_name = {};
    }
  }

  void
  SpriteSheetsPanel::draw_delete_sheet_button(Scene& scene,
                                              SpriteSheetLibrary& library) {
    if (m_selected_sheet.empty() || !ImGui::Button("Delete sheet")) {
      return;
    }

    const std::vector<std::string> users =
        scene.sprite_sheet_users(m_selected_sheet, {});

    if (!users.empty()) {
      m_sheet_notice = std::format("{} is used by {}. Change those first.",
                                   m_selected_sheet, join_names(users));
      return;
    }

    const SpriteSheetLibrary before = library;

    if (!remove_sheet(library, m_selected_sheet)) {
      m_sheet_notice = std::format("{} was not found.", m_selected_sheet);
      return;
    }

    record(scene, "Delete sprite sheet", before, library, m_selected_sheet);
    m_sheet_notice.clear();
  }

  void SpriteSheetsPanel::draw_sheet_fields(
      Scene& scene, SpriteSheetLibrary& library, SpriteSheet& sheet,
      const SpriteSheet& before, SDL_Renderer* renderer, bool editable) {
    static_cast<void>(load_texture(renderer, sheet.image));

    ImGui::BeginDisabled(!editable);

    if (tooling::imgui::property_table::begin("##sprite_sheet_fields")) {
      draw_image_row(scene, library, sheet, renderer);

      draw_int_row(scene, library, before, "Change sprite sheet", "Width",
                   "##sheet_width", sheet.width, 1, k_max_sheet_pixels);
      draw_int_row(scene, library, before, "Change sprite sheet", "Height",
                   "##sheet_height", sheet.height, 1, k_max_sheet_pixels);
      draw_int_row(scene, library, before, "Change sprite sheet", "Cells X",
                   "##sheet_cells_x", sheet.cells_x, 1, k_max_sheet_cells);
      draw_int_row(scene, library, before, "Change sprite sheet", "Cells Y",
                   "##sheet_cells_y", sheet.cells_y, 1, k_max_sheet_cells);
      draw_int_row(scene, library, before, "Change sprite sheet", "Gap",
                   "##sheet_gap", sheet.gap, 0, k_max_sheet_gap);

      if (const std::optional<CellSize> size = cell_size(sheet)) {
        const std::string text =
            std::format("{} x {}", size->width, size->height);
        tooling::imgui::property_table::text("Cell size", text.c_str());
      } else {
        tooling::imgui::property_table::begin_row("Cell size");
        ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
        ImGui::TextWrapped("Cells do not fit the sheet");
        ImGui::PopStyleColor();
        ImGui::SetItemTooltip("The width minus the gaps must divide evenly by "
                              "the cells across, and the height by the cells "
                              "down.");
      }

      if (m_texture != nullptr && (m_texture_width != sheet.width ||
                                   m_texture_height != sheet.height)) {
        tooling::imgui::property_table::begin_row("Image size");
        ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
        ImGui::Text("%d x %d", m_texture_width, m_texture_height);
        ImGui::PopStyleColor();
        ImGui::SetItemTooltip("The image is a different size from the width "
                              "and height above, so the grid will not line "
                              "up with it.");
      }

      tooling::imgui::property_table::end();
    }

    ImGui::EndDisabled();
  }

  void SpriteSheetsPanel::draw_image_row(Scene& scene,
                                         SpriteSheetLibrary& library,
                                         SpriteSheet& sheet,
                                         SDL_Renderer* renderer) {
    if (!m_images_scanned) {
      refresh_images();
    }

    const bool known =
        std::ranges::find(m_images, sheet.image) != m_images.end();
    const std::string preview =
        known ? sheet.image : std::format("{} (missing)", sheet.image);

    tooling::imgui::property_table::begin_row("Image");

    if (!ImGui::BeginCombo("##sheet_image", preview.c_str())) {
      return;
    }

    if (ImGui::IsWindowAppearing()) {
      refresh_images();
    }

    if (!m_images_error.empty()) {
      warning_text(m_images_error);
    }

    for (const std::string& image : m_images) {
      const bool selected = image == sheet.image;

      if (!ImGui::Selectable(image.c_str(), selected) || selected) {
        continue;
      }

      if (!load_texture(renderer, image)) {
        m_sheet_notice = std::format("Could not read {}.", image);
        continue;
      }

      const SpriteSheetLibrary before = library;
      sheet.image = image;
      sheet.width = std::clamp(m_texture_width, 1, k_max_sheet_pixels);
      sheet.height = std::clamp(m_texture_height, 1, k_max_sheet_pixels);
      record(scene, "Change sprite sheet image", before, library, image);
      m_sheet_notice.clear();
    }

    ImGui::EndCombo();
  }

  void SpriteSheetsPanel::draw_int_row(Scene& scene,
                                       SpriteSheetLibrary& library,
                                       const SpriteSheet& before,
                                       std::string_view command_label,
                                       const char* label, const char* id,
                                       int& value, int min, int max) {
    tooling::imgui::property_table::begin_row(label);
    if (ImGui::DragInt(id, &value, k_drag_speed, min, max, "%d",
                       ImGuiSliderFlags_AlwaysClamp)) {
      value = std::clamp(value, min, max);
    }

    m_tracker.capture_if_activated(before);

    if (const std::optional<SpriteSheet> start =
            m_tracker.take_before_if_deactivated_after_edit()) {
      record_sheet_edit(scene, library, *start, command_label);
    }
  }

  void SpriteSheetsPanel::draw_sheet_view(Scene& scene,
                                          SpriteSheetLibrary& library,
                                          SpriteSheet& sheet, bool editable) {
    tooling::imgui::layout::header_text("Cells");

    if (m_texture == nullptr) {
      warning_text(
          std::format("Could not read {}.", sheet_image_path(sheet.image)));
      return;
    }

    if (tooling::imgui::property_table::begin("##sheet_view_options")) {
      tooling::imgui::property_table::slider_int("Zoom", "##sheet_zoom", m_zoom,
                                                 k_min_zoom, k_max_zoom);
      tooling::imgui::property_table::end();
    }

    const float zoom = static_cast<float>(m_zoom);
    const ImVec2 image_size(static_cast<float>(m_texture_width) * zoom,
                            static_cast<float>(m_texture_height) * zoom);
    const SheetSprite* sprite = sheet.find_sprite(m_selected_sprite);
    std::optional<SheetCell> under_mouse;

    if (ImGui::BeginChild("##sheet_view", ImVec2(0.0f, k_view_height),
                          ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_HorizontalScrollbar)) {
      const ImVec2 origin = ImGui::GetCursorScreenPos();

      if (m_scroll_to_sprite) {
        m_scroll_to_sprite = false;
        scroll_to_sprite(sheet, sprite, zoom);
      }

      ImGui::InvisibleButton("##sheet_surface", image_size);

      const bool hovered = ImGui::IsItemHovered();
      const bool activated = ImGui::IsItemActivated();
      const bool active = ImGui::IsItemActive();
      const bool deactivated = ImGui::IsItemDeactivated();

      if (hovered || active) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        under_mouse = cell_under(sheet, ImVec2((mouse.x - origin.x) / zoom,
                                               (mouse.y - origin.y) / zoom));
      }

      if (editable && sprite != nullptr && activated && under_mouse) {
        if (!(ImGui::GetIO().KeyShift && m_anchor)) {
          m_anchor = under_mouse;
        }

        m_drag_anchor = m_anchor;
        m_drag_current = under_mouse;
      }

      if (m_drag_anchor && under_mouse && (active || deactivated)) {
        m_drag_current = under_mouse;
      }

      std::optional<SheetSprite> shown;

      if (m_drag_anchor && m_drag_current) {
        if (const std::optional<CellRange> range =
                reading_order_range(sheet, *m_drag_anchor, *m_drag_current)) {
          shown =
              SheetSprite{m_selected_sprite, range->first.row, range->first.col,
                          range->last.row, range->last.col};
        }
      } else if (sprite != nullptr) {
        shown = *sprite;
      }

      ImDrawList& draw_list = *ImGui::GetWindowDrawList();
      const ImVec2 image_end(origin.x + image_size.x, origin.y + image_size.y);

      draw_list.AddRectFilled(origin, image_end, k_backdrop_color);
      draw_list.AddImage(reinterpret_cast<ImTextureID>(m_texture), origin,
                         image_end);
      draw_grid(draw_list, sheet, origin, zoom);

      if (shown) {
        draw_range(draw_list, sheet, *shown, origin, zoom);
      }

      if (under_mouse) {
        if (const std::optional<CellRect> rect =
                cell_rect(sheet, under_mouse->row, under_mouse->col)) {
          const ImVec2 top_left = cell_corner(*rect, origin, zoom);
          const ImVec2 extent = cell_extent(*rect, zoom);

          draw_list.AddRect(
              top_left, ImVec2(top_left.x + extent.x, top_left.y + extent.y),
              k_hover_color, 0.0f, 0, 2.0f);
        }
      }

      if (m_drag_anchor && deactivated) {
        if (m_drag_current) {
          pick_cells(scene, library, sheet, *m_drag_anchor, *m_drag_current);
        }

        m_drag_anchor.reset();
        m_drag_current.reset();
      }
    }

    ImGui::EndChild();

    if (m_drag_anchor && m_drag_current) {
      ImGui::Text("Picking %d:%d -> %d:%d", m_drag_anchor->row,
                  m_drag_anchor->col, m_drag_current->row, m_drag_current->col);
    } else if (under_mouse) {
      ImGui::Text("Row %d, column %d", under_mouse->row, under_mouse->col);
    } else if (sprite == nullptr && editable) {
      ImGui::TextDisabled("Add a sprite below, then drag across its cells.");
    } else {
      ImGui::TextDisabled("Drag across cells to set the sprite's frames.");
    }
  }

  void SpriteSheetsPanel::pick_cells(Scene& scene, SpriteSheetLibrary& library,
                                     SpriteSheet& sheet, SheetCell first,
                                     SheetCell last) {
    const std::optional<CellRange> range =
        reading_order_range(sheet, first, last);
    SheetSprite* sprite = find_sprite(sheet, m_selected_sprite);

    if (!range || sprite == nullptr) {
      return;
    }

    const SpriteSheetLibrary before = library;
    sprite->start_row = range->first.row;
    sprite->start_col = range->first.col;
    sprite->end_row = range->last.row;
    sprite->end_col = range->last.col;

    record(scene, "Pick sprite cells", before, library, sprite->name);
  }

  void SpriteSheetsPanel::draw_sprites(Scene& scene,
                                       SpriteSheetLibrary& library,
                                       SpriteSheet& sheet,
                                       const SpriteSheet& before,
                                       bool editable) {
    tooling::imgui::layout::spacing(2);
    tooling::imgui::layout::header_text("Add sprite");

    ImGui::BeginDisabled(!editable);
    draw_new_sprite_row(scene, library, sheet);
    ImGui::EndDisabled();

    tooling::imgui::layout::spacing(2);
    tooling::imgui::layout::header_text("Sprites");
    draw_sprite_list(sheet);

    ImGui::BeginDisabled(!editable);

    if (find_sprite(sheet, m_selected_sprite) != nullptr) {
      draw_sprite_range_fields(scene, library, sheet, before);
      draw_delete_sprite_button(scene, library, sheet);
    }

    ImGui::EndDisabled();

    if (!m_sprite_notice.empty()) {
      warning_text(m_sprite_notice);
    }
  }

  void SpriteSheetsPanel::draw_sprite_list(const SpriteSheet& sheet) {
    if (ImGui::BeginChild("##sprite_list", ImVec2(0.0f, k_list_height),
                          ImGuiChildFlags_Borders)) {
      if (sheet.sprites.empty()) {
        ImGui::TextDisabled("No sprites yet.");
      }

      int id = 0;

      for (const SheetSprite& sprite : sheet.sprites) {
        const bool selected = sprite.name == m_selected_sprite;
        const std::string label =
            std::format("{}   {}", sprite.name, range_text(sheet, sprite));

        if (tooling::imgui::literal::selectable(label, selected, id++) &&
            !selected) {
          select_sprite(sprite.name);
        }
      }
    }

    ImGui::EndChild();
  }

  void SpriteSheetsPanel::draw_new_sprite_row(Scene& scene,
                                              SpriteSheetLibrary& library,
                                              SpriteSheet& sheet) {
    const AddRowResult row = draw_add_row(
        m_new_sprite_name, "new_sprite", "New sprite name",
        [&](std::string_view name) { return can_add_sprite(sheet, name); });

    if (!row.submitted) {
      return;
    }

    if (!row.can_add) {
      m_sprite_notice =
          "A sprite needs a name that is not already used in this sheet.";
      return;
    }

    const SpriteSheetLibrary before = library;

    if (add_sprite(sheet, row.name)) {
      record(scene, "Add sprite", before, library, row.name);
      select_sprite(row.name);
      m_sprite_notice.clear();
      m_new_sprite_name = {};
    }
  }

  void SpriteSheetsPanel::draw_sprite_range_fields(Scene& scene,
                                                   SpriteSheetLibrary& library,
                                                   SpriteSheet& sheet,
                                                   const SpriteSheet& before) {
    SheetSprite* sprite = find_sprite(sheet, m_selected_sprite);

    if (sprite == nullptr ||
        !tooling::imgui::property_table::begin("##sprite_range")) {
      return;
    }

    const int rows = std::max(1, sheet.cells_y);
    const int columns = std::max(1, sheet.cells_x);

    draw_int_row(scene, library, before, "Change sprite range", "From row",
                 "##sprite_from_row", sprite->start_row, 1, rows);
    draw_int_row(scene, library, before, "Change sprite range", "From column",
                 "##sprite_from_col", sprite->start_col, 1, columns);
    draw_int_row(scene, library, before, "Change sprite range", "To row",
                 "##sprite_to_row", sprite->end_row, 1, rows);
    draw_int_row(scene, library, before, "Change sprite range", "To column",
                 "##sprite_to_col", sprite->end_col, 1, columns);

    if (const std::optional<int> count = sprite_frame_count(sheet, *sprite)) {
      const std::string text = std::format("{}", *count);
      tooling::imgui::property_table::text("Frames", text.c_str());
    } else {
      tooling::imgui::property_table::begin_row("Frames");
      ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
      ImGui::TextWrapped(sprite_cells_in_grid(sheet, *sprite)
                             ? "Finish is before start"
                             : "A cell is outside the grid");
      ImGui::PopStyleColor();
    }

    tooling::imgui::property_table::end();

    hint_text("Frames run left to right and continue on the next row, so a "
              "range over several rows takes every cell between the two ends.");
  }

  void SpriteSheetsPanel::draw_delete_sprite_button(Scene& scene,
                                                    SpriteSheetLibrary& library,
                                                    SpriteSheet& sheet) {
    if (!ImGui::Button("Delete sprite")) {
      return;
    }

    const std::vector<std::string> users =
        scene.sprite_sheet_users(sheet.name, m_selected_sprite);

    if (!users.empty()) {
      m_sprite_notice = std::format("{} is used by {}. Change those first.",
                                    m_selected_sprite, join_names(users));
      return;
    }

    const SpriteSheetLibrary before = library;

    if (!remove_sprite(sheet, m_selected_sprite)) {
      m_sprite_notice = std::format("{} was not found.", m_selected_sprite);
      return;
    }

    record(scene, "Delete sprite", before, library, m_selected_sprite);
    m_sprite_notice.clear();
  }

  void SpriteSheetsPanel::record_sheet_edit(Scene& scene,
                                            const SpriteSheetLibrary& library,
                                            const SpriteSheet& sheet_before,
                                            std::string_view label) {
    SpriteSheetLibrary before = library;

    if (!replace_sheet(before, sheet_before)) {
      return;
    }

    record(scene, label, before, library, sheet_before.name);
  }

  void
  SpriteSheetsPanel::commit_abandoned_edit(Scene& scene,
                                           const SpriteSheetLibrary& library) {
    if (!ImGui::IsMouseReleased(ImGuiMouseButton_Left) ||
        ImGui::IsAnyItemActive()) {
      return;
    }

    if (const std::optional<SpriteSheet> start = m_tracker.take_pending()) {
      record_sheet_edit(scene, library, *start, "Change sprite sheet");
    }
  }

  bool SpriteSheetsPanel::load_texture(SDL_Renderer* renderer,
                                       const std::string& image,
                                       TextureLoad load) {
    if (load == TextureLoad::Cached && m_texture_attempted &&
        image == m_texture_image) {
      return m_texture != nullptr;
    }

    destroy_texture();
    m_texture_image = image;
    m_texture_attempted = true;

    const std::string path = sheet_image_path(image);

    if (path.empty()) {
      return false;
    }

    m_texture = IMG_LoadTexture(renderer, path.c_str());

    if (m_texture == nullptr) {
      return false;
    }

    if (SDL_QueryTexture(m_texture, nullptr, nullptr, &m_texture_width,
                         &m_texture_height) != 0) {
      destroy_texture();
      m_texture_attempted = true;
      m_texture_image = image;
      return false;
    }

    SDL_SetTextureScaleMode(m_texture, SDL_ScaleModeNearest);
    return true;
  }

  void SpriteSheetsPanel::destroy_texture() noexcept {
    if (m_texture != nullptr) {
      SDL_DestroyTexture(m_texture);
      m_texture = nullptr;
    }

    m_texture_width = 0;
    m_texture_height = 0;
    m_texture_image.clear();
    m_texture_attempted = false;
  }

  void SpriteSheetsPanel::refresh_images() {
    SheetImageListing listing = list_sheet_images();

    m_images = std::move(listing.names);
    m_images_error = listing.error ? std::format("Could not read {}: {}.",
                                                 k_sprite_sheet_image_folder,
                                                 listing.error.message())
                                   : std::string();
    m_images_scanned = true;
  }

} // namespace prune
