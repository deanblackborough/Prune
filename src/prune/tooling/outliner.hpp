#pragma once

#include <array>
#include <string>
#include <string_view>

#include "prune/scene/editor_selection.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/object_concept.hpp"

namespace prune {

  class Scene;

  class Outliner {
  public:
    void draw(GameObjectManager& objects, EditorSelection& selection,
              const Scene& scene);

  private:
    static std::string object_detail(const GameObject& object,
                                     const ObjectConcept& object_concept);
    bool contains_case_insensitive(std::string_view text,
                                   std::string_view query) const;

    std::array<char, 128> m_object_search{};
  };
} // namespace prune
