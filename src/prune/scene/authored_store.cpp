#include "prune/scene/authored_store.hpp"

#include <vector>

namespace prune {

  namespace {
    [[nodiscard]] GameObject authored_copy(GameObject object) {
      object.runtime = {};
      return object;
    }

    struct AuthoredStoreOps {
      GameObjectManager& objects;

      void restore_one(const GameObject& object) {
        restore_object_in_id_order(objects, authored_copy(object));
      }

      void remove_one(GameObjectId id) { objects.remove_object(id); }

      void restore_many(std::span<const GameObject> batch) {
        std::vector<GameObject> authored;
        authored.reserve(batch.size());

        for (const GameObject& object : batch) {
          authored.push_back(authored_copy(object));
        }

        restore_objects_in_id_order(objects, authored);
      }

      void after_objects_removed() {}
    };
  } // namespace

  void AuthoredStore::capture(const GameObjectManager& live) {
    m_objects = live;
    m_objects.remove_runtime_objects();

    for (GameObject& object : m_objects.objects()) {
      object.runtime = {};
    }
  }

  void AuthoredStore::apply(const EditorCommand& command,
                            bool use_after_state) {
    AuthoredStoreOps ops{m_objects};
    apply_object_payload(command, use_after_state, ops);
  }

} // namespace prune
