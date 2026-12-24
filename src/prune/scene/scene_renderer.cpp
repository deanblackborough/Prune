#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include <SDL_image.h>

#include "prune/editor/tools/transform_gizmo.hpp"
#include "prune/resources/backgrounds.hpp"
#include "prune/resources/sprite_sheet_images.hpp"
#include "prune/resources/sprites.hpp"
#include "prune/scene/background_layout.hpp"
#include "prune/scene/collision.hpp"
#include "prune/scene/scene.hpp"
#include "prune/scene/scene_effects.hpp"
#include "prune/scene/scene_renderer.hpp"
#include "prune/scene/sprite_sheet_layout.hpp"
#include "prune/scene/text_layout.hpp"

namespace prune {

  namespace {

    void draw_oriented_outline(SDL_Renderer* renderer,
                               const SceneCamera& scene_camera,
                               const GameObject& object) {
      const Camera& camera = scene_camera.active();
      const float zoom = std::max(camera.zoom, 0.01f);

      std::array<SDL_Point, 5> points{};
      const std::array<collision::Point, 4> corners =
          collision::corners(object);

      for (std::size_t i = 0; i < corners.size(); ++i) {
        points[i] = SDL_Point{
            static_cast<int>(std::round((corners[i].x - camera.x) * zoom)),
            static_cast<int>(std::round((corners[i].y - camera.y) * zoom))};
      }

      points[4] = points[0];

      SDL_RenderDrawLines(renderer, points.data(),
                          static_cast<int>(points.size()));
    }

  } // namespace

  SceneRenderer::~SceneRenderer() { clear_cached_textures(); }

  void SceneRenderer::clear_cached_textures() noexcept {
    for (auto& [key, texture] : m_sprite_textures) {
      if (texture) {
        SDL_DestroyTexture(texture);
      }
    }

    m_sprite_textures.clear();

    for (auto& [image, sheet] : m_sheet_textures) {
      if (sheet.texture) {
        SDL_DestroyTexture(sheet.texture);
      }
    }

    m_sheet_textures.clear();

    if (m_rectangle_texture) {
      SDL_DestroyTexture(m_rectangle_texture);
      m_rectangle_texture = nullptr;
    }

    release_background_texture();
    m_text_cache.clear();
  }

  void SceneRenderer::release_background_texture() noexcept {
    if (m_background_texture) {
      SDL_DestroyTexture(m_background_texture);
      m_background_texture = nullptr;
    }

    m_background_key.clear();
  }

  bool SceneRenderer::is_rect_visible(const SceneViewport& viewport,
                                      const SDL_Rect& rect) noexcept {
    return rect.x + rect.w >= 0 && rect.y + rect.h >= 0 &&
           rect.x < viewport.width && rect.y < viewport.height;
  }

  SDL_Rect SceneRenderer::expanded_rect(const SDL_Rect& rect,
                                        int amount) noexcept {
    return SDL_Rect{rect.x - amount, rect.y - amount, rect.w + amount * 2,
                    rect.h + amount * 2};
  }

  void SceneRenderer::draw_background(SDL_Renderer* renderer,
                                      const Scene& scene,
                                      const SceneState& state,
                                      const SceneCamera& camera) {
    const SceneBackground& background = state.background;

    if (!background.has_image()) {
      release_background_texture();
      return;
    }

    if (scene.runtime_stopped() &&
        !state.editor.scene_options.show_background_while_editing) {
      return;
    }

    SDL_Texture* texture = background_texture(renderer, background.image_key);
    if (!texture) {
      return;
    }

    const std::uint8_t alpha_mod =
        unit_to_byte(state.world.effects.background_alpha);
    if (alpha_mod == 0) {
      return;
    }

    SDL_SetTextureAlphaMod(texture, alpha_mod);

    int image_width = 0;
    int image_height = 0;
    if (SDL_QueryTexture(texture, nullptr, nullptr, &image_width,
                         &image_height) != 0) {
      return;
    }

    SDL_SetTextureScaleMode(texture, background.smooth ? SDL_ScaleModeLinear
                                                       : SDL_ScaleModeNearest);

    const SceneViewport& viewport = state.editor.viewport;

    for (const SDL_Rect& tile :
         layout_background_tiles(image_width, image_height, camera.active(),
                                 viewport.width, viewport.height, background)) {
      SDL_RenderCopy(renderer, texture, nullptr, &tile);
    }
  }

