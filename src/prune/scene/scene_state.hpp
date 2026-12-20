#pragma once

#include "prune/core/defaults.hpp"
#include "prune/editor/editor_command.hpp"
#include "prune/editor/editor_tool.hpp"
#include "prune/editor/grid_options.hpp"
#include "prune/editor/tools/transform_gizmo.hpp"
#include "prune/scene/editor_selection.hpp"
#include "prune/scene/event_bindings.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/recent_events.hpp"
#include "prune/scene/scene_background.hpp"
#include "prune/scene/scene_effects.hpp"
#include "prune/scene/scene_event.hpp"
#include "prune/scene/sound_requests.hpp"
#include "prune/scene/sprite_sheet.hpp"

#include <vector>

namespace prune {

  struct SceneViewport {
    int screen_x = 0;
    int screen_y = 0;
    int width = 0;
    int height = 0;
    bool hovered = false;
    bool focused = false;
    bool keyboard_input_enabled = false;

    [[nodiscard]] bool has_area() const noexcept {
      return width > 0 && height > 0;
    }

    [[nodiscard]] bool contains(int x, int y) const noexcept {
      return x >= screen_x && y >= screen_y && x < (screen_x + width) &&
             y < (screen_y + height);
    }
  };

  struct DebugOverlayOptions {
    bool show_collision_bounds = false;
    bool show_runtime_markers = false;
    bool show_role_labels = false;
  };

  struct SceneOptions {
    bool highlight_selected = true;
    bool show_background_while_editing = true;
    DebugOverlayOptions debug_overlays{};
  };

  enum class DragMode { None = 0, MoveObjects, ScaleObject, RotateObject };

  struct DragObjectStart {
    GameObjectId object_id = k_invalid_game_object_id;
    GameObject object{};
  };

  struct DragState {
    bool active = false;
    DragMode mode = DragMode::None;
    GameObjectId object_id = k_invalid_game_object_id;
    GameObject object_start{};
    std::vector<DragObjectStart> object_starts;
    Transform mouse_start_world{};
    editor::tools::transform_gizmo::ScaleHandle scale_handle =
        editor::tools::transform_gizmo::ScaleHandle::None;
  };

  // World simulation state: what scene behaviour is allowed to see and
  // mutate. No editor/session concept (selection, dirty, undo history,
  // viewport, active tool) belongs here.
  struct WorldState {
    SceneEventQueue events;
    SceneEffects effects;
    SoundRequestQueue sounds;
    GameObjectManager objects;
    bool paused = false;
  };

  // Editor/session state layered over a WorldState: everything that exists
  // for the editor UI rather than for the simulation, and that gameplay code
  // must not be able to reach.
  struct EditorSceneState {
    bool dirty = false;
    SceneViewport viewport{};
    DragState drag_state{};
    SceneOptions scene_options{};
    EditorTool editor_tool = EditorTool::Select;
    EditorCommandHistory editor_commands;
    EditorSelection selection;
    RecentEvents recent_events;
  };

  struct SceneState {
    WorldState world;
    EditorSceneState editor;
    SceneBackground background;
    SpriteSheetLibrary sprite_sheets;
    EventBindingLibrary event_bindings;
  };

} // namespace prune
