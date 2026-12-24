#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL2/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include "prune/core/input.hpp"
#include "prune/scene/artillery/artillery_behaviour.hpp"
#include "prune/scene/artillery/artillery_factory.hpp"
#include "prune/scene/artillery/artillery_states.hpp"
#include "prune/scene/editor_selection.hpp"
#include "prune/scene/event_bindings.hpp"
#include "prune/scene/object_state.hpp"
#include "prune/scene/scene_camera.hpp"
#include "prune/scene/scene_state.hpp"
#include "prune/scene/simple_shooter/simple_shooter_behaviour.hpp"
#include "prune/scene/simple_shooter/simple_shooter_factory.hpp"
#include "prune/scene/simple_shooter/simple_shooter_states.hpp"

namespace {

  using namespace prune;

  constexpr float k_tick = 1.0f / 60.0f;

  void send(Input& input, Uint32 type, SDL_Scancode scancode) {
    SDL_Event event{};
    event.type = type;
    event.key.keysym.scancode = scancode;
    input.process_event(event);
  }

  template <typename Descriptors>
  [[nodiscard]] bool ids_are_unique_and_valid(const Descriptors& descriptors) {
    for (const StateDescriptor& descriptor : descriptors) {
      if (!is_valid_binding_id(descriptor.id) || descriptor.label.empty()) {
        return false;
      }

      const auto matches =
          std::ranges::count(descriptors, descriptor.id, &StateDescriptor::id);
      if (matches != 1) {
        return false;
      }
    }

    return true;
  }

  struct ShooterFixture {
    WorldState state;
    SceneCamera camera;
    SimpleShooterState shooter_state;
    SimpleShooterBehaviour behaviour;
    Input input;
    GameObjectId player_id = k_invalid_game_object_id;

    ShooterFixture() {
      player_id =
          state.objects.create_object(simple_shooter_factory::create_player());
      shooter_state.player_id = player_id;
    }

    [[nodiscard]] GameObject& player() {
      return *state.objects.get_by_id(player_id);
    }

    void tick(bool keyboard_input_enabled = true) {
      behaviour.update(state, camera, shooter_state, k_tick, input,
                       keyboard_input_enabled);
      input.consume_fixed_update_presses();
    }
  };

  struct ArtilleryFixture {
    WorldState state;
    SceneCamera camera;
    ArtilleryState artillery_state;
    ArtilleryBehaviour behaviour;
    Input input;

    ArtilleryFixture() {
      artillery_state.player_one_id = state.objects.create_object(
          artillery_factory::create_tank(40.0f, 152.0f, "One", "tank-green"));
      artillery_state.player_two_id = state.objects.create_object(
          artillery_factory::create_tank(328.0f, 128.0f, "Two", "tank-red"));
      behaviour.reset_round(state, artillery_state);
    }

    [[nodiscard]] GameObject& tank(GameObjectId id) {
      return *state.objects.get_by_id(id);
    }

    [[nodiscard]] const std::string& one() {
      return tank(artillery_state.player_one_id).runtime.state;
    }

    [[nodiscard]] const std::string& two() {
      return tank(artillery_state.player_two_id).runtime.state;
    }

    void tick() {
      behaviour.update(state, camera, artillery_state, k_tick, input, true);
      input.consume_fixed_update_presses();
    }

    void fire() {
      send(input, SDL_KEYDOWN, SDL_SCANCODE_SPACE);
      tick();
      send(input, SDL_KEYUP, SDL_SCANCODE_SPACE);
    }
  };

} // namespace

TEST_CASE("the shooter picks walking only while the player is moving",
          "[shooter][states]") {
  using namespace simple_shooter_states;

  CHECK(player_state({0.0f, 0.0f}) == standing);
  CHECK(player_state({1.0f, 0.0f}) == walking);
  CHECK(player_state({-1.0f, 0.0f}) == walking);
  CHECK(player_state({0.0f, 1.0f}) == walking);
  CHECK(player_state({0.0f, -1.0f}) == walking);
  CHECK(player_state({60.0f, 60.0f}) == walking);
}