  namespace {

    void fill_overlay(SDL_Renderer* renderer, const SceneViewport& viewport,
                      const std::array<float, 3>& color, float alpha) {
      const std::uint8_t alpha_byte = unit_to_byte(alpha);
      if (alpha_byte == 0) {
        return;
      }

      const SDL_Rect area{0, 0, viewport.width, viewport.height};

      SDL_BlendMode previous_mode = SDL_BLENDMODE_NONE;
      SDL_GetRenderDrawBlendMode(renderer, &previous_mode);
      SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
      SDL_SetRenderDrawColor(renderer, unit_to_byte(color[0]),
                             unit_to_byte(color[1]), unit_to_byte(color[2]),
                             alpha_byte);
      SDL_RenderFillRect(renderer, &area);
      SDL_SetRenderDrawBlendMode(renderer, previous_mode);
    }

  } // namespace

  void SceneRenderer::draw_screen_overlays(SDL_Renderer* renderer,
                                           const SceneState& state,
                                           bool cover_hud) const {
    const SceneEffects& effects = state.world.effects;
    const SceneViewport& viewport = state.editor.viewport;

    if (effects.screen_fade && effects.screen_fade->cover_hud == cover_hud) {
      fill_overlay(renderer, viewport, effects.screen_fade->color,
                   fade_alpha(effects.screen_fade->fade));
    }

    if (effects.flash && effects.flash->cover_hud == cover_hud) {
      fill_overlay(renderer, viewport, effects.flash->color,
                   flash_alpha(*effects.flash));
    }
  }

  void SceneRenderer::draw_grid(SDL_Renderer* renderer,
                                const SceneViewport& viewport,
                                const SceneCamera& scene_camera,
                                const GridOptions& grid_options) const {
    if (!grid_options.show_grid || grid_options.grid_size <= 1) {
      return;
    }

    const int grid_size = std::max(1, grid_options.grid_size);
    const int major_every = 4; // 16px * 4 = 64px

    const Camera& camera = scene_camera.active();

    const float zoom = std::max(camera.zoom, 0.01f);

    const float left_world = camera.x;
    const float right_world =
        camera.x + (static_cast<float>(viewport.width) / zoom);
    const float top_world = camera.y;
    const float bottom_world =
        camera.y + (static_cast<float>(viewport.height) / zoom);

    const float first_vertical_world =
        std::floor(left_world / static_cast<float>(grid_size)) *
        static_cast<float>(grid_size);

    const float first_horizontal_world =
        std::floor(top_world / static_cast<float>(grid_size)) *
        static_cast<float>(grid_size);

    const int vertical_line_count =
        static_cast<int>(std::ceil((right_world - first_vertical_world) /
                                   static_cast<float>(grid_size))) +
        1;

    for (int i = 0; i < vertical_line_count; ++i) {
      const float world_x =
          first_vertical_world + static_cast<float>(i * grid_size);

      if (world_x > right_world) {
        break;
      }

      const int grid_index =
          static_cast<int>(std::round(world_x / static_cast<float>(grid_size)));
      const bool is_origin = grid_index == 0;
      const bool is_major = grid_index % major_every == 0;

      if (is_origin) {
        SDL_SetRenderDrawColor(renderer, 130, 90, 160, 110);
      } else if (is_major) {
        SDL_SetRenderDrawColor(renderer, 74, 52, 96, 70);
      } else {
        SDL_SetRenderDrawColor(renderer, 48, 34, 64, 55);
      }

      const int screen_x =
          static_cast<int>(std::round((world_x - camera.x) * zoom));
      SDL_RenderDrawLine(renderer, screen_x, 0, screen_x, viewport.height);
    }

    const int horizontal_line_count =
        static_cast<int>(std::ceil((bottom_world - first_horizontal_world) /
                                   static_cast<float>(grid_size))) +
        1;

    for (int i = 0; i < horizontal_line_count; ++i) {
      const float world_y =
          first_horizontal_world + static_cast<float>(i * grid_size);

      if (world_y > bottom_world) {
        break;
      }

      const int grid_index =
          static_cast<int>(std::round(world_y / static_cast<float>(grid_size)));
      const bool is_origin = grid_index == 0;
      const bool is_major = grid_index % major_every == 0;

      if (is_origin) {
        SDL_SetRenderDrawColor(renderer, 130, 90, 160, 110);
      } else if (is_major) {
        SDL_SetRenderDrawColor(renderer, 74, 52, 96, 90);
      } else {
        SDL_SetRenderDrawColor(renderer, 48, 34, 64, 55);
      }

      const int screen_y =
          static_cast<int>(std::round((world_y - camera.y) * zoom));
      SDL_RenderDrawLine(renderer, 0, screen_y, viewport.width, screen_y);
    }
  }

