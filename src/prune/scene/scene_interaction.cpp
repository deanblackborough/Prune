
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <SDL2/SDL.h>

#include "prune/editor/editor_actions.hpp"
#include "prune/editor/tools/transform_gizmo.hpp"
#include "prune/scene/scene.hpp"
#include "prune/scene/scene_interaction.hpp"

namespace prune {

  void SceneInteraction::update(Scene& scene, SceneState& state,
                                SceneCamera& camera,
                                const GridOptions& grid_options, float dt,
                                const Input& input) {
    handle_object_drag(scene, state, camera, grid_options, input);

    if (!state.editor.drag_state.active) {
      update_editor_camera(scene, state, camera, dt, input);
      handle_scene_click(scene, state, camera, input);
      handle_keyboard_nudge(scene, state, grid_options, input);
      handle_delete_duplicate_shortcuts(scene, state, grid_options, input);
    }
  }

  bool SceneInteraction::scene_keyboard_input_enabled(
      const SceneState& state) noexcept {
    return state.editor.viewport.keyboard_input_enabled &&
           state.editor.viewport.has_area();
  }

  bool SceneInteraction::scene_mouse_input_enabled(
      const SceneState& state) noexcept {
    return state.editor.viewport.hovered && state.editor.viewport.has_area();
  }

  void SceneInteraction::update_editor_camera(Scene& scene, SceneState& state,
                                              SceneCamera& camera, float,
                                              const Input& input) {
    if (!scene_mouse_input_enabled(state)) {
      if (m_viewport_pan_active) {
        m_viewport_pan_active = false;
      }
      return;
    }

    if (!input.is_mouse_button_down(SDL_BUTTON_MIDDLE)) {
      if (m_viewport_pan_active) {
        const Camera after = camera.editor();
        if (m_viewport_pan_start.x != after.x ||
            m_viewport_pan_start.y != after.y) {
          scene.record_editor_command(make_viewport_change(
              "Move viewport", m_viewport_pan_start, after, "Mouse pan"));
        }

        m_viewport_pan_active = false;
      }
      return;
    }

    camera.activate_editor();

    if (!m_viewport_pan_active) {
      m_viewport_pan_active = true;
      m_viewport_pan_start = camera.editor();
    }

    camera.pan_editor_by_mouse_delta(input.mouse_delta_x(),
                                     input.mouse_delta_y());
  }

  void SceneInteraction::handle_scene_click(Scene& scene, SceneState& state,
                                            const SceneCamera& camera,
                                            const Input& input) {
    if (!scene_mouse_input_enabled(state)) {
      return;
    }

    if (!input.was_mouse_button_pressed(SDL_BUTTON_LEFT)) {
      return;
    }

    if (!state.editor.viewport.contains(input.mouse_x(), input.mouse_y())) {
      return;
    }

    GameObject* picked = pick_object_at_screen(
        scene, state, camera, input.mouse_x(), input.mouse_y());

    const bool shift_down = input.is_key_down(SDL_SCANCODE_LSHIFT) ||
                            input.is_key_down(SDL_SCANCODE_RSHIFT);

    if (picked && scene.object_is_selectable(*picked)) {
      if (shift_down) {
        state.editor.selection.toggle_selected(state.world.objects,
                                               picked->identity.id);
      } else {
        state.editor.selection.select(state.world.objects, picked->identity.id);
      }
      return;
    }

    state.editor.selection.clear_selection();
  }