TEST_CASE("the shooter's state descriptors name the player concept",
          "[shooter][states]") {
  using namespace simple_shooter_states;

  CHECK(descriptors.size() == 2);
  CHECK(ids_are_unique_and_valid(descriptors));

  for (const StateDescriptor& descriptor : descriptors) {
    CHECK(descriptor.owner == simple_shooter_ids::player_concept);
  }

  CHECK(std::ranges::count(descriptors, standing, &StateDescriptor::id) == 1);
  CHECK(std::ranges::count(descriptors, walking, &StateDescriptor::id) == 1);
}

TEST_CASE("the shooter reports standing and walking while it plays",
          "[shooter][states]") {
  ShooterFixture fixture;

  fixture.tick();
  CHECK(fixture.player().runtime.state == simple_shooter_states::standing);

  send(fixture.input, SDL_KEYDOWN, SDL_SCANCODE_D);
  fixture.tick();
  CHECK(fixture.player().runtime.state == simple_shooter_states::walking);

  send(fixture.input, SDL_KEYUP, SDL_SCANCODE_D);
  fixture.tick();
  CHECK(fixture.player().runtime.state == simple_shooter_states::standing);
}

TEST_CASE("the shooter reports standing when keyboard input is off",
          "[shooter][states]") {
  ShooterFixture fixture;

  send(fixture.input, SDL_KEYDOWN, SDL_SCANCODE_D);
  fixture.tick();
  REQUIRE(fixture.player().runtime.state == simple_shooter_states::walking);

  fixture.tick(false);
  CHECK(fixture.player().runtime.state == simple_shooter_states::standing);
}

TEST_CASE("the shooter holds its state while the scene is paused",
          "[shooter][states]") {
  ShooterFixture fixture;

  send(fixture.input, SDL_KEYDOWN, SDL_SCANCODE_D);
  fixture.tick();
  REQUIRE(fixture.player().runtime.state == simple_shooter_states::walking);

  fixture.state.paused = true;
  send(fixture.input, SDL_KEYUP, SDL_SCANCODE_D);
  fixture.tick();
  CHECK(fixture.player().runtime.state == simple_shooter_states::walking);
}

TEST_CASE("the artillery tank state follows the turn and the shot",
          "[artillery][states]") {
  using namespace artillery_states;

  constexpr ArtilleryTurn one = ArtilleryTurn::PlayerOne;
  constexpr ArtilleryTurn two = ArtilleryTurn::PlayerTwo;

  CHECK(tank_state(one, one, false) == aiming);
  CHECK(tank_state(one, one, true) == shot_in_flight);
  CHECK(tank_state(one, two, false) == waiting);
  CHECK(tank_state(one, two, true) == waiting);
  CHECK(tank_state(two, two, false) == aiming);
  CHECK(tank_state(two, two, true) == shot_in_flight);
  CHECK(tank_state(two, one, false) == waiting);
  CHECK(tank_state(two, one, true) == waiting);
}

TEST_CASE("the artillery's state descriptors name the tank concept",
          "[artillery][states]") {
  using namespace artillery_states;

  CHECK(descriptors.size() == 3);
  CHECK(ids_are_unique_and_valid(descriptors));

  for (const StateDescriptor& descriptor : descriptors) {
    CHECK(descriptor.owner == artillery_ids::tank_concept);
  }

  CHECK(std::ranges::count(descriptors, waiting, &StateDescriptor::id) == 1);
  CHECK(std::ranges::count(descriptors, aiming, &StateDescriptor::id) == 1);
  CHECK(std::ranges::count(descriptors, shot_in_flight, &StateDescriptor::id) ==
        1);
}

TEST_CASE("both artillery tanks report a state every tick",
          "[artillery][states]") {
  ArtilleryFixture fixture;

  fixture.tick();

  CHECK(fixture.one() == artillery_states::aiming);
  CHECK(fixture.two() == artillery_states::waiting);
}

TEST_CASE("a fired shot puts the firing tank in flight and the other waiting",
          "[artillery][states]") {
  ArtilleryFixture fixture;

  fixture.tick();
  fixture.fire();

  REQUIRE(fixture.artillery_state.runtime.projectile_active);
  CHECK(fixture.one() == artillery_states::shot_in_flight);
  CHECK(fixture.two() == artillery_states::waiting);

  fixture.tick();

  CHECK(std::ranges::count(fixture.state.events.pending(),
                           artillery_states::shot_in_flight,
                           &SceneEvent::id) == 1);
}