  void SceneRenderer::draw_object(SDL_Renderer* renderer,
                                  const SceneState& state,
                                  const SceneCamera& camera,
                                  const GameObject& object) {
    if (const SpriteSheetVisual* visual = object.active_sprite_sheet()) {
      draw_sprite_sheet_object(renderer, state, camera, object, *visual);
      return;
    }

    switch (object.render.type) {
    case RenderType::Rectangle:
      draw_rectangle_object(renderer, state, camera, object);
      break;

    case RenderType::Sprite:
      draw_sprite_object(renderer, state, camera, object);
      break;

    case RenderType::Text:
      draw_text_object(renderer, state, camera, object);
      break;

    case RenderType::SpriteSheet:
      break;
    }
  }

  void SceneRenderer::draw_rectangle_object(SDL_Renderer* renderer,
                                            const SceneState& state,
                                            const SceneCamera& camera,
                                            const GameObject& object) {
    const SDL_Rect rect = camera.screen_rect(object);

    if (!is_rect_visible(state.editor.viewport, camera.screen_bounds(object))) {
      return;
    }

    const Uint8 red =
        static_cast<Uint8>(object.render.rectangle.color[0] * 255.0f);
    const Uint8 green =
        static_cast<Uint8>(object.render.rectangle.color[1] * 255.0f);
    const Uint8 blue =
        static_cast<Uint8>(object.render.rectangle.color[2] * 255.0f);

    SDL_Texture* texture = rectangle_texture(renderer);

    if (texture) {
      SDL_SetTextureColorMod(texture, red, green, blue);
      SDL_RenderCopyEx(renderer, texture, nullptr, &rect,
                       object.transform.rotation_degrees, nullptr,
                       SDL_FLIP_NONE);
    } else {
      SDL_SetRenderDrawColor(renderer, red, green, blue, 255);
      SDL_RenderFillRect(renderer, &rect);
    }
  }

  void SceneRenderer::draw_sprite_object(SDL_Renderer* renderer,
                                         const SceneState& state,
                                         const SceneCamera& camera,
                                         const GameObject& object) {
    const SDL_Rect rect = camera.screen_rect(object);

    if (!is_rect_visible(state.editor.viewport, camera.screen_bounds(object))) {
      return;
    }

    SDL_Texture* texture =
        sprite_texture(renderer, object.render.sprite.sprite_key);

    if (texture) {
      const SDL_RendererFlip flip =
          object.mirrored() ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
      SDL_RenderCopyEx(renderer, texture, nullptr, &rect,
                       object.transform.rotation_degrees, nullptr, flip);
    } else {
      draw_sprite_fallback(renderer, rect);
    }
  }

