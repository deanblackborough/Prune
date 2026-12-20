#include <string>
#include <utility>

#include "prune/core/defaults.hpp"
#include "prune/resources/sounds.hpp"
#include "prune/scene/artillery/artillery_events.hpp"
#include "prune/scene/artillery/artillery_factory.hpp"
#include "prune/scene/artillery/artillery_ids.hpp"
#include "prune/scene/artillery/artillery_states.hpp"

namespace prune::artillery_factory {

  GameObject create_tank(float x, float y, const char* name,
                         const char* sprite_key) {
    GameObject tank;
    tank.identity.name = name;
    tank.identity.type = GameObjectType::Authored;
    tank.behaviour.id = artillery_ids::tank_behaviour;
    tank.semantics.concept_id = artillery_ids::tank_concept;
    tank.editor.renameable = false;
    tank.editor.deletable = false;
    tank.editor.cloneable = false;
    tank.size.width = k_default_object_size;
    tank.size.height = k_default_object_size;
    tank.render.type = RenderType::Sprite;
    tank.render.sprite.sprite_key = std::string(sprite_key);
    tank.render.z_index = 10;
    tank.transform.x = x;
    tank.transform.y = y;
    tank.lifecycle.active = true;
    tank.render.visible = true;
    tank.collision.solid = true;
    return tank;
  }

  GameObject create_terrain_line(float x, float y, int width, int height,
                                 const char* name) {
    GameObject terrain;
    terrain.identity.name = name;
    terrain.identity.type = GameObjectType::Authored;
    terrain.behaviour.id = artillery_ids::terrain_behaviour;
    terrain.semantics.concept_id = artillery_ids::terrain_concept;
    terrain.transform.x = x;
    terrain.transform.y = y;
    terrain.size.width = width;
    terrain.size.height = height;
    terrain.render.type = RenderType::Rectangle;
    terrain.render.rectangle.color[0] = 0.36f;
    terrain.render.rectangle.color[1] = 0.48f;
    terrain.render.rectangle.color[2] = 0.30f;
    terrain.lifecycle.active = true;
    terrain.render.visible = true;
    terrain.collision.solid = true;
    return terrain;
  }

  GameObject create_projectile(float x, float y) {
    GameObject projectile;
    projectile.identity.name = "Projectile";
    projectile.identity.type = GameObjectType::Runtime;
    projectile.behaviour.id = artillery_ids::projectile_behaviour;
    projectile.semantics.concept_id = artillery_ids::projectile_concept;
    projectile.behaviour.persistent = false;
    projectile.editor.selectable = false;
    projectile.editor.renameable = false;
    projectile.editor.movable = false;
    projectile.editor.deletable = false;
    projectile.editor.cloneable = false;
    projectile.transform.x = x;
    projectile.transform.y = y;
    projectile.size.width = 4;
    projectile.size.height = 4;
    projectile.render.type = RenderType::Rectangle;
    projectile.render.rectangle.color[0] = 1.0f;
    projectile.render.rectangle.color[1] = 0.82f;
    projectile.render.rectangle.color[2] = 0.28f;
    projectile.lifecycle.active = true;
    projectile.render.visible = true;
    projectile.collision.solid = false;
    return projectile;
  }

  EventBindingLibrary create_default_event_bindings() {
    StateBinding in_flight;
    in_flight.id = std::string(artillery_states::shot_in_flight);
    in_flight.start.push_back(PlaySound{std::string(sound_names::shoot)});

    EventBindingLibrary bindings;
    bindings.states.push_back(std::move(in_flight));
    bindings.events.push_back(
        EventBinding{std::string(artillery_events::tank_hit),
                     {PlaySound{std::string(sound_names::explosion)}}});
    return bindings;
  }

} // namespace prune::artillery_factory