TEST_CASE("an artillery shot that hits terrain on its first tick still starts "
          "and stops its state",
          "[artillery][states]") {
  using Change = std::pair<std::string, SceneEventKind>;

  ArtilleryFixture fixture;
  fixture.tick();

  const GameObjectId one_id = fixture.artillery_state.player_one_id;
  const float muzzle_x = fixture.tank(one_id).transform.x +
                         static_cast<float>(fixture.tank(one_id).size.width);
  const float muzzle_y = fixture.tank(one_id).transform.y;
  fixture.state.objects.create_object(artillery_factory::create_terrain_line(
      muzzle_x + 1.0f, muzzle_y - 16.0f, 32, 48, "Wall"));
  fixture.state.events.clear();

  fixture.fire();

  REQUIRE_FALSE(fixture.artillery_state.runtime.projectile_active);

  std::vector<Change> changes;
  for (const SceneEvent& event : fixture.state.events.pending()) {
    if (event.subject == one_id) {
      changes.emplace_back(event.id, event.kind);
    }
  }

  const std::vector<Change> expected{
      {std::string(artillery_states::aiming), SceneEventKind::StateStop},
      {std::string(artillery_states::shot_in_flight),
       SceneEventKind::StateStart},
      {std::string(artillery_states::shot_in_flight),
       SceneEventKind::StateStop},
      {std::string(artillery_states::waiting), SceneEventKind::StateStart}};

  CHECK(changes == expected);
  CHECK(fixture.one() == artillery_states::waiting);
  CHECK(fixture.two() == artillery_states::aiming);
}

TEST_CASE("the artillery turn passes when a shot ends without a hit",
          "[artillery][states]") {
  ArtilleryFixture fixture;

  fixture.tick();
  fixture.tank(fixture.artillery_state.player_two_id).transform.x = -1000.0f;
  const ArtilleryTurn fired_by = fixture.artillery_state.runtime.current_turn;
  fixture.fire();
  REQUIRE(fixture.artillery_state.runtime.projectile_active);

  for (int i = 0; i < 1200 && fixture.artillery_state.runtime.projectile_active;
       ++i) {
    fixture.tick();
  }

  REQUIRE_FALSE(fixture.artillery_state.runtime.projectile_active);
  CHECK(fixture.artillery_state.runtime.current_turn != fired_by);

  const bool one_aims =
      fixture.artillery_state.runtime.current_turn == ArtilleryTurn::PlayerOne;

  CHECK(fixture.one() ==
        (one_aims ? artillery_states::aiming : artillery_states::waiting));
  CHECK(fixture.two() ==
        (one_aims ? artillery_states::waiting : artillery_states::aiming));
}

TEST_CASE("the artillery holds its tank states while the scene is paused",
          "[artillery][states]") {
  ArtilleryFixture fixture;

  fixture.tick();
  fixture.fire();
  REQUIRE(fixture.one() == artillery_states::shot_in_flight);

  fixture.state.paused = true;
  fixture.artillery_state.runtime.projectile_active = false;
  fixture.tick();

  CHECK(fixture.one() == artillery_states::shot_in_flight);
}

TEST_CASE("objects of a concept are counted and found by their current state",
          "[states][player]") {
  GameObjectManager objects;

  GameObject first = simple_shooter_factory::create_player();
  GameObject second = simple_shooter_factory::create_player();
  GameObject other = simple_shooter_factory::create_enemy();
  first.runtime.state = std::string(simple_shooter_states::walking);
  second.runtime.state = std::string(simple_shooter_states::standing);
  other.runtime.state = std::string(simple_shooter_states::walking);

  const GameObjectId first_id = objects.create_object(first);
  objects.create_object(second);
  objects.create_object(other);

  const std::string_view player = simple_shooter_ids::player_concept;

  CHECK(count_active_objects_with_concept(objects, player) == 2);
  CHECK(count_active_objects_with_concept(objects, "nothing.here") == 0);
  CHECK(any_active_object_in_state(objects, player,
                                   simple_shooter_states::walking));
  CHECK(any_active_object_in_state(objects, player,
                                   simple_shooter_states::standing));
  CHECK_FALSE(any_active_object_in_state(objects, player,
                                         "simple_shooter.player.unknown"));
  CHECK_FALSE(any_active_object_in_state(objects, "nothing.here",
                                         simple_shooter_states::walking));

  objects.get_by_id(first_id)->lifecycle.active = false;

  CHECK(count_active_objects_with_concept(objects, player) == 1);
  CHECK_FALSE(any_active_object_in_state(objects, player,
                                         simple_shooter_states::walking));
}