  void SceneRenderer::draw_sprite_sheet_object(
      SDL_Renderer* renderer, const SceneState& state,
      const SceneCamera& camera, const GameObject& object,
      const SpriteSheetVisual& visual) {
    const SDL_Rect rect = camera.screen_rect(object);

    if (!is_rect_visible(state.editor.viewport, camera.screen_bounds(object))) {
      return;
    }

    std::optional<ResolvedSpriteFrame> frame = resolve_sprite_sheet_frame(
        state.sprite_sheets, visual, object.runtime.frame);

    if (!frame) {
      frame = resolve_sprite_sheet_frame(state.sprite_sheets, visual, 0);
    }

    if (!frame) {
      draw_sprite_fallback(renderer, rect);
      return;
    }

    const SheetTexture& image = sheet_texture(renderer, frame->sheet->image);
    const CellRect& cell = frame->rect;

    if (!image.texture || cell.x + cell.width > image.width ||
        cell.y + cell.height > image.height) {
      draw_sprite_fallback(renderer, rect);
      return;
    }

    const SDL_Rect source{cell.x, cell.y, cell.width, cell.height};
    const SDL_RendererFlip flip =
        object.mirrored() ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;

    SDL_RenderCopyEx(renderer, image.texture, &source, &rect,
                     object.transform.rotation_degrees, nullptr, flip);
  }

  void SceneRenderer::draw_text_object(SDL_Renderer* renderer,
                                       const SceneState& state,
                                       const SceneCamera& camera,
                                       const GameObject& object) {
    if (!is_rect_visible(state.editor.viewport, camera.screen_bounds(object))) {
      return;
    }

    const TextVisual& visual = object.render.text;
    const float zoom =
        object.anchored_to_camera() ? 1.0f : camera.active().zoom;
    const int raster_size = text_raster_size(visual.size_px, zoom);

    const TextTexture text = m_text_cache.texture(renderer, visual.font_key,
                                                  raster_size, visual.text);

    if (!text.texture) {
      return;
    }

    const std::optional<TextLayout> layout =
        layout_text_box(text.width, text.height, camera.screen_rect(object));

    if (!layout) {
      return;
    }

    SDL_SetTextureColorMod(text.texture,
                           static_cast<Uint8>(visual.color[0] * 255.0f),
                           static_cast<Uint8>(visual.color[1] * 255.0f),
                           static_cast<Uint8>(visual.color[2] * 255.0f));
    SDL_RenderCopyEx(renderer, text.texture, &layout->source,
                     &layout->destination, object.transform.rotation_degrees,
                     &layout->rotation_center, SDL_FLIP_NONE);
  }

  namespace {

    [[nodiscard]] SceneCamera shaken_camera(const SceneCamera& camera,
                                            const SceneEffects& effects) {
      SceneCamera shaken = camera;

      if (!effects.shake) {
        return shaken;
      }

      const ShakeOffset offset = shake_offset(*effects.shake);
      Camera& active = shaken.active();
      const float zoom = std::max(active.zoom, 0.01f);

      active.x -= offset.x / zoom;
      active.y -= offset.y / zoom;

      return shaken;
    }

  } // namespace

