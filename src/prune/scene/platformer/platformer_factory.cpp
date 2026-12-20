#include <string>
#include <string_view>
#include <utility>

#include "prune/core/defaults.hpp"
#include "prune/resources/sounds.hpp"
#include "prune/scene/platformer/platformer_events.hpp"
#include "prune/scene/platformer/platformer_factory.hpp"
#include "prune/scene/platformer/platformer_ids.hpp"
#include "prune/scene/platformer/platformer_states.hpp"

namespace prune::platformer_factory {

  namespace {

    constexpr std::string_view k_sheet_name = "kenney";
    constexpr std::string_view k_sheet_image =
        "monochrome_tilemap_transparent.png";
    constexpr int k_sheet_pixels = 339;
    constexpr int k_sheet_cells = 20;
    constexpr int k_sheet_gap = 1;
    constexpr int k_creature_row = 13;
    constexpr float k_run_frames_per_second = 12.0f;

    [[nodiscard]] StateBinding make_binding(std::string_view state,
                                            std::string_view sprite,
                                            float frames_per_second) {
      StateBinding binding;
      binding.id = std::string(state);
      binding.sprite.sheet = std::string(k_sheet_name);
      binding.sprite.sprite = std::string(sprite);
      binding.sprite.frames_per_second = frames_per_second;
      return binding;
    }

  } // namespace

  SpriteSheetLibrary create_default_sprite_sheets() {
    SpriteSheet sheet;
    sheet.name = std::string(k_sheet_name);
    sheet.image = std::string(k_sheet_image);
    sheet.width = k_sheet_pixels;
    sheet.height = k_sheet_pixels;
    sheet.cells_x = k_sheet_cells;
    sheet.cells_y = k_sheet_cells;
    sheet.gap = k_sheet_gap;
    sheet.sprites.push_back(
        SheetSprite{"creature-idle", k_creature_row, 1, k_creature_row, 1});
    sheet.sprites.push_back(
        SheetSprite{"creature-run", k_creature_row, 1, k_creature_row, 6});
    sheet.sprites.push_back(
        SheetSprite{"creature-jump", k_creature_row, 5, k_creature_row, 5});
    sheet.sprites.push_back(
        SheetSprite{"creature-fall", k_creature_row, 6, k_creature_row, 6});

    SpriteSheetLibrary library;
    library.sheets.push_back(std::move(sheet));
    return library;
  }

  EventBindingLibrary create_default_event_bindings() {
    EventBindingLibrary bindings;
    bindings.states.push_back(make_binding(
        platformer_states::idle, "creature-idle", k_default_frames_per_second));
    bindings.states.push_back(make_binding(
        platformer_states::running, "creature-run", k_run_frames_per_second));
    StateBinding jumping =
        make_binding(platformer_states::jumping, "creature-jump",
                     k_default_frames_per_second);
    jumping.start.push_back(PlaySound{std::string(sound_names::jump)});
    bindings.states.push_back(std::move(jumping));
    bindings.states.push_back(make_binding(platformer_states::falling,
                                           "creature-fall",
                                           k_default_frames_per_second));
    bindings.events.push_back(
        EventBinding{std::string(platformer_events::player_hit),
                     {PlaySound{std::string(sound_names::explosion)}}});
    return bindings;
  }

  GameObject create_player() {
    GameObject player;
    player.identity.name = "Platformer Player";
    player.identity.type = GameObjectType::Authored;
    player.behaviour.id = platformer_ids::player_behaviour;
    player.semantics.concept_id = platformer_ids::player_concept;
    player.editor.renameable = false;
    player.editor.movable = false;
    player.editor.deletable = false;
    player.editor.cloneable = false;
    player.size.width = k_default_object_size;
    player.size.height = k_default_object_size;
    player.render.type = RenderType::SpriteSheet;
    player.render.sprite_sheet.sheet = std::string(k_sheet_name);
    player.render.sprite_sheet.sprite = "creature-idle";
    player.render.z_index = 10;
    player.transform.x = 32.0f;
    player.transform.y = 112.0f;
    player.lifecycle.active = true;
    player.render.visible = true;
    player.collision.solid = false;
    return player;
  }

  GameObject create_player_start(float x, float y) {
    GameObject start;
    start.identity.name = "Player Start";
    start.identity.type = GameObjectType::Authored;
    start.behaviour.id = platformer_ids::player_start_behaviour;
    start.semantics.concept_id = platformer_ids::player_start_concept;
    start.transform.x = x;
    start.transform.y = y;
    start.size.width = k_default_object_size;
    start.size.height = k_default_object_size;
    start.render.type = RenderType::Rectangle;
    start.render.rectangle.color[0] = 0.25f;
    start.render.rectangle.color[1] = 0.75f;
    start.render.rectangle.color[2] = 0.95f;
    start.lifecycle.active = true;
    start.render.visible = true;
    start.collision.solid = false;
    return start;
  }

  GameObject create_platform(float x, float y, int width, int height,
                             const char* name) {
    GameObject platform;
    platform.identity.name = name;
    platform.identity.type = GameObjectType::Authored;
    platform.behaviour.id = platformer_ids::platform_behaviour;
    platform.semantics.concept_id = platformer_ids::platform_concept;
    platform.transform.x = x;
    platform.transform.y = y;
    platform.size.width = width;
    platform.size.height = height;
    platform.render.type = RenderType::Rectangle;
    platform.render.rectangle.color[0] = 0.45f;
    platform.render.rectangle.color[1] = 0.35f;
    platform.render.rectangle.color[2] = 0.55f;
    platform.lifecycle.active = true;
    platform.render.visible = true;
    platform.collision.solid = true;
    return platform;
  }

  GameObject create_hazard(float x, float y) {
    return create_hazard(x, y, k_default_object_size, k_default_object_size,
                         "Hazard");
  }

  GameObject create_hazard(float x, float y, int width, int height,
                           const char* name) {
    GameObject hazard;
    hazard.identity.name = name;
    hazard.identity.type = GameObjectType::Authored;
    hazard.behaviour.id = platformer_ids::hazard_behaviour;
    hazard.semantics.concept_id = platformer_ids::hazard_concept;
    hazard.transform.x = x;
    hazard.transform.y = y;
    hazard.size.width = width;
    hazard.size.height = height;
    hazard.render.type = RenderType::Rectangle;
    hazard.render.rectangle.color[0] = 0.9f;
    hazard.render.rectangle.color[1] = 0.2f;
    hazard.render.rectangle.color[2] = 0.35f;
    hazard.lifecycle.active = true;
    hazard.render.visible = true;
    hazard.collision.solid = false;
    return hazard;
  }

} // namespace prune::platformer_factory