TEST_CASE("an object that has not reported a state is in none",
          "[states][player]") {
  GameObjectManager objects;
  objects.create_object(simple_shooter_factory::create_player());

  CHECK_FALSE(any_active_object_in_state(
      objects, simple_shooter_ids::player_concept, ""));
  CHECK_FALSE(any_active_object_in_state(objects,
                                         simple_shooter_ids::player_concept,
                                         simple_shooter_states::standing));
}

TEST_CASE("a selection change to a player-concept object asks for the Player "
          "tab",
          "[states][player][selection]") {
  const std::string_view player = simple_shooter_ids::player_concept;

  GameObject player_object = simple_shooter_factory::create_player();
  GameObject enemy_object = simple_shooter_factory::create_enemy();

  GameObjectManager objects;
  player_object.identity.id = objects.create_object(player_object);
  enemy_object.identity.id = objects.create_object(enemy_object);

  SECTION("changing to the player asks") {
    CHECK(selection_changed_to_concept(enemy_object.identity.id, &player_object,
                                       player));
    CHECK(selection_changed_to_concept(k_invalid_game_object_id, &player_object,
                                       player));
  }

  SECTION("selecting the same object again does not ask") {
    CHECK_FALSE(selection_changed_to_concept(player_object.identity.id,
                                             &player_object, player));
  }

  SECTION("changing to any other object does not ask") {
    CHECK_FALSE(selection_changed_to_concept(player_object.identity.id,
                                             &enemy_object, player));
    CHECK_FALSE(selection_changed_to_concept(k_invalid_game_object_id,
                                             &enemy_object, player));
  }

  SECTION("clearing the selection does not ask") {
    CHECK_FALSE(selection_changed_to_concept(player_object.identity.id, nullptr,
                                             player));
  }

  SECTION("a scene type without a player never asks") {
    CHECK_FALSE(selection_changed_to_concept(enemy_object.identity.id,
                                             &player_object, {}));
  }
}

TEST_CASE("the drawn mirror is the authored flip against the runtime flip",
          "[states][mirror]") {
  GameObject tank =
      artillery_factory::create_tank(0.0f, 0.0f, "Tank", "tank-red");
  REQUIRE(tank.render.type == RenderType::Sprite);

  SECTION("an authored flip mirrors the object") {
    tank.render.sprite.flip_x = true;
    CHECK(tank.mirrored());

    tank.runtime.flip_x = true;
    CHECK_FALSE(tank.mirrored());
  }

  SECTION("a state sprite keeps the object's authored flip") {
    tank.render.sprite.flip_x = true;
    tank.runtime.sprite_sheet_override =
        SpriteSheetVisual{.sheet = "kenney", .sprite = "tank"};

    REQUIRE(tank.active_sprite_sheet() != nullptr);
    CHECK(tank.mirrored());

    tank.runtime.flip_x = true;
    CHECK_FALSE(tank.mirrored());
  }

  SECTION("an object with no authored flip is mirrored only by the runtime") {
    CHECK_FALSE(tank.mirrored());

    tank.runtime.flip_x = true;
    CHECK(tank.mirrored());
  }

  SECTION("a sprite-sheet object reads its own sheet flip") {
    GameObject player = simple_shooter_factory::create_player();
    player.render.type = RenderType::SpriteSheet;
    player.render.sprite_sheet.flip_x = true;
    CHECK(player.mirrored());

    player.runtime.sprite_sheet_override =
        SpriteSheetVisual{.sheet = "kenney", .sprite = "idle"};
    CHECK(player.mirrored());
  }

  SECTION("a rectangle has no authored flip") {
    GameObject wall = simple_shooter_factory::create_wall();
    wall.render.type = RenderType::Rectangle;
    wall.render.sprite.flip_x = true;
    CHECK_FALSE(wall.mirrored());
  }
}