  void SceneInteraction::handle_object_drag(Scene& scene, SceneState& state,
                                            SceneCamera& camera,
                                            const GridOptions& grid_options,
                                            const Input& input) {
    if (state.editor.drag_state.active) {
      if (!input.is_mouse_button_down(SDL_BUTTON_LEFT) ||
          !state.editor.viewport.has_area()) {
        switch (state.editor.drag_state.mode) {
        case DragMode::MoveObjects: {
          std::vector<GameObject> before_objects;
          std::vector<GameObject> after_objects;

          before_objects.reserve(state.editor.drag_state.object_starts.size());
          after_objects.reserve(state.editor.drag_state.object_starts.size());

          for (const DragObjectStart& start :
               state.editor.drag_state.object_starts) {
            GameObject* object = state.world.objects.get_by_id(start.object_id);
            if (!object) {
              continue;
            }

            const GameObject& before = start.object;
            if (before.transform.x == object->transform.x &&
                before.transform.y == object->transform.y) {
              continue;
            }

            before_objects.push_back(before);
            after_objects.push_back(*object);
          }

          if (before_objects.size() == 1) {
            scene.record_editor_command(
                make_object_change("Move object", before_objects.front(),
                                   after_objects.front(), "Mouse drag"));
          } else if (!before_objects.empty()) {
            scene.record_editor_command(make_objects_change(
                "Move objects", before_objects, after_objects,
                std::to_string(before_objects.size()) +
                    " objects, mouse drag"));
          }
        } break;

        case DragMode::ScaleObject:
          if (GameObject* object = state.world.objects.get_by_id(
                  state.editor.drag_state.object_id)) {
            const GameObject& before = state.editor.drag_state.object_start;
            const bool changed = before.transform.x != object->transform.x ||
                                 before.transform.y != object->transform.y ||
                                 before.size.width != object->size.width ||
                                 before.size.height != object->size.height;

            if (changed) {
              scene.record_editor_command(make_object_change(
                  "Scale object", before, *object, "Mouse drag"));
            }
          }
          break;

        case DragMode::RotateObject:
          if (GameObject* object = state.world.objects.get_by_id(
                  state.editor.drag_state.object_id)) {
            const GameObject& before = state.editor.drag_state.object_start;

            if (before.transform.rotation_degrees !=
                object->transform.rotation_degrees) {
              scene.record_editor_command(make_object_change(
                  "Rotate object", before, *object, "Mouse drag"));
            }
          }
          break;

        case DragMode::None:
          break;
        }

        state.editor.drag_state = {};
        return;
      }

      const Transform mouse_world = camera.screen_to_world(
          state.editor.viewport, input.mouse_x(), input.mouse_y());
      const float delta_x =
          mouse_world.x - state.editor.drag_state.mouse_start_world.x;
      const float delta_y =
          mouse_world.y - state.editor.drag_state.mouse_start_world.y;

      switch (state.editor.drag_state.mode) {
      case DragMode::MoveObjects:
        for (const DragObjectStart& start :
             state.editor.drag_state.object_starts) {
          GameObject* object = state.world.objects.get_by_id(start.object_id);
          if (!object || !scene.object_is_movable(*object)) {
            continue;
          }

          object->transform.x = start.object.transform.x + delta_x;
          object->transform.y = start.object.transform.y + delta_y;

          if (grid_options.snap_to_grid) {
            snap_object_to_grid(grid_options, *object);
          }
        }
        break;

      case DragMode::ScaleObject:
        if (GameObject* object = state.world.objects.get_by_id(
                state.editor.drag_state.object_id);
            object && scene.object_is_scalable(*object)) {
          apply_scale_drag(*object, state.editor.drag_state.object_start,
                           state.editor.drag_state.scale_handle, delta_x,
                           delta_y);
        }
        break;

      case DragMode::RotateObject:
        if (GameObject* object = state.world.objects.get_by_id(
                state.editor.drag_state.object_id);
            object && scene.object_is_rotatable(*object)) {
          apply_rotate_drag(*object, state.editor.drag_state.object_start,
                            state.editor.drag_state.mouse_start_world,
                            mouse_world);
        }
        break;

      case DragMode::None:
        break;
      }

      return;
    }

    if (!scene_mouse_input_enabled(state)) {
      return;
    }

    if (!input.was_mouse_button_pressed(SDL_BUTTON_LEFT)) {
      return;
    }

    if (!state.editor.viewport.contains(input.mouse_x(), input.mouse_y())) {
      return;
    }

    const auto scale_handle = scale_handle_from_scale_tool_at_screen(
        scene, state, camera, input.mouse_x(), input.mouse_y());
    if (scale_handle != editor::tools::transform_gizmo::ScaleHandle::None) {
      GameObject* selected =
          state.editor.selection.selected_object(state.world.objects);
      if (!selected || !scene.object_is_scalable(*selected)) {
        return;
      }

      state.editor.drag_state = {};
      state.editor.drag_state.active = true;
      state.editor.drag_state.mode = DragMode::ScaleObject;
      state.editor.drag_state.object_id = selected->identity.id;
      state.editor.drag_state.object_start = *selected;
      state.editor.drag_state.mouse_start_world = camera.screen_to_world(
          state.editor.viewport, input.mouse_x(), input.mouse_y());
      state.editor.drag_state.scale_handle = scale_handle;
      return;
    }

    if (rotate_handle_hit_from_rotate_tool_at_screen(
            scene, state, camera, input.mouse_x(), input.mouse_y())) {
      GameObject* selected =
          state.editor.selection.selected_object(state.world.objects);
      if (!selected || !scene.object_is_rotatable(*selected)) {
        return;
      }

      state.editor.drag_state = {};
      state.editor.drag_state.active = true;
      state.editor.drag_state.mode = DragMode::RotateObject;
      state.editor.drag_state.object_id = selected->identity.id;
      state.editor.drag_state.object_start = *selected;
      state.editor.drag_state.mouse_start_world = camera.screen_to_world(
          state.editor.viewport, input.mouse_x(), input.mouse_y());
      return;
    }

    const std::vector<GameObjectId> movable_ids =
        movable_objects_from_drag_start_at_screen(
            scene, state, camera, input.mouse_x(), input.mouse_y());
    if (movable_ids.empty()) {
      return;
    }

    state.editor.drag_state = {};
    state.editor.drag_state.active = true;
    state.editor.drag_state.mode = DragMode::MoveObjects;
    state.editor.drag_state.object_id = movable_ids.front();
    state.editor.drag_state.mouse_start_world = camera.screen_to_world(
        state.editor.viewport, input.mouse_x(), input.mouse_y());
    state.editor.drag_state.object_starts.reserve(movable_ids.size());

    for (const GameObjectId id : movable_ids) {
      const GameObject* object = state.world.objects.get_by_id(id);
      if (!object) {
        continue;
      }

      state.editor.drag_state.object_starts.push_back(
          DragObjectStart{id, *object});
    }

    if (const GameObject* object =
            state.world.objects.get_by_id(state.editor.drag_state.object_id)) {
      state.editor.drag_state.object_start = *object;
    }
  }