  void SceneRenderer::render(SDL_Renderer* renderer, const Scene& scene,
                             const SceneState& state,
                             const SceneCamera& unshaken_camera,
                             const GridOptions& grid_options) {
    if (!state.editor.viewport.has_area()) {
      return;
    }

    const SceneCamera camera =
        shaken_camera(unshaken_camera, state.world.effects);

    draw_background(renderer, scene, state, camera);
    draw_grid(renderer, state.editor.viewport, camera, grid_options);

    std::vector<const GameObject*> draw_order;
    draw_order.reserve(state.world.objects.objects().size());

    for (const auto& object : state.world.objects.objects()) {
      if (!object.lifecycle.active || !object.render.visible) {
        continue;
      }

      draw_order.push_back(&object);
    }

    std::stable_sort(draw_order.begin(), draw_order.end(),
                     [](const GameObject* lhs, const GameObject* rhs) {
                       const bool lhs_hud = lhs->anchored_to_camera();
                       const bool rhs_hud = rhs->anchored_to_camera();

                       if (lhs_hud != rhs_hud) {
                         return !lhs_hud;
                       }

                       if (lhs_hud) {
                         return lhs->render.z_index < rhs->render.z_index;
                       }

                       const bool lhs_runtime =
                           lhs->identity.type == GameObjectType::Runtime;
                       const bool rhs_runtime =
                           rhs->identity.type == GameObjectType::Runtime;

                       if (lhs_runtime != rhs_runtime) {
                         return !lhs_runtime;
                       }

                       if (lhs_runtime) {
                         return false;
                       }

                       return lhs->render.z_index < rhs->render.z_index;
                     });

    bool overlays_below_hud_drawn = false;

    for (const GameObject* object : draw_order) {
      if (!overlays_below_hud_drawn && object->anchored_to_camera()) {
        draw_screen_overlays(renderer, state, false);
        overlays_below_hud_drawn = true;
      }

      draw_object(renderer, state, camera, *object);
      draw_debug_overlays(renderer, state, camera, *object);
    }

    if (!overlays_below_hud_drawn) {
      draw_screen_overlays(renderer, state, false);
    }

    draw_screen_overlays(renderer, state, true);

    if (state.editor.scene_options.highlight_selected) {
      for (const auto& object : state.world.objects.objects()) {
        if (!object.lifecycle.active || !object.render.visible ||
            !state.editor.selection.is_selected(object.identity.id)) {
          continue;
        }

        draw_selected_outline(renderer, scene, state, camera, object);
      }

      draw_multi_selection_bounds(renderer, scene, state, camera);
    }

    m_text_cache.sweep();
  }

  void SceneRenderer::draw_debug_overlays(SDL_Renderer* renderer,
                                          const SceneState& state,
                                          const SceneCamera& camera,
                                          const GameObject& object) const {
    const DebugOverlayOptions& overlays =
        state.editor.scene_options.debug_overlays;

    if (!overlays.show_collision_bounds && !overlays.show_runtime_markers) {
      return;
    }

    if (object.anchored_to_camera()) {
      return;
    }

    const SDL_Rect rect = camera.world_to_screen_rect(object.bounds());

    if (!is_rect_visible(state.editor.viewport, rect)) {
      return;
    }

    if (overlays.show_collision_bounds) {
      if (object.collision.solid) {
        SDL_SetRenderDrawColor(renderer, 255, 215, 90, 210);
      } else {
        SDL_SetRenderDrawColor(renderer, 110, 180, 255, 170);
      }

      if (collision::is_rotated(object)) {
        draw_oriented_outline(renderer, camera, object);
      } else {
        SDL_RenderDrawRect(renderer, &rect);
      }
    }

    if (overlays.show_runtime_markers &&
        object.identity.type == GameObjectType::Runtime) {
      const int marker_size = 5;
      const SDL_Rect marker{rect.x + std::max(0, rect.w - marker_size), rect.y,
                            marker_size, marker_size};

      SDL_SetRenderDrawColor(renderer, 255, 90, 140, 230);
      SDL_RenderFillRect(renderer, &marker);
    }
  }

  void SceneRenderer::draw_selected_gizmo(SDL_Renderer* renderer,
                                          const SDL_Rect& selected_outline,
                                          EditorTool current_tool, bool movable,
                                          bool scalable, bool rotatable) const {
    SDL_SetRenderDrawColor(renderer, 174, 99, 242, 190);
    SDL_RenderDrawRect(renderer, &selected_outline);

    if (current_tool == EditorTool::Scale) {
      if (!scalable) {
        return;
      }

      SDL_SetRenderDrawColor(renderer, 236, 205, 255, 255);
      for (const editor::tools::transform_gizmo::ScaleHandle handle :
           editor::tools::transform_gizmo::k_scale_handles) {
        const SDL_Rect scale_handle =
            editor::tools::transform_gizmo::scale_handle_rect(selected_outline,
                                                              handle);
        SDL_RenderFillRect(renderer, &scale_handle);
      }

      return;
    }

    if (current_tool == EditorTool::Rotate) {
      if (!rotatable) {
        return;
      }

      const SDL_Rect rotate_handle =
          editor::tools::transform_gizmo::rotate_handle_rect(selected_outline);

      SDL_SetRenderDrawColor(renderer, 236, 205, 255, 255);
      SDL_RenderFillRect(renderer, &rotate_handle);

      return;
    }

    if (!movable) {
      return;
    }

    const SDL_Rect move_handle =
        editor::tools::transform_gizmo::move_handle_rect(selected_outline);

    SDL_SetRenderDrawColor(renderer, 236, 205, 255, 255);
    SDL_RenderFillRect(renderer, &move_handle);
  }

