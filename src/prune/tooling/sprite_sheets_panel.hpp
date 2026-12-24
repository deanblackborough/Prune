#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <SDL2/SDL.h>

#include "prune/core/defaults.hpp"
#include "prune/scene/sprite_sheet.hpp"
#include "prune/scene/sprite_sheet_layout.hpp"
#include "prune/tooling/editor/edit_tracker.hpp"

namespace prune {

  class Scene;

  class SpriteSheetsPanel {
  public:
    SpriteSheetsPanel() = default;
    ~SpriteSheetsPanel();

    SpriteSheetsPanel(const SpriteSheetsPanel&) = delete;
    SpriteSheetsPanel& operator=(const SpriteSheetsPanel&) = delete;

    void draw(Scene& scene, SDL_Renderer* renderer);
    void reset();
    void discard_pending_edits() noexcept { m_tracker.reset(); }

  private:
    using NameBuffer = std::array<char, k_max_sheet_name_length + 1>;

    void validate_selection(const SpriteSheetLibrary& library);
    void select_sheet(const SpriteSheetLibrary& library, std::string name);
    void select_sprite(std::string name);

    void draw_new_sheet_section(Scene& scene, SpriteSheetLibrary& library,
                                SDL_Renderer* renderer, bool editable);
    void draw_sheet_selector(Scene& scene, SpriteSheetLibrary& library,
                             bool editable);
    void draw_new_sheet_row(Scene& scene, SpriteSheetLibrary& library,
                            SDL_Renderer* renderer);
    void draw_delete_sheet_button(Scene& scene, SpriteSheetLibrary& library);
    void draw_sheet_fields(Scene& scene, SpriteSheetLibrary& library,
                           SpriteSheet& sheet, const SpriteSheet& before,
                           SDL_Renderer* renderer, bool editable);
    void draw_image_row(Scene& scene, SpriteSheetLibrary& library,
                        SpriteSheet& sheet, SDL_Renderer* renderer);
    void draw_int_row(Scene& scene, SpriteSheetLibrary& library,
                      const SpriteSheet& before, std::string_view command_label,
                      const char* label, const char* id, int& value, int min,
                      int max);
    void draw_sheet_view(Scene& scene, SpriteSheetLibrary& library,
                         SpriteSheet& sheet, bool editable);
    void draw_sprites(Scene& scene, SpriteSheetLibrary& library,
                      SpriteSheet& sheet, const SpriteSheet& before,
                      bool editable);
    void draw_sprite_list(const SpriteSheet& sheet);
    void draw_new_sprite_row(Scene& scene, SpriteSheetLibrary& library,
                             SpriteSheet& sheet);
    void draw_delete_sprite_button(Scene& scene, SpriteSheetLibrary& library,
                                   SpriteSheet& sheet);
    void draw_sprite_range_fields(Scene& scene, SpriteSheetLibrary& library,
                                  SpriteSheet& sheet,
                                  const SpriteSheet& before);

    void pick_cells(Scene& scene, SpriteSheetLibrary& library,
                    SpriteSheet& sheet, SheetCell first, SheetCell last);
    void record_sheet_edit(Scene& scene, const SpriteSheetLibrary& library,
                           const SpriteSheet& sheet_before,
                           std::string_view label);
    void commit_abandoned_edit(Scene& scene, const SpriteSheetLibrary& library);

    enum class TextureLoad { Cached, Reread };

    [[nodiscard]] bool load_texture(SDL_Renderer* renderer,
                                    const std::string& image,
                                    TextureLoad load = TextureLoad::Cached);
    void destroy_texture() noexcept;
    void refresh_images();

    std::string m_selected_sheet;
    std::string m_selected_sprite;
    std::string m_sheet_notice;
    std::string m_sprite_notice;

    NameBuffer m_new_sheet_name{};
    NameBuffer m_new_sprite_name{};

    int m_zoom = 2;
    bool m_scroll_to_sprite = false;
    std::optional<SheetCell> m_anchor;
    std::optional<SheetCell> m_drag_anchor;
    std::optional<SheetCell> m_drag_current;

    std::vector<std::string> m_images;
    std::string m_images_error;
    bool m_images_scanned = false;

    SDL_Texture* m_texture = nullptr;
    int m_texture_width = 0;
    int m_texture_height = 0;
    std::string m_texture_image;
    bool m_texture_attempted = false;

    tooling::editor::EditTracker<SpriteSheet> m_tracker;
  };

} // namespace prune
