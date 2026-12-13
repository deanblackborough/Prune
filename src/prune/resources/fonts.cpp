#include "prune/resources/fonts.hpp"

namespace prune {

  const std::vector<FontResource>& font_resources() {
    static const std::vector<FontResource> resources{
        {"game", "assets/fonts/IrishGrover-Regular.ttf", "Game"},
        {"debug", "assets/fonts/JetBrainsMonoNL-Regular.ttf", "Debug"}};

    return resources;
  }

  const FontResource* find_font_resource(std::string_view key) {
    for (const FontResource& resource : font_resources()) {
      if (resource.key == key) {
        return &resource;
      }
    }

    return nullptr;
  }

} // namespace prune