  void SceneRenderer::draw_sprite_fallback(SDL_Renderer* renderer,
                                           const SDL_Rect& rect) const {
    SDL_SetRenderDrawColor(renderer, 38, 28, 48, 255);
    SDL_RenderFillRect(renderer, &rect);

    SDL_SetRenderDrawColor(renderer, 174, 99, 242, 255);
    SDL_RenderDrawRect(renderer, &rect);

    SDL_RenderDrawLine(renderer, rect.x, rect.y, rect.x + rect.w,
                       rect.y + rect.h);
    SDL_RenderDrawLine(renderer, rect.x + rect.w, rect.y, rect.x,
                       rect.y + rect.h);
  }

  void SceneRenderer::draw_selected_outline(SDL_Renderer* renderer,
                                            const Scene& scene,
                                            const SceneState& state,
                                            const SceneCamera& camera,
                                            const GameObject& object) const {
    const SDL_Rect object_rect = camera.screen_bounds(object);
    if (!is_rect_visible(state.editor.viewport, object_rect)) {
      return;
    }

    const SDL_Rect selected_outline =
        editor::tools::transform_gizmo::selected_outline_rect(object_rect);
    const bool show_object_handle =
        state.editor.selection.selected_count() == 1 &&
        !object.anchored_to_camera();
    draw_selected_gizmo(renderer, selected_outline, state.editor.editor_tool,
                        show_object_handle && scene.object_is_movable(object),
                        show_object_handle && scene.object_is_scalable(object),
                        show_object_handle &&
                            scene.object_is_rotatable(object));
  }

  void SceneRenderer::draw_multi_selection_bounds(
      SDL_Renderer* renderer, const Scene& scene, const SceneState& state,
      const SceneCamera& camera) const {
    if (state.editor.selection.selected_count() <= 1) {
      return;
    }

    SDL_Rect bounds{};
    if (!selected_screen_bounds(state, camera, bounds)) {
      return;
    }

    const SDL_Rect outline = expanded_rect(bounds, 6);

    SDL_SetRenderDrawColor(renderer, 120, 190, 255, 230);
    SDL_RenderDrawRect(renderer, &outline);

    if (state.editor.editor_tool == EditorTool::Scale ||
        state.editor.editor_tool == EditorTool::Rotate) {
      return;
    }

    if (!multi_selection_is_movable(scene, state)) {
      return;
    }

    const SDL_Rect move_handle =
        editor::tools::transform_gizmo::move_handle_rect(outline);

    SDL_SetRenderDrawColor(renderer, 236, 205, 255, 255);
    SDL_RenderFillRect(renderer, &move_handle);
  }

  bool
  SceneRenderer::multi_selection_is_movable(const Scene& scene,
                                            const SceneState& state) const {
    if (state.editor.selection.selected_count() <= 1) {
      return false;
    }

    for (const GameObjectId id : state.editor.selection.selected_ids()) {
      const GameObject* object = state.world.objects.get_by_id(id);
      if (!object || object->anchored_to_camera() ||
          !scene.object_is_movable(*object)) {
        return false;
      }
    }

    return true;
  }

