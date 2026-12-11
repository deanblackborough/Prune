#include "prune/resources/backgrounds.hpp"

namespace prune {

  const std::vector<BackgroundResource>& background_resources() {
    static const std::vector<BackgroundResource> resources{
        {"tile-pattern", "assets/backgrounds/tile-pattern.png",
         "Tile pattern (64x64)"},
        {"alignment-test", "assets/backgrounds/alignment-test.png",
         "Alignment test (4000x4000)"}};

    return resources;
  }

  const BackgroundResource* find_background_resource(std::string_view key) {
    for (const BackgroundResource& resource : background_resources()) {
      if (resource.key == key) {
        return &resource;
      }
    }

    return nullptr;
  }

} // namespace prune