  void SceneInteraction::handle_keyboard_nudge(Scene& scene, SceneState& state,
                                               const GridOptions& grid_options,
                                               const Input& input) {
    if (!scene_keyboard_input_enabled(state)) {
      return;
    }

    const bool ctrl_down = input.is_key_down(SDL_SCANCODE_LCTRL) ||
                           input.is_key_down(SDL_SCANCODE_RCTRL);

    if (!ctrl_down) {
      return;
    }

    int move_x = 0;
    int move_y = 0;

    if (input.was_key_pressed(SDL_SCANCODE_LEFT)) {
      move_x -= 1;
    }

    if (input.was_key_pressed(SDL_SCANCODE_RIGHT)) {
      move_x += 1;
    }

    if (input.was_key_pressed(SDL_SCANCODE_UP)) {
      move_y -= 1;
    }

    if (input.was_key_pressed(SDL_SCANCODE_DOWN)) {
      move_y += 1;
    }

    if (move_x == 0 && move_y == 0) {
      return;
    }

    int step = grid_options.snap_to_grid ? std::max(1, grid_options.grid_size)
                                         : std::max(1, grid_options.nudge_step);

    const bool shift_down = input.is_key_down(SDL_SCANCODE_LSHIFT) ||
                            input.is_key_down(SDL_SCANCODE_RSHIFT);

    if (shift_down) {
      step *= grid_options.shift_nudge_steps;
    }

    if (state.editor.selection.selected_count() == 0) {
      return;
    }

    if (state.editor.selection.selected_count() > 1) {
      for (const GameObjectId id : state.editor.selection.selected_ids()) {
        const GameObject* object = state.world.objects.get_by_id(id);
        if (!object || !scene.object_is_movable(*object)) {
          return;
        }
      }
    }

    std::vector<GameObject> before_objects;
    std::vector<GameObject> after_objects;

    before_objects.reserve(state.editor.selection.selected_count());
    after_objects.reserve(state.editor.selection.selected_count());

    for (const GameObjectId id : state.editor.selection.selected_ids()) {
      GameObject* object = state.world.objects.get_by_id(id);
      if (!object || !scene.object_is_movable(*object)) {
        continue;
      }

      const GameObject before = *object;

      object->transform.x += static_cast<float>(move_x * step);
      object->transform.y += static_cast<float>(move_y * step);

      if (grid_options.snap_to_grid) {
        snap_object_to_grid(grid_options, *object);
      }

      if (before.transform.x == object->transform.x &&
          before.transform.y == object->transform.y) {
        continue;
      }

      before_objects.push_back(before);
      after_objects.push_back(*object);
    }

    if (before_objects.size() == 1) {
      scene.record_editor_command(
          make_object_change("Move object", before_objects.front(),
                             after_objects.front(), "Keyboard nudge"));
    } else if (!before_objects.empty()) {
      scene.record_editor_command(make_objects_change(
          "Move objects", before_objects, after_objects,
          std::to_string(before_objects.size()) + " objects, keyboard nudge"));
    }
  }

