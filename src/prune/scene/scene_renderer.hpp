#pragma once

#include <string>
#include <unordered_map>

#include <SDL2/SDL.h>

#include "prune/scene/game_object.hpp"
#include "prune/scene/scene_camera.hpp"
#include "prune/scene/scene_state.hpp"
#include "prune/scene/text_cache.hpp"

namespace prune {

  class Scene;

  struct SheetTexture {
    SDL_Texture* texture = nullptr;
    int width = 0;
    int height = 0;
  };

  class SceneRenderer {
  public:
    SceneRenderer() = default;
    ~SceneRenderer();

    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    void render(SDL_Renderer* renderer, const Scene& scene,
                const SceneState& state, const SceneCamera& camera,
                const GridOptions& grid_options);
    void clear_cached_textures() noexcept;

  private:
    [[nodiscard]] static bool is_rect_visible(const SceneViewport& viewport,
                                              const SDL_Rect& rect) noexcept;
    [[nodiscard]] static SDL_Rect expanded_rect(const SDL_Rect& rect,
                                                int amount) noexcept;

    void draw_background(SDL_Renderer* renderer, const Scene& scene,
                         const SceneState& state, const SceneCamera& camera);
    void draw_screen_overlays(SDL_Renderer* renderer, const SceneState& state,
                              bool cover_hud) const;
    void draw_grid(SDL_Renderer* renderer, const SceneViewport& viewport,
                   const SceneCamera& camera,
                   const GridOptions& grid_options) const;
    void draw_object(SDL_Renderer* renderer, const SceneState& state,
                     const SceneCamera& camera, const GameObject& object);
    void draw_rectangle_object(SDL_Renderer* renderer, const SceneState& state,
                               const SceneCamera& camera,
                               const GameObject& object);
    void draw_sprite_object(SDL_Renderer* renderer, const SceneState& state,
                            const SceneCamera& camera,
                            const GameObject& object);
    void draw_sprite_sheet_object(SDL_Renderer* renderer,
                                  const SceneState& state,
                                  const SceneCamera& camera,
                                  const GameObject& object,
                                  const SpriteSheetVisual& visual);
    void draw_sprite_fallback(SDL_Renderer* renderer,
                              const SDL_Rect& rect) const;
    void draw_text_object(SDL_Renderer* renderer, const SceneState& state,
                          const SceneCamera& camera, const GameObject& object);
    void draw_debug_overlays(SDL_Renderer* renderer, const SceneState& state,
                             const SceneCamera& camera,
                             const GameObject& object) const;
    void draw_selected_gizmo(SDL_Renderer* renderer,
                             const SDL_Rect& selected_outline,
                             EditorTool current_tool, bool movable,
                             bool scalable, bool rotatable) const;
    void draw_selected_outline(SDL_Renderer* renderer, const Scene& scene,
                               const SceneState& state,
                               const SceneCamera& camera,
                               const GameObject& object) const;
    void draw_multi_selection_bounds(SDL_Renderer* renderer, const Scene& scene,
                                     const SceneState& state,
                                     const SceneCamera& camera) const;
    [[nodiscard]] bool selected_screen_bounds(const SceneState& state,
                                              const SceneCamera& camera,
                                              SDL_Rect& bounds) const;
    [[nodiscard]] bool
    multi_selection_is_movable(const Scene& scene,
                               const SceneState& state) const;

    [[nodiscard]] SDL_Texture* sprite_texture(SDL_Renderer* renderer,
                                              const std::string& sprite_key);
    [[nodiscard]] const SheetTexture& sheet_texture(SDL_Renderer* renderer,
                                                    const std::string& image);
    [[nodiscard]] SDL_Texture* rectangle_texture(SDL_Renderer* renderer);
    [[nodiscard]] SDL_Texture* background_texture(SDL_Renderer* renderer,
                                                  const std::string& key);
    void release_background_texture() noexcept;

    std::unordered_map<std::string, SDL_Texture*> m_sprite_textures;
    std::unordered_map<std::string, SheetTexture> m_sheet_textures;
    SDL_Texture* m_rectangle_texture = nullptr;
    std::string m_background_key;
    SDL_Texture* m_background_texture = nullptr;
    TextCache m_text_cache;
  };
} // namespace prune
