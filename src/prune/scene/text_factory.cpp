#include <string>

#include "prune/scene/object_concept.hpp"
#include "prune/scene/text_factory.hpp"

namespace prune::text_factory {

  namespace {

    constexpr int k_text_width = 96;
    constexpr int k_text_height = 24;
    constexpr int k_text_z_index = 20;

  } // namespace

  GameObject create_text() {
    GameObject text;
    text.identity.name = std::string(k_default_text);
    text.identity.type = GameObjectType::Authored;
    text.semantics.concept_id = std::string(object_concepts::scene_text.id);
    text.size.width = k_text_width;
    text.size.height = k_text_height;
    text.render.type = RenderType::Text;
    text.render.z_index = k_text_z_index;
    text.lifecycle.active = true;
    text.render.visible = true;
    text.collision.solid = false;
    return text;
  }

} // namespace prune::text_factory