  void SceneInteraction::handle_delete_duplicate_shortcuts(
      Scene& scene, SceneState& state, const GridOptions& grid_options,
      const Input& input) {
    if (!scene_keyboard_input_enabled(state)) {
      return;
    }

    const bool ctrl_down = input.is_key_down(SDL_SCANCODE_LCTRL) ||
                           input.is_key_down(SDL_SCANCODE_RCTRL);

    if (input.was_key_pressed(SDL_SCANCODE_DELETE) ||
        input.was_key_pressed(SDL_SCANCODE_BACKSPACE)) {
      delete_selected_objects(scene);
      return;
    }

    if (ctrl_down && input.was_key_pressed(SDL_SCANCODE_D)) {
      clone_active_selected_object(scene, grid_options);
    }
  }

  GameObject* SceneInteraction::pick_object_at_screen(Scene& scene,
                                                      SceneState& state,
                                                      const SceneCamera& camera,
                                                      int screen_x,
                                                      int screen_y) noexcept {
    const Transform world =
        camera.screen_to_world(state.editor.viewport, screen_x, screen_y);
    auto& objects = state.world.objects.objects();

    for (auto it = objects.rbegin(); it != objects.rend(); ++it) {
      GameObject& object = *it;

      if (!object.lifecycle.active || !object.render.visible ||
          object.anchored_to_camera() || !scene.object_is_selectable(object)) {
        continue;
      }

      const RectF bounds = object.bounds();

      const bool inside =
          world.x >= bounds.x && world.x < bounds.x + bounds.width &&
          world.y >= bounds.y && world.y < bounds.y + bounds.height;

      if (inside) {
        return &object;
      }
    }

    return nullptr;
  }

  editor::tools::transform_gizmo::ScaleHandle
  SceneInteraction::scale_handle_from_scale_tool_at_screen(
      Scene& scene, SceneState& state, const SceneCamera& camera, int screen_x,
      int screen_y) noexcept {
    if (!editor_tool_allows_scale(state.editor.editor_tool)) {
      return editor::tools::transform_gizmo::ScaleHandle::None;
    }

    if (!state.editor.scene_options.highlight_selected ||
        state.editor.selection.selected_count() != 1) {
      return editor::tools::transform_gizmo::ScaleHandle::None;
    }

    GameObject* selected =
        state.editor.selection.selected_object(state.world.objects);
    if (!selected || selected->anchored_to_camera() ||
        !scene.object_is_scalable(*selected)) {
      return editor::tools::transform_gizmo::ScaleHandle::None;
    }

    const SDL_Rect object_rect = camera.screen_bounds(*selected);
    if (!rect_visible(state.editor.viewport, object_rect)) {
      return editor::tools::transform_gizmo::ScaleHandle::None;
    }

    const int local_mouse_x = screen_x - state.editor.viewport.screen_x;
    const int local_mouse_y = screen_y - state.editor.viewport.screen_y;

    const SDL_Rect selected_outline =
        editor::tools::transform_gizmo::selected_outline_rect(object_rect);
    return editor::tools::transform_gizmo::scale_handle_at_point(
        selected_outline, local_mouse_x, local_mouse_y);
  }

