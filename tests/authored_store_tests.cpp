#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "prune/editor/editor_command.hpp"
#include "prune/scene/authored_store.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/game_object_manager.hpp"

namespace {

  using namespace prune;

  GameObject make_object(float x, float y) {
    GameObject object{};
    object.transform.x = x;
    object.transform.y = y;
    return object;
  }

  GameObject with_runtime_state(GameObject object) {
    object.runtime.velocity = {12.0f, -34.0f};
    object.runtime.facing = Direction::Left;
    object.runtime.lifetime_remaining = 5.0f;
    return object;
  }

  bool has_default_runtime_state(const GameObject& object) {
    const ObjectRuntimeState defaults{};

    return object.runtime.velocity.x == defaults.velocity.x &&
           object.runtime.velocity.y == defaults.velocity.y &&
           object.runtime.facing == defaults.facing &&
           object.runtime.lifetime_remaining == defaults.lifetime_remaining;
  }

  const GameObject& stored(const AuthoredStore& store, GameObjectId id) {
    const GameObject* object = store.objects().get_by_id(id);
    REQUIRE(object != nullptr);
    return *object;
  }

} // namespace

TEST_CASE("capturing the live world leaves runtime state out of the store",
          "[authoring][store]") {
  GameObjectManager live;
  const GameObjectId id = live.create_object(make_object(40.0f, 80.0f));
  *live.get_by_id(id) = with_runtime_state(*live.get_by_id(id));

  AuthoredStore store;
  store.capture(live);

  const GameObject& captured = stored(store, id);
  CHECK(captured.transform.x == 40.0f);
  CHECK(captured.transform.y == 80.0f);
  CHECK(has_default_runtime_state(captured));
  CHECK_FALSE(has_default_runtime_state(*live.get_by_id(id)));
}

TEST_CASE("applying a change keeps runtime state out of the store",
          "[authoring][store]") {
  GameObjectManager live;
  const GameObjectId id = live.create_object(make_object(0.0f, 0.0f));

  AuthoredStore store;
  store.capture(live);

  GameObject before = with_runtime_state(*live.get_by_id(id));
  GameObject after = before;
  after.transform.x = 25.0f;

  const EditorCommand command = make_object_change("Move", before, after);

  store.apply(command, true);
  CHECK(stored(store, id).transform.x == 25.0f);
  CHECK(has_default_runtime_state(stored(store, id)));

  store.apply(command, false);
  CHECK(stored(store, id).transform.x == 0.0f);
  CHECK(has_default_runtime_state(stored(store, id)));
}

TEST_CASE("creating and restoring objects keeps runtime state out of the store",
          "[authoring][store]") {
  GameObjectManager live;
  const GameObjectId id = live.create_object(make_object(10.0f, 10.0f));
  const GameObject created = with_runtime_state(*live.get_by_id(id));

  AuthoredStore store;

  const EditorCommand create = make_object_create(created);
  store.apply(create, true);
  CHECK(has_default_runtime_state(stored(store, id)));

  const EditorCommand remove = make_object_delete(created);
  store.apply(remove, true);
  CHECK(store.objects().get_by_id(id) == nullptr);

  store.apply(remove, false);
  CHECK(has_default_runtime_state(stored(store, id)));
}

TEST_CASE("changing several objects keeps runtime state out of the store",
          "[authoring][store]") {
  GameObjectManager live;
  const GameObjectId first = live.create_object(make_object(0.0f, 0.0f));
  const GameObjectId second = live.create_object(make_object(50.0f, 0.0f));

  AuthoredStore store;
  store.capture(live);

  std::vector<GameObject> before{with_runtime_state(*live.get_by_id(first)),
                                 with_runtime_state(*live.get_by_id(second))};
  std::vector<GameObject> after = before;
  after[0].transform.y = 7.0f;
  after[1].transform.y = 9.0f;

  const EditorCommand change = make_objects_change("Move", before, after);

  store.apply(change, true);
  CHECK(stored(store, first).transform.y == 7.0f);
  CHECK(stored(store, second).transform.y == 9.0f);
  CHECK(has_default_runtime_state(stored(store, first)));
  CHECK(has_default_runtime_state(stored(store, second)));

  store.apply(change, false);
  CHECK(has_default_runtime_state(stored(store, first)));
  CHECK(has_default_runtime_state(stored(store, second)));

  const EditorCommand remove = make_objects_delete(before);
  store.apply(remove, true);
  store.apply(remove, false);
  CHECK(has_default_runtime_state(stored(store, first)));
  CHECK(has_default_runtime_state(stored(store, second)));
}
