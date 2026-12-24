#include <string>

#include "prune/core/defaults.hpp"
#include "prune/resources/sounds.hpp"
#include "prune/scene/simple_shooter/simple_shooter_events.hpp"
#include "prune/scene/simple_shooter/simple_shooter_factory.hpp"
#include "prune/scene/simple_shooter/simple_shooter_ids.hpp"

namespace prune::simple_shooter_factory {

  EventBindingLibrary create_default_event_bindings() {
    EventBindingLibrary bindings;
    bindings.events.push_back(
        EventBinding{std::string(simple_shooter_events::player_fired),
                     {PlaySound{std::string(sound_names::shoot)}}});
    bindings.events.push_back(
        EventBinding{std::string(simple_shooter_events::enemy_destroyed),
                     {PlaySound{std::string(sound_names::explosion)}}});
    return bindings;
  }

  GameObject create_player() {
    GameObject player;
    player.identity.name = "Player";
    player.identity.type = GameObjectType::Authored;
    player.behaviour.id = simple_shooter_ids::player_behaviour;
    player.semantics.concept_id = simple_shooter_ids::player_concept;
    player.editor.renameable = false;
    player.editor.movable = false;
    player.editor.deletable = false;
    player.editor.cloneable = false;
    player.size.width = k_default_object_size;
    player.size.height = k_default_object_size;
    player.render.type = RenderType::Sprite;
    player.render.sprite.sprite_key =
        std::string(k_default_player_simple_shooter_sprite_key);
    player.render.rectangle.color[0] = 0.3f;
    player.render.rectangle.color[1] = 0.8f;
    player.render.rectangle.color[2] = 0.5f;
    player.render.z_index = 10;
    player.transform.x = 128.0f;
    player.transform.y = 128.0f;
    player.lifecycle.active = true;
    player.render.visible = true;
    player.collision.solid = false;

    return player;
  }

  GameObject create_wall() {
    return create_wall(176.0f, 128.0f, k_default_object_size,
                       k_default_object_size, "Wall");
  }

  GameObject create_wall(float x, float y, int width, int height,
                         const char* name) {
    GameObject wall;
    wall.identity.name = name;
    wall.identity.type = GameObjectType::Authored;
    wall.behaviour.id = simple_shooter_ids::wall_behaviour;
    wall.semantics.concept_id = simple_shooter_ids::wall_concept;
    wall.transform.x = x;
    wall.transform.y = y;
    wall.size.width = width;
    wall.size.height = height;
    wall.render.type = RenderType::Rectangle;
    wall.render.rectangle.color[0] = 0.8f;
    wall.render.rectangle.color[1] = 0.5f;
    wall.render.rectangle.color[2] = 0.2f;
    wall.lifecycle.active = true;
    wall.render.visible = true;
    wall.collision.solid = true;

    return wall;
  }

  GameObject create_enemy() {
    GameObject enemy;
    enemy.identity.name = "Enemy";
    enemy.identity.type = GameObjectType::Authored;
    enemy.behaviour.id = simple_shooter_ids::enemy_behaviour;
    enemy.semantics.concept_id = simple_shooter_ids::enemy_concept;
    enemy.transform.x = 256.0f;
    enemy.transform.y = 128.0f;
    enemy.size.width = k_default_object_size;
    enemy.size.height = k_default_object_size;
    enemy.render.type = RenderType::Sprite;
    enemy.render.sprite.sprite_key = "tank-red";
    enemy.render.rectangle.color[0] = 0.9f;
    enemy.render.rectangle.color[1] = 0.2f;
    enemy.render.rectangle.color[2] = 0.2f;
    enemy.render.z_index = 5;

    enemy.lifecycle.active = true;
    enemy.render.visible = true;
    enemy.collision.solid = false;

    return enemy;
  }

  GameObject create_enemy_spawn() {
    GameObject spawn;
    spawn.identity.name = "Enemy Spawn";
    spawn.identity.type = GameObjectType::Authored;
    spawn.behaviour.id = simple_shooter_ids::spawn_behaviour;
    spawn.semantics.concept_id = simple_shooter_ids::spawn_concept;
    spawn.editor.renameable = false;
    spawn.editor.deletable = false;
    spawn.editor.cloneable = false;
    spawn.transform.x = 256.0f;
    spawn.transform.y = 128.0f;
    spawn.size.width = k_default_object_size;
    spawn.size.height = k_default_object_size;
    spawn.render.type = RenderType::Rectangle;
    spawn.render.rectangle.color[0] = 0.25f;
    spawn.render.rectangle.color[1] = 0.35f;
    spawn.render.rectangle.color[2] = 0.9f;
    spawn.lifecycle.active = true;
    spawn.render.visible = true;
    spawn.collision.solid = false;

    return spawn;
  }

  GameObject create_projectile_from_player(const GameObject& player,
                                           float projectile_speed,
                                           float projectile_lifetime) {
    GameObject projectile;
    projectile.identity.name = "Projectile";
    projectile.identity.type = GameObjectType::Runtime;
    projectile.behaviour.id = simple_shooter_ids::projectile_behaviour;
    projectile.semantics.concept_id = simple_shooter_ids::projectile_concept;
    projectile.behaviour.persistent = false;

    projectile.editor.selectable = false;
    projectile.editor.renameable = false;
    projectile.editor.movable = false;
    projectile.editor.deletable = false;
    projectile.editor.cloneable = false;

    projectile.size.width = 4;
    projectile.size.height = 4;
    projectile.render.type = RenderType::Rectangle;
    projectile.render.rectangle.color[0] = 0.95f;
    projectile.render.rectangle.color[1] = 0.9f;
    projectile.render.rectangle.color[2] = 0.35f;
    projectile.collision.solid = false;
    projectile.lifecycle.active = true;
    projectile.render.visible = true;
    projectile.runtime.facing = player.runtime.facing;
    projectile.runtime.lifetime_remaining = projectile_lifetime;

    const float player_center_x =
        player.transform.x + (static_cast<float>(player.size.width) * 0.5f);
    const float player_center_y =
        player.transform.y + (static_cast<float>(player.size.height) * 0.5f);

    projectile.transform.x =
        player_center_x - (static_cast<float>(projectile.size.width) * 0.5f);
    projectile.transform.y =
        player_center_y - (static_cast<float>(projectile.size.height) * 0.5f);

    switch (player.runtime.facing) {
    case Direction::Up:
      projectile.runtime.velocity.y = -projectile_speed;
      break;
    case Direction::Down:
      projectile.runtime.velocity.y = projectile_speed;
      break;
    case Direction::Left:
      projectile.runtime.velocity.x = -projectile_speed;
      break;
    case Direction::Right:
      projectile.runtime.velocity.x = projectile_speed;
      break;
    }

    return projectile;
  }
} // namespace prune::simple_shooter_factory