  bool SceneInteraction::rotate_handle_hit_from_rotate_tool_at_screen(
      Scene& scene, SceneState& state, const SceneCamera& camera, int screen_x,
      int screen_y) noexcept {
    if (!editor_tool_allows_rotate(state.editor.editor_tool)) {
      return false;
    }

    if (!state.editor.scene_options.highlight_selected ||
        state.editor.selection.selected_count() != 1) {
      return false;
    }

    GameObject* selected =
        state.editor.selection.selected_object(state.world.objects);
    if (!selected || selected->anchored_to_camera() ||
        !scene.object_is_rotatable(*selected)) {
      return false;
    }

    const SDL_Rect object_rect = camera.screen_bounds(*selected);
    if (!rect_visible(state.editor.viewport, object_rect)) {
      return false;
    }

    const int local_mouse_x = screen_x - state.editor.viewport.screen_x;
    const int local_mouse_y = screen_y - state.editor.viewport.screen_y;

    const SDL_Rect selected_outline =
        editor::tools::transform_gizmo::selected_outline_rect(object_rect);
    return editor::tools::transform_gizmo::contains_point(
        editor::tools::transform_gizmo::rotate_handle_rect(selected_outline),
        local_mouse_x, local_mouse_y);
  }

  std::vector<GameObjectId>
  SceneInteraction::movable_objects_from_drag_start_at_screen(
      Scene& scene, SceneState& state, const SceneCamera& camera, int screen_x,
      int screen_y) {
    if (editor_tool_allows_body_move(state.editor.editor_tool)) {
      std::vector<GameObjectId> body_move_ids =
          movable_objects_from_move_tool_at_screen(scene, state, camera,
                                                   screen_x, screen_y);
      if (!body_move_ids.empty()) {
        return body_move_ids;
      }
    }

    if (editor_tool_allows_scale(state.editor.editor_tool) ||
        editor_tool_allows_rotate(state.editor.editor_tool)) {
      return {};
    }

    return movable_objects_from_handle_at_screen(scene, state, camera, screen_x,
                                                 screen_y);
  }

  std::vector<GameObjectId>
  SceneInteraction::movable_objects_from_move_tool_at_screen(
      Scene& scene, SceneState& state, const SceneCamera& camera, int screen_x,
      int screen_y) {
    GameObject* picked =
        pick_object_at_screen(scene, state, camera, screen_x, screen_y);
    if (!picked || !scene.object_is_movable(*picked)) {
      return {};
    }

    if (!state.editor.selection.is_selected(picked->identity.id)) {
      state.editor.selection.select(state.world.objects, picked->identity.id);
      return {picked->identity.id};
    }

    if (state.editor.selection.selected_count() <= 1) {
      return {picked->identity.id};
    }

    std::vector<GameObjectId> movable_ids;
    movable_ids.reserve(state.editor.selection.selected_count());

    for (const GameObjectId id : state.editor.selection.selected_ids()) {
      const GameObject* object = state.world.objects.get_by_id(id);
      if (!object || object->anchored_to_camera() ||
          !scene.object_is_movable(*object)) {
        return {};
      }

      movable_ids.push_back(id);
    }

    return movable_ids;
  }

  std::vector<GameObjectId>
  SceneInteraction::movable_objects_from_handle_at_screen(
      Scene& scene, SceneState& state, const SceneCamera& camera, int screen_x,
      int screen_y) {
    std::vector<GameObjectId> movable_ids;

    if (!state.editor.scene_options.highlight_selected) {
      return movable_ids;
    }

    const int local_mouse_x = screen_x - state.editor.viewport.screen_x;
    const int local_mouse_y = screen_y - state.editor.viewport.screen_y;

    if (state.editor.selection.selected_count() > 1) {
      SDL_Rect bounds{};
      if (!selected_screen_bounds(state, camera, bounds)) {
        return movable_ids;
      }

      const SDL_Rect outline{bounds.x - 6, bounds.y - 6, bounds.w + 12,
                             bounds.h + 12};

      const SDL_Rect move_handle =
          editor::tools::transform_gizmo::move_handle_rect(outline);
      if (!editor::tools::transform_gizmo::contains_point(
              move_handle, local_mouse_x, local_mouse_y)) {
        return movable_ids;
      }

      movable_ids.reserve(state.editor.selection.selected_count());
      for (const GameObjectId id : state.editor.selection.selected_ids()) {
        const GameObject* object = state.world.objects.get_by_id(id);
        if (!object || object->anchored_to_camera() ||
            !scene.object_is_movable(*object)) {
          return {};
        }

        movable_ids.push_back(id);
      }

      return movable_ids;
    }

    GameObject* selected =
        state.editor.selection.selected_object(state.world.objects);
    if (!selected || selected->anchored_to_camera() ||
        !scene.object_is_movable(*selected)) {
      return movable_ids;
    }

    const SDL_Rect object_rect = camera.screen_bounds(*selected);
    const SDL_Rect selected_outline =
        editor::tools::transform_gizmo::selected_outline_rect(object_rect);
    const SDL_Rect move_handle =
        editor::tools::transform_gizmo::move_handle_rect(selected_outline);

    if (!editor::tools::transform_gizmo::contains_point(
            move_handle, local_mouse_x, local_mouse_y)) {
      return movable_ids;
    }

    movable_ids.push_back(selected->identity.id);
    return movable_ids;
  }