  bool SceneRenderer::selected_screen_bounds(const SceneState& state,
                                             const SceneCamera& camera,
                                             SDL_Rect& bounds) const {
    bool has_bounds = false;
    int min_x = 0;
    int min_y = 0;
    int max_x = 0;
    int max_y = 0;

    for (const GameObjectId id : state.editor.selection.selected_ids()) {
      const GameObject* object = state.world.objects.get_by_id(id);
      if (!object || !object->lifecycle.active || !object->render.visible) {
        continue;
      }

      const SDL_Rect object_rect = camera.screen_bounds(*object);
      if (!is_rect_visible(state.editor.viewport, object_rect)) {
        continue;
      }

      const SDL_Rect selected_outline =
          editor::tools::transform_gizmo::selected_outline_rect(object_rect);

      if (!has_bounds) {
        min_x = selected_outline.x;
        min_y = selected_outline.y;
        max_x = selected_outline.x + selected_outline.w;
        max_y = selected_outline.y + selected_outline.h;
        has_bounds = true;
        continue;
      }

      min_x = std::min(min_x, selected_outline.x);
      min_y = std::min(min_y, selected_outline.y);
      max_x = std::max(max_x, selected_outline.x + selected_outline.w);
      max_y = std::max(max_y, selected_outline.y + selected_outline.h);
    }

    if (!has_bounds) {
      return false;
    }

    bounds = SDL_Rect{min_x, min_y, max_x - min_x, max_y - min_y};
    return true;
  }

  SDL_Texture* SceneRenderer::sprite_texture(SDL_Renderer* renderer,
                                             const std::string& sprite_key) {
    if (sprite_key.empty()) {
      return nullptr;
    }

    if (const auto existing = m_sprite_textures.find(sprite_key);
        existing != m_sprite_textures.end()) {
      return existing->second;
    }

    const Sprites* resource = find_sprite_resource(sprite_key);
    if (!resource) {
      m_sprite_textures.emplace(sprite_key, nullptr);
      return nullptr;
    }

    SDL_Texture* texture = IMG_LoadTexture(renderer, resource->path.data());

    m_sprite_textures.emplace(sprite_key, texture);

    return texture;
  }

  const SheetTexture& SceneRenderer::sheet_texture(SDL_Renderer* renderer,
                                                   const std::string& image) {
    if (const auto existing = m_sheet_textures.find(image);
        existing != m_sheet_textures.end()) {
      return existing->second;
    }

    SheetTexture loaded{};
    const std::string path = sheet_image_path(image);

    if (!path.empty()) {
      loaded.texture = IMG_LoadTexture(renderer, path.c_str());
    }

    if (loaded.texture &&
        SDL_QueryTexture(loaded.texture, nullptr, nullptr, &loaded.width,
                         &loaded.height) != 0) {
      SDL_DestroyTexture(loaded.texture);
      loaded = {};
    }

    return m_sheet_textures.emplace(image, loaded).first->second;
  }

  SDL_Texture* SceneRenderer::background_texture(SDL_Renderer* renderer,
                                                 const std::string& key) {
    if (key == m_background_key) {
      return m_background_texture;
    }

    release_background_texture();
    m_background_key = key;

    const BackgroundResource* resource = find_background_resource(key);
    if (!resource) {
      return nullptr;
    }

    m_background_texture = IMG_LoadTexture(renderer, resource->path.data());

    if (m_background_texture) {
      SDL_SetTextureBlendMode(m_background_texture, SDL_BLENDMODE_BLEND);
    }

    return m_background_texture;
  }

  SDL_Texture* SceneRenderer::rectangle_texture(SDL_Renderer* renderer) {
    if (m_rectangle_texture) {
      return m_rectangle_texture;
    }

    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                             SDL_TEXTUREACCESS_STATIC, 1, 1);

    if (!texture) {
      return nullptr;
    }

    const Uint32 white = 0xFFFFFFFFu;
    SDL_UpdateTexture(texture, nullptr, &white, sizeof(white));

    m_rectangle_texture = texture;

    return m_rectangle_texture;
  }

} // namespace prune