  bool SceneInteraction::selected_screen_bounds(const SceneState& state,
                                                const SceneCamera& camera,
                                                SDL_Rect& bounds) noexcept {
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
      if (!rect_visible(state.editor.viewport, object_rect)) {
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

  bool SceneInteraction::rect_visible(const SceneViewport& viewport,
                                      const SDL_Rect& rect) noexcept {
    return rect.x + rect.w >= 0 && rect.y + rect.h >= 0 &&
           rect.x < viewport.width && rect.y < viewport.height;
  }

  float SceneInteraction::snap_value_to_grid(const GridOptions& grid_options,
                                             float value) noexcept {
    const int scene_grid_size = std::max(1, grid_options.grid_size);

    return std::round(value / static_cast<float>(scene_grid_size)) *
           static_cast<float>(scene_grid_size);
  }

  void SceneInteraction::snap_object_to_grid(const GridOptions& grid_options,
                                             GameObject& object) noexcept {
    object.transform.x = snap_value_to_grid(grid_options, object.transform.x);
    object.transform.y = snap_value_to_grid(grid_options, object.transform.y);
  }

  void SceneInteraction::apply_scale_drag(
      GameObject& object, const GameObject& start,
      editor::tools::transform_gizmo::ScaleHandle handle, float delta_x,
      float delta_y) noexcept {
    namespace gizmo = editor::tools::transform_gizmo;

    const float start_left = start.transform.x;
    const float start_top = start.transform.y;
    const float start_right = start_left + static_cast<float>(start.size.width);
    const float start_bottom =
        start_top + static_cast<float>(start.size.height);

    float left = start_left;
    float top = start_top;
    float right = start_right;
    float bottom = start_bottom;

    if (gizmo::scale_handle_resizes_left(handle)) {
      left += delta_x;
    }

    if (gizmo::scale_handle_resizes_right(handle)) {
      right += delta_x;
    }

    if (gizmo::scale_handle_resizes_top(handle)) {
      top += delta_y;
    }

    if (gizmo::scale_handle_resizes_bottom(handle)) {
      bottom += delta_y;
    }

    const int max_size = max_object_size(object);

    const int width = std::clamp(static_cast<int>(std::round(right - left)),
                                 k_min_object_size, max_size);

    const int height = std::clamp(static_cast<int>(std::round(bottom - top)),
                                  k_min_object_size, max_size);

    object.size.width = width;
    object.size.height = height;

    object.transform.x = gizmo::scale_handle_resizes_left(handle)
                             ? start_right - static_cast<float>(width)
                             : start_left;

    object.transform.y = gizmo::scale_handle_resizes_top(handle)
                             ? start_bottom - static_cast<float>(height)
                             : start_top;
  }

  void SceneInteraction::apply_rotate_drag(
      GameObject& object, const GameObject& start,
      const Transform& start_mouse_world,
      const Transform& current_mouse_world) noexcept {
    namespace gizmo = editor::tools::transform_gizmo;

    const float center_x =
        start.transform.x + (static_cast<float>(start.size.width) * 0.5f);
    const float center_y =
        start.transform.y + (static_cast<float>(start.size.height) * 0.5f);

    object.transform.rotation_degrees =
        start.transform.rotation_degrees +
        gizmo::rotation_drag_delta_degrees(
            center_x, center_y, start_mouse_world.x, start_mouse_world.y,
            current_mouse_world.x, current_mouse_world.y);
  }

} // namespace prune
